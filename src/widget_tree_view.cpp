#include "widget_tree_view_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <unordered_set>
#include <utility>

#include <unicode/ustring.h>
#include <unicode/stringoptions.h>

namespace {

using tree_nodes = std::unordered_map<uint64_t, plainroot_ui_tree_node_data>;

plainroot_ui_tree_state* state_for(plainroot_ui_widget* tree) {
  return tree != nullptr && tree->role == PLAINROOT_UI_WIDGET_TREE &&
                 tree->tree_state != nullptr &&
                 plainroot::ui::widgets::owns_widget(tree->owner, tree) &&
                 !tree->pending_destroy
             ? tree->tree_state.get()
             : nullptr;
}

const plainroot_ui_tree_state* state_for(const plainroot_ui_widget* tree) {
  return state_for(const_cast<plainroot_ui_widget*>(tree));
}

plainroot_ui_tree_node_data* node_for(plainroot_ui_tree_state* state,
                                      uint64_t node_id) {
  if (state == nullptr || node_id == 0) return nullptr;
  const auto found = state->nodes.find(node_id);
  return found == state->nodes.end() ? nullptr : &found->second;
}

const plainroot_ui_tree_node_data* node_for(
    const plainroot_ui_tree_state* state, uint64_t node_id) {
  if (state == nullptr || node_id == 0) return nullptr;
  const auto found = state->nodes.find(node_id);
  return found == state->nodes.end() ? nullptr : &found->second;
}

bool owns_tree(const plainroot_ui_tree_state* state) {
  return state != nullptr && state->owner != nullptr &&
         state_for(state->owner) == state;
}

void dispatch_events(plainroot_ui_tree_state* state) {
  if (state == nullptr || state->dispatching || state->callback == nullptr)
    return;
  state->dispatching = true;
  while (!state->pending_events.empty()) {
    const auto event = state->pending_events.front();
    state->pending_events.pop_front();
    auto* tree = state->owner;
    if (tree == nullptr || tree->pending_destroy || state->callback == nullptr)
      break;
    state->callback(state->user_data, tree, &event);
  }
  state->dispatching = false;
}

void queue_event(plainroot_ui_tree_state* state, uint32_t kind,
                 uint32_t source, uint64_t node_id, uint32_t value = 0,
                 uint64_t action_id = 0, uint64_t request_token = 0) {
  if (state == nullptr || state->callback == nullptr) return;
  plainroot_ui_tree_event_v1 event{};
  event.struct_size = sizeof(event);
  event.kind = kind;
  event.source = source;
  event.state = value;
  event.node_id = node_id;
  event.action_id = action_id;
  event.request_token = request_token;
  try {
    state->pending_events.push_back(event);
  } catch (...) {
  }
}

void notify_node(plainroot_ui_tree_state* state, uint64_t node_id,
                 uint32_t changes) {
  const auto* node = node_for(state, node_id);
  if (node != nullptr && node->item_widget != nullptr)
    plainroot::ui::widgets::queue_accessibility_change_internal(
        state->owner->owner, node->item_widget->accessibility_id, changes);
  plainroot::ui::widgets::queue_accessibility_change_internal(
      state->owner->owner, state->owner->accessibility_id,
      PLAINROOT_UI_ACCESSIBILITY_CHANGE_TREE);
}

void mark_tree_dirty(plainroot_ui_tree_state* state) {
  if (state != nullptr && state->owner != nullptr)
    plainroot::ui::widgets::mark_dirty(state->owner->owner);
}

bool valid_bool(uint32_t value) { return value <= 1U; }

bool valid_text(const char* text, uint32_t length, bool required) {
  if ((length == 0 && required) || (length != 0 && text == nullptr) ||
      length > 1024U * 1024U)
    return false;
  if (length == 0) return true;
  UErrorCode status = U_ZERO_ERROR;
  int32_t utf16_length = 0;
  u_strFromUTF8(nullptr, 0, &utf16_length, text,
                static_cast<int32_t>(length), &status);
  return status == U_BUFFER_OVERFLOW_ERROR || U_SUCCESS(status);
}

uint32_t node_level(const tree_nodes& nodes, uint64_t node_id) {
  uint32_t level = 1;
  auto found = nodes.find(node_id);
  size_t remaining = nodes.size();
  while (found != nodes.end() && found->second.parent_id != 0 && remaining-- > 0) {
    ++level;
    found = nodes.find(found->second.parent_id);
  }
  return level;
}

void sort_siblings(tree_nodes& nodes, std::vector<uint64_t>* roots) {
  roots->clear();
  for (auto& [id, node] : nodes) node.children.clear();
  for (const auto& [id, node] : nodes) {
    if (node.parent_id == 0) roots->push_back(id);
    else nodes.at(node.parent_id).children.push_back(id);
  }
  const auto less = [&nodes](uint64_t left, uint64_t right) {
    const auto& a = nodes.at(left);
    const auto& b = nodes.at(right);
    return a.sibling_order == b.sibling_order ? left < right
                                               : a.sibling_order < b.sibling_order;
  };
  std::sort(roots->begin(), roots->end(), less);
  for (auto& [id, node] : nodes) std::sort(node.children.begin(), node.children.end(), less);
}

bool model_valid(const tree_nodes& nodes) {
  for (const auto& [id, node] : nodes) {
    if (id == 0 || node.id != id ||
        (node.parent_id != 0 && nodes.find(node.parent_id) == nodes.end()) ||
        (node.parent_id == id) || (!node.can_have_children &&
                                   (!node.children.empty() || node.expanded)))
      return false;
    if (node.parent_id != 0) {
      const auto& parent = nodes.at(node.parent_id);
      if (!parent.can_have_children) return false;
    }
    uint64_t ancestor = node.parent_id;
    size_t remaining = nodes.size();
    while (ancestor != 0 && remaining-- > 0) {
      if (ancestor == id) return false;
      const auto found = nodes.find(ancestor);
      if (found == nodes.end()) return false;
      ancestor = found->second.parent_id;
    }
    if (ancestor != 0) return false;
    if (!node.children.empty() &&
        node.children_state != PLAINROOT_UI_TREE_CHILDREN_LOADED &&
        node.children_state != PLAINROOT_UI_TREE_CHILDREN_LOADING &&
        node.children_state != PLAINROOT_UI_TREE_CHILDREN_ERROR)
      return false;
  }
  return true;
}

bool visible_node(const tree_nodes& nodes, uint64_t id) {
  auto found = nodes.find(id);
  if (found == nodes.end() || !found->second.visible) return false;
  uint64_t parent = found->second.parent_id;
  size_t remaining = nodes.size();
  while (parent != 0 && remaining-- > 0) {
    const auto ancestor = nodes.find(parent);
    if (ancestor == nodes.end() || !ancestor->second.visible ||
        !ancestor->second.expanded)
      return false;
    parent = ancestor->second.parent_id;
  }
  return parent == 0;
}

void visible_order_into(const tree_nodes& nodes,
                        const std::vector<uint64_t>& roots,
                        std::vector<uint64_t>* output) {
  std::vector<uint64_t> stack(roots.rbegin(), roots.rend());
  while (!stack.empty()) {
    const uint64_t id = stack.back();
    stack.pop_back();
    const auto found = nodes.find(id);
    if (found == nodes.end() || !found->second.visible) continue;
    output->push_back(id);
    if (!found->second.expanded) continue;
    for (auto child = found->second.children.rbegin();
         child != found->second.children.rend(); ++child)
      stack.push_back(*child);
  }
}

std::vector<uint64_t> visible_order(const plainroot_ui_tree_state* state) {
  std::vector<uint64_t> result;
  if (state != nullptr) {
    result.reserve(state->nodes.size());
    visible_order_into(state->nodes, state->roots, &result);
  }
  return result;
}

plainroot_ui_widget* action_widget_for(plainroot_ui_tree_state* state,
                                       uint64_t node_id,
                                       uint64_t action_id) {
  auto* node = node_for(state, node_id);
  if (node == nullptr) return nullptr;
  const auto found = std::find_if(node->actions.begin(), node->actions.end(),
      [action_id](const auto& action) {
        return action.id == action_id && action.enabled && action.visible;
      });
  return found == node->actions.end() ? nullptr : found->widget;
}

void set_focused_node(plainroot_ui_tree_state* state, uint64_t node_id,
                      uint32_t source) {
  if (state == nullptr ||
      (node_id != 0 && !visible_node(state->nodes, node_id)))
    return;
  if (state->focused_id == node_id) {
    if (state->owner->owner->focused != state->owner)
      state->owner->owner->focused = state->owner;
    state->focused_action_id = 0;
    return;
  }
  const uint64_t previous = state->focused_id;
  state->focused_id = node_id;
  state->focused_action_id = 0;
  state->owner->owner->focused = state->owner;
  state->owner->owner->focused_link_run = static_cast<size_t>(-1);
  if (previous != 0) notify_node(state, previous,
                                  PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS);
  notify_node(state, node_id, PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS);
  queue_event(state, PLAINROOT_UI_TREE_EVENT_FOCUS_CHANGED, source, node_id);
  auto* node = node_for(state, node_id);
  if (node != nullptr && node->row_widget != nullptr &&
      state->owner->owner->has_layout)
    plainroot::ui::widgets::scroll_area_keep_visible_internal(
        state->owner->owner, node->row_widget);
  mark_tree_dirty(state);
}

void set_selected_node(plainroot_ui_tree_state* state, uint64_t node_id,
                       uint32_t source) {
  if (state == nullptr) return;
  const auto* requested = node_id == 0 ? nullptr : node_for(state, node_id);
  if (node_id != 0 && (requested == nullptr || !requested->enabled ||
                       !requested->selectable ||
                       !visible_node(state->nodes, node_id))) return;
  if (state->selected_id == node_id) return;
  const uint64_t previous = state->selected_id;
  state->selected_id = node_id;
  for (const uint64_t selected : {previous, node_id}) {
    auto* selected_node = node_for(state, selected);
    if (selected_node != nullptr && selected_node->label_widget != nullptr)
      selected_node->label_widget->color_role = selected == node_id
          ? PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3
          : PLAINROOT_UI_COLOR_ON_SURFACE_V3;
  }
  if (previous != 0) notify_node(state, previous,
                                  PLAINROOT_UI_ACCESSIBILITY_CHANGE_STATE);
  if (node_id != 0) notify_node(state, node_id,
                                PLAINROOT_UI_ACCESSIBILITY_CHANGE_STATE);
  queue_event(state, PLAINROOT_UI_TREE_EVENT_SELECTION_CHANGED, source,
              node_id, node_id != 0 ? 1U : 0U);
  mark_tree_dirty(state);
}

uint64_t first_action(const plainroot_ui_tree_node_data* node) {
  if (node == nullptr) return 0;
  const auto found = std::find_if(node->actions.begin(), node->actions.end(),
      [](const auto& action) { return action.enabled && action.visible; });
  return found == node->actions.end() ? 0 : found->id;
}

void start_child_request(plainroot_ui_tree_state* state,
                         plainroot_ui_tree_node_data* node,
                         uint32_t source) {
  if (state == nullptr || node == nullptr || !node->can_have_children ||
      state->next_request_token == 0 ||
      state->next_request_token == std::numeric_limits<uint64_t>::max())
    return;
  const uint64_t token = state->next_request_token++;
  const std::string ellipsis = "\xe2\x80\xa6";
  auto* next_status =
      plainroot::ui::widgets::tree_view_detail::create_status_label_internal(
          state->owner->owner, ellipsis, true);
  if (next_status != nullptr) {
    next_status->tree_owner = state->owner;
    next_status->tree_node_id = node->id;
    (void)plainroot_ui_widget_set_minimum_size_v1(next_status, 0.0F, 32.0F);
    auto* old_status = node->status_widget;
    auto* group = node->children_group_widget;
    if (old_status != nullptr && old_status->parent == group) {
      const auto found = std::find(group->children.begin(), group->children.end(),
                                   old_status);
      if (found != group->children.end()) {
        next_status->parent = group;
        *found = next_status;
        old_status->parent = nullptr;
        (void)plainroot_ui_widget_destroy_subtree_v1(old_status);
      }
    } else if (plainroot_ui_widget_add_child_v1(group, next_status) !=
               PLAINROOT_UI_RESULT_OK) {
      next_status = nullptr;
    }
    if (next_status != nullptr) node->status_widget = next_status;
  }
  node->request_token = token;
  node->children_state = PLAINROOT_UI_TREE_CHILDREN_LOADING;
  node->error_message.clear();
  if (node->status_widget != nullptr) {
    node->status_widget->presence_visible = true;
    if (node->status_widget->parent == nullptr)
      (void)plainroot_ui_widget_add_child_v1(node->children_group_widget,
                                              node->status_widget);
  }
  queue_event(state, PLAINROOT_UI_TREE_EVENT_CHILDREN_REQUESTED, source,
              node->id, 0, 0, token);
  notify_node(state, node->id, PLAINROOT_UI_ACCESSIBILITY_CHANGE_STATE);
  mark_tree_dirty(state);
}

plainroot_ui_result_v1 commit_model(plainroot_ui_tree_state* state,
                                    tree_nodes&& next_nodes) {
  std::vector<uint64_t> next_roots;
  std::vector<plainroot_ui_widget*> old_rows;
  std::vector<plainroot_ui_widget*> removed_items;
  try {
    sort_siblings(next_nodes, &next_roots);
    if (!model_valid(next_nodes))
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    const uint64_t previous_selection = state->selected_id;
    const uint64_t previous_focus = state->focused_id;
    uint64_t recovered_focus = previous_focus;
    if (recovered_focus != 0 && !visible_node(next_nodes, recovered_focus)) {
      const auto still_present = next_nodes.find(recovered_focus);
      if (still_present != next_nodes.end()) {
        uint64_t parent = still_present->second.parent_id;
        size_t remaining = next_nodes.size();
        recovered_focus = 0;
        while (parent != 0 && remaining-- > 0) {
          if (visible_node(next_nodes, parent)) {
            recovered_focus = parent;
            break;
          }
          const auto ancestor = next_nodes.find(parent);
          parent = ancestor == next_nodes.end() ? 0
                                                : ancestor->second.parent_id;
        }
      } else {
        std::vector<uint64_t> previous_order;
        visible_order_into(state->nodes, state->roots, &previous_order);
        const auto position = std::find(previous_order.begin(),
                                        previous_order.end(), previous_focus);
        recovered_focus = 0;
        if (position != previous_order.end()) {
          const size_t index = static_cast<size_t>(position - previous_order.begin());
          for (size_t next = index + 1; next < previous_order.size(); ++next) {
            if (visible_node(next_nodes, previous_order[next])) {
              recovered_focus = previous_order[next];
              break;
            }
          }
          if (recovered_focus == 0) {
            for (size_t previous = index; previous > 0; --previous) {
              if (visible_node(next_nodes, previous_order[previous - 1])) {
                recovered_focus = previous_order[previous - 1];
                break;
              }
            }
          }
        }
      }
      if (recovered_focus == 0) {
        std::vector<uint64_t> next_order;
        visible_order_into(next_nodes, next_roots, &next_order);
        if (!next_order.empty()) recovered_focus = next_order.front();
      }
    }
    old_rows.reserve(next_nodes.size());
    removed_items.reserve(state->nodes.size());
    if (!plainroot::ui::widgets::tree_view_detail::
            rebuild_widget_hierarchy_internal(
            state, &next_nodes, next_roots, &old_rows, &removed_items))
      return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
    state->nodes = std::move(next_nodes);
    state->roots = std::move(next_roots);
    if (state->selected_id != 0) {
      const auto* selected = node_for(state, state->selected_id);
      if (selected == nullptr || !selected->enabled || !selected->selectable ||
          !visible_node(state->nodes, state->selected_id))
        state->selected_id = 0;
    }
    if (state->focused_id != recovered_focus) {
      state->focused_id = recovered_focus;
      state->focused_action_id = 0;
      if (state->owner->owner->focused != state->owner)
        state->owner->owner->focused = state->owner;
    }
    if (state->focused_action_id != 0) {
      auto* action = action_widget_for(state, state->focused_id,
                                       state->focused_action_id);
      if (action == nullptr) {
        state->focused_action_id = 0;
        state->owner->owner->focused = state->owner;
      } else if (state->owner->owner->focused != action) {
        state->owner->owner->focused = action;
      }
    }
    for (auto* row : old_rows)
      if (row != nullptr && !row->pending_destroy)
        (void)plainroot_ui_widget_destroy_subtree_v1(row);
    for (auto* item : removed_items)
      if (item != nullptr && !item->pending_destroy)
        (void)plainroot_ui_widget_destroy_subtree_v1(item);
    for (auto& [id, node] : state->nodes) {
      node.item_widget->accessible_name = node.label;
      node.item_widget->accessible_description = node.description;
      if (node.label_widget != nullptr)
        node.label_widget->color_role = id == state->selected_id
            ? PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3
            : PLAINROOT_UI_COLOR_ON_SURFACE_V3;
    }
    if (previous_selection != state->selected_id) {
      queue_event(state, PLAINROOT_UI_TREE_EVENT_SELECTION_CHANGED,
                  PLAINROOT_UI_TREE_SOURCE_PROGRAMMATIC,
                  state->selected_id, state->selected_id != 0 ? 1U : 0U);
      if (previous_selection != 0)
        notify_node(state, previous_selection,
                    PLAINROOT_UI_ACCESSIBILITY_CHANGE_STATE);
      if (state->selected_id != 0)
        notify_node(state, state->selected_id,
                    PLAINROOT_UI_ACCESSIBILITY_CHANGE_STATE);
    }
    if (previous_focus != state->focused_id) {
      queue_event(state, PLAINROOT_UI_TREE_EVENT_FOCUS_CHANGED,
                  PLAINROOT_UI_TREE_SOURCE_PROGRAMMATIC, state->focused_id);
      if (previous_focus != 0)
        notify_node(state, previous_focus,
                    PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS);
      if (state->focused_id != 0)
        notify_node(state, state->focused_id,
                    PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS);
    }
    plainroot::ui::widgets::queue_accessibility_change_internal(
        state->owner->owner, state->owner->accessibility_id,
        PLAINROOT_UI_ACCESSIBILITY_CHANGE_TREE);
    mark_tree_dirty(state);
    dispatch_events(state);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

plainroot_ui_result_v1 copy_descriptor(
    const plainroot_ui_tree_node_v1& source,
    plainroot_ui_tree_node_data* destination) {
  if (destination == nullptr || source.struct_size < sizeof(source) ||
      source.id == 0 || !valid_text(source.label_utf8, source.label_length, true) ||
      !valid_text(source.description_utf8, source.description_length, false) ||
      !valid_bool(source.enabled) || !valid_bool(source.visible) ||
      !valid_bool(source.selectable) || !valid_bool(source.can_have_children) ||
      !valid_bool(source.expanded) ||
      (source.children_state != PLAINROOT_UI_TREE_CHILDREN_UNLOADED &&
       source.children_state != PLAINROOT_UI_TREE_CHILDREN_LOADED) ||
      source.action_count > 256 ||
      (source.action_count != 0 && source.actions == nullptr) ||
      (source.icon != 0 && (source.icon < PLAINROOT_UI_ICON_ADD ||
                           source.icon > PLAINROOT_UI_ICON_INSERT_DRIVE_FILE)))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  plainroot_ui_tree_node_data next = *destination;
  next.id = source.id;
  next.parent_id = source.parent_id;
  next.sibling_order = source.sibling_order;
  next.label.assign(source.label_utf8, source.label_length);
  next.description.assign(source.description_utf8 == nullptr ? ""
                                                             : source.description_utf8,
                          source.description_length);
  next.icon = source.icon;
  next.enabled = source.enabled != 0;
  next.visible = source.visible != 0;
  next.selectable = source.selectable != 0;
  next.can_have_children = source.can_have_children != 0;
  next.expanded = source.expanded != 0;
  next.children_state = source.children_state;
  next.has_loaded_children_snapshot =
      source.children_state == PLAINROOT_UI_TREE_CHILDREN_LOADED;
  next.request_token = 0;
  std::unordered_set<uint64_t> action_ids;
  std::vector<plainroot_ui_tree_action_data> actions;
  actions.reserve(source.action_count);
  for (size_t index = 0; index < source.action_count; ++index) {
    const auto& action = source.actions[index];
    if (action.struct_size < sizeof(action) || action.id == 0 ||
        !action_ids.insert(action.id).second ||
        !valid_text(action.label_utf8, action.label_length, false) ||
        !valid_text(action.accessible_name_utf8,
                    action.accessible_name_length, true) ||
        !valid_text(action.description_utf8, action.description_length, false) ||
        (action.flags & ~(PLAINROOT_UI_TREE_ACTION_ENABLED |
                          PLAINROOT_UI_TREE_ACTION_VISIBLE)) != 0 ||
        (action.label_length == 0 && action.icon == 0) ||
        (action.label_length != 0 && action.icon != 0) ||
        (action.icon != 0 && (action.icon < PLAINROOT_UI_ICON_ADD ||
                             action.icon > PLAINROOT_UI_ICON_INSERT_DRIVE_FILE)))
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    plainroot_ui_tree_action_data copied;
    copied.id = action.id;
    copied.label.assign(action.label_utf8 == nullptr ? "" : action.label_utf8,
                        action.label_length);
    copied.accessible_name.assign(action.accessible_name_utf8,
                                  action.accessible_name_length);
    copied.description.assign(action.description_utf8 == nullptr ? ""
                                                                  : action.description_utf8,
                             action.description_length);
    copied.icon = action.icon;
    copied.enabled = (action.flags & PLAINROOT_UI_TREE_ACTION_ENABLED) != 0;
    copied.visible = (action.flags & PLAINROOT_UI_TREE_ACTION_VISIBLE) != 0;
    actions.push_back(std::move(copied));
  }
  next.actions = std::move(actions);
  if (!next.can_have_children && (next.expanded || !next.children.empty()))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *destination = std::move(next);
  return PLAINROOT_UI_RESULT_OK;
}

uint64_t parent_of(const tree_nodes& nodes, uint64_t id) {
  const auto found = nodes.find(id);
  return found == nodes.end() ? 0 : found->second.parent_id;
}

void erase_subtree(tree_nodes* nodes, uint64_t root_id) {
  if (nodes == nullptr) return;
  std::vector<uint64_t> stack{root_id};
  while (!stack.empty()) {
    const uint64_t id = stack.back();
    stack.pop_back();
    const auto found = nodes->find(id);
    if (found == nodes->end()) continue;
    stack.insert(stack.end(), found->second.children.begin(),
                 found->second.children.end());
    nodes->erase(found);
  }
}

std::string fold_utf8(const std::string& text) {
  UErrorCode status = U_ZERO_ERROR;
  int32_t utf16_length = 0;
  u_strFromUTF8(nullptr, 0, &utf16_length, text.data(),
                static_cast<int32_t>(text.size()), &status);
  if (status != U_BUFFER_OVERFLOW_ERROR && U_FAILURE(status)) return {};
  status = U_ZERO_ERROR;
  std::vector<UChar> utf16(static_cast<size_t>(utf16_length) + 1U);
  u_strFromUTF8(utf16.data(), static_cast<int32_t>(utf16.size()),
                &utf16_length, text.data(), static_cast<int32_t>(text.size()),
                &status);
  if (U_FAILURE(status)) return {};
  status = U_ZERO_ERROR;
  int32_t folded_length = u_strFoldCase(nullptr, 0, utf16.data(), utf16_length,
                                        U_FOLD_CASE_DEFAULT, &status);
  if (status != U_BUFFER_OVERFLOW_ERROR && U_FAILURE(status)) return {};
  status = U_ZERO_ERROR;
  std::vector<UChar> folded(static_cast<size_t>(folded_length) + 1U);
  folded_length = u_strFoldCase(folded.data(), static_cast<int32_t>(folded.size()),
                                utf16.data(), utf16_length,
                                U_FOLD_CASE_DEFAULT, &status);
  if (U_FAILURE(status)) return {};
  status = U_ZERO_ERROR;
  int32_t output_length = 0;
  u_strToUTF8(nullptr, 0, &output_length, folded.data(), folded_length, &status);
  if (status != U_BUFFER_OVERFLOW_ERROR && U_FAILURE(status)) return {};
  status = U_ZERO_ERROR;
  std::string output(static_cast<size_t>(output_length), '\0');
  u_strToUTF8(output.data(), output_length, &output_length, folded.data(),
              folded_length, &status);
  return U_FAILURE(status) ? std::string{} : output;
}

bool utf8_prefix(const std::string& value, const std::string& prefix) {
  return value.size() >= prefix.size() &&
         value.compare(0, prefix.size(), prefix) == 0;
}

}  // namespace

namespace plainroot::ui::widgets::tree_view_detail {

plainroot_ui_tree_state* state_for_internal(plainroot_ui_widget* tree) {
  return state_for(tree);
}

const plainroot_ui_tree_state* state_for_internal(
    const plainroot_ui_widget* tree) {
  return state_for(tree);
}

bool owns_tree_internal(const plainroot_ui_tree_state* state) {
  return owns_tree(state);
}

bool valid_bool_internal(uint32_t value) { return valid_bool(value); }

bool valid_text_internal(const char* text, uint32_t length, bool required) {
  return valid_text(text, length, required);
}

plainroot_ui_widget* create_tree_container_internal(
    plainroot_ui_context* context, uint32_t role, uint32_t axis) {
  auto* container = create_widget_internal(context, role, 0.0F);
  if (container != nullptr) container->axis = axis;
  return container;
}

plainroot_ui_tree_node_data* node_for_internal(
    plainroot_ui_tree_state* state, uint64_t node_id) {
  return node_for(state, node_id);
}

const plainroot_ui_tree_node_data* node_for_internal(
    const plainroot_ui_tree_state* state, uint64_t node_id) {
  return node_for(state, node_id);
}

bool visible_node_internal(const plainroot_ui_tree_state* state,
                           uint64_t node_id) {
  return state != nullptr && visible_node(state->nodes, node_id);
}

uint32_t node_level_internal(const tree_nodes& nodes, uint64_t node_id) {
  return node_level(nodes, node_id);
}

std::vector<uint64_t> visible_order_internal(
    const plainroot_ui_tree_state* state) {
  return visible_order(state);
}

void queue_event_internal(plainroot_ui_tree_state* state, uint32_t kind,
                          uint32_t source, uint64_t node_id, uint32_t value,
                          uint64_t action_id, uint64_t request_token) {
  queue_event(state, kind, source, node_id, value, action_id, request_token);
}

void dispatch_events_internal(plainroot_ui_tree_state* state) {
  dispatch_events(state);
}

void notify_node_internal(plainroot_ui_tree_state* state, uint64_t node_id,
                          uint32_t changes) {
  notify_node(state, node_id, changes);
}

void mark_tree_dirty_internal(plainroot_ui_tree_state* state) {
  mark_tree_dirty(state);
}

void set_focused_node_internal(plainroot_ui_tree_state* state,
                               uint64_t node_id, uint32_t source) {
  set_focused_node(state, node_id, source);
}

void set_selected_node_internal(plainroot_ui_tree_state* state,
                                uint64_t node_id, uint32_t source) {
  set_selected_node(state, node_id, source);
}

uint64_t first_action_internal(const plainroot_ui_tree_node_data* node) {
  return first_action(node);
}

plainroot_ui_widget* action_widget_for_internal(
    plainroot_ui_tree_state* state, uint64_t node_id, uint64_t action_id) {
  return action_widget_for(state, node_id, action_id);
}

void start_child_request_internal(plainroot_ui_tree_state* state,
                                  plainroot_ui_tree_node_data* node,
                                  uint32_t source) {
  start_child_request(state, node, source);
}

plainroot_ui_result_v1 commit_model_internal(
    plainroot_ui_tree_state* state, tree_nodes&& nodes) {
  return commit_model(state, std::move(nodes));
}

plainroot_ui_result_v1 copy_descriptor_internal(
    const plainroot_ui_tree_node_v1& source,
    plainroot_ui_tree_node_data* destination) {
  return copy_descriptor(source, destination);
}

uint64_t parent_of_internal(const tree_nodes& nodes, uint64_t node_id) {
  return parent_of(nodes, node_id);
}

void erase_subtree_internal(tree_nodes* nodes, uint64_t root_id) {
  erase_subtree(nodes, root_id);
}

std::string fold_utf8_internal(const std::string& text) {
  return fold_utf8(text);
}

bool utf8_prefix_internal(const std::string& value,
                          const std::string& prefix) {
  return utf8_prefix(value, prefix);
}

}  // namespace plainroot::ui::widgets::tree_view_detail

namespace plainroot::ui::widgets {

plainroot_ui_result_v1 tree_view_set_expanded_internal(
    plainroot_ui_widget* tree, uint64_t node_id, uint32_t expanded,
    uint32_t source) {
  auto* state = state_for(tree);
  auto* node = node_for(state, node_id);
  if (!owns_tree(state) || node == nullptr || !valid_bool(expanded) ||
      (expanded != 0 && (!node->enabled || !node->can_have_children)))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool next = expanded != 0;
  if (node->expanded == next) return PLAINROOT_UI_RESULT_OK;
  plainroot::ui::widgets::context_operation_scope operation(tree->owner);
  plainroot_ui_tree_node_data updated = *node;
  updated.expanded = next;
  plainroot_ui_widget* next_row = nullptr;
  if (!tree_view_detail::build_row_internal(
          state, node_id, &updated, node_level(state->nodes, node_id),
          &next_row))
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  auto* item = node->item_widget;
  const auto row_position = std::find(item->children.begin(), item->children.end(),
                                      node->row_widget);
  if (row_position == item->children.end())
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  auto* old_row = node->row_widget;
  old_row->parent = nullptr;
  next_row->parent = item;
  *row_position = next_row;
  *node = std::move(updated);
  node->row_widget = next_row;
  node->children_group_widget->presence_visible = next;
  (void)plainroot_ui_widget_destroy_subtree_v1(old_row);
  if (!next && state->focused_id != 0 && state->focused_id != node_id &&
      !visible_node(state->nodes, state->focused_id))
    set_focused_node(state, node_id, source);
  queue_event(state, PLAINROOT_UI_TREE_EVENT_EXPANSION_CHANGED, source,
              node_id, next ? 1U : 0U);
  notify_node(state, node_id, PLAINROOT_UI_ACCESSIBILITY_CHANGE_STATE);
  if (next && state->callback != nullptr &&
      (node->children_state == PLAINROOT_UI_TREE_CHILDREN_UNLOADED ||
       node->children_state == PLAINROOT_UI_TREE_CHILDREN_ERROR))
    start_child_request(state, node, source);
  mark_tree_dirty(state);
  dispatch_events(state);
  return PLAINROOT_UI_RESULT_OK;
}


}  // namespace plainroot::ui::widgets
