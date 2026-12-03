#include "widget_tree_view_internal.hpp"

#include <algorithm>

namespace {

using plainroot::ui::widgets::tree_view_detail::tree_nodes;

plainroot_ui_widget* create_box(plainroot_ui_context* context, uint32_t role,
                                uint32_t axis, float spacing = 0.0F) {
  auto* box = plainroot::ui::widgets::create_widget_internal(context, role, 0.0F);
  if (box != nullptr) {
    box->axis = axis;
    box->spacing = spacing;
  }
  return box;
}

plainroot_ui_widget* create_status_label(plainroot_ui_context* context,
                                         const std::string& text,
                                         bool decorative) {
  auto* label = plainroot_ui_label_create_v1(
      context, text.data(), static_cast<uint32_t>(text.size()),
      PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, 0.0F);
  if (label != nullptr) label->accessibility_decorative = decorative;
  return label;
}

plainroot_ui_widget* create_tree_icon(plainroot_ui_context* context,
                                      uint32_t icon, float size) {
  return plainroot_ui_icon_create_v2(context, icon, size,
                                     PLAINROOT_UI_COLOR_ON_SURFACE_V3,
                                     nullptr, 0, 1, 0.0F);
}

plainroot_ui_widget* make_action_widget(plainroot_ui_tree_state* state,
                                        uint64_t node_id,
                                        plainroot_ui_tree_action_data* action) {
  auto* context = state->owner->owner;
  plainroot_ui_widget* button = nullptr;
  if (!action->label.empty()) {
    button = plainroot_ui_button_create_v1(
        context, action->label.data(), static_cast<uint32_t>(action->label.size()),
        0.0F, nullptr, nullptr);
    if (button != nullptr)
      (void)plainroot_ui_button_set_style_v1(button,
                                             PLAINROOT_UI_BUTTON_STYLE_FLAT);
  } else if (action->icon != 0) {
    button = plainroot_ui_icon_button_create_v1(
        context, action->icon, action->accessible_name.data(),
        static_cast<uint32_t>(action->accessible_name.size()), 0.0F, nullptr,
        nullptr);
  }
  if (button == nullptr) return nullptr;
  button->tree_owner = state->owner;
  button->tree_node_id = node_id;
  button->tree_action_id = action->id;
  button->callback = [](void* data, plainroot_ui_widget* activated) {
    auto* tree = static_cast<plainroot_ui_widget*>(data);
    auto* tree_state =
        plainroot::ui::widgets::tree_view_detail::state_for_internal(tree);
    if (tree_state == nullptr || activated == nullptr ||
        plainroot::ui::widgets::tree_view_detail::node_for_internal(
            tree_state, activated->tree_node_id) == nullptr)
      return;
    plainroot::ui::widgets::context_operation_scope operation(tree->owner);
    plainroot::ui::widgets::tree_view_detail::queue_event_internal(
        tree_state, PLAINROOT_UI_TREE_EVENT_ACTION_ACTIVATED,
        tree->owner->pointer_modality ? PLAINROOT_UI_TREE_SOURCE_POINTER
                                      : PLAINROOT_UI_TREE_SOURCE_KEYBOARD,
        activated->tree_node_id, 0, activated->tree_action_id);
    plainroot::ui::widgets::tree_view_detail::dispatch_events_internal(
        tree_state);
  };
  button->callback_data = state->owner;
  button->enabled = action->enabled;
  button->presence_visible = action->visible;
  button->accessible_name = action->accessible_name;
  button->accessible_description = action->description;
  if (button->accessible_name.empty()) return nullptr;
  return button;
}

bool build_row(plainroot_ui_tree_state* state, uint64_t node_id,
               plainroot_ui_tree_node_data* node, uint32_t level,
               plainroot_ui_widget** result) {
  if (result == nullptr || node == nullptr) return false;
  auto* context = state->owner->owner;
  const float gap = plainroot::ui::widgets::spacing_token_internal(
      context, PLAINROOT_UI_SPACE_2);
  auto* row = create_box(context, PLAINROOT_UI_WIDGET_TREE_ROW,
                         PLAINROOT_UI_AXIS_HORIZONTAL, gap);
  if (row == nullptr) return false;
  row->tree_owner = state->owner;
  row->tree_node_id = node_id;
  row->minimum_height = 48.0F;

  auto* indent = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_CONTAINER, 0.0F);
  if (indent == nullptr ||
      plainroot_ui_widget_set_minimum_size_v1(
          indent, static_cast<float>(std::min<uint32_t>(level - 1, 32U) * 16U),
          1.0F) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_widget_add_child_v1(row, indent) != PLAINROOT_UI_RESULT_OK)
    return false;
  node->indent_widget = indent;

  if (node->can_have_children) {
    const uint32_t icon = node->expanded ? PLAINROOT_UI_ICON_EXPAND_MORE
                                         : PLAINROOT_UI_ICON_CHEVRON_RIGHT;
    node->expander_widget = create_tree_icon(context, icon, 20.0F);
  } else {
    node->expander_widget = plainroot::ui::widgets::create_widget_internal(
        context, PLAINROOT_UI_WIDGET_CONTAINER, 0.0F);
    if (node->expander_widget != nullptr)
      (void)plainroot_ui_widget_set_minimum_size_v1(
          node->expander_widget, 24.0F, 24.0F);
  }
  if (node->expander_widget == nullptr ||
      plainroot_ui_widget_add_child_v1(row, node->expander_widget) !=
          PLAINROOT_UI_RESULT_OK)
    return false;

  node->icon_widget = node->icon == 0
      ? nullptr : create_tree_icon(context, node->icon, 20.0F);
  if (node->icon != 0 &&
      (node->icon_widget == nullptr ||
       plainroot_ui_widget_add_child_v1(row, node->icon_widget) !=
           PLAINROOT_UI_RESULT_OK))
    return false;

  node->label_widget = plainroot_ui_label_create_v1(
      context, node->label.data(), static_cast<uint32_t>(node->label.size()),
      state->selected_id == node_id
          ? PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3
          : PLAINROOT_UI_COLOR_ON_SURFACE_V3,
      1.0F);
  if (node->label_widget == nullptr ||
      plainroot_ui_widget_add_child_v1(row, node->label_widget) !=
          PLAINROOT_UI_RESULT_OK)
    return false;
  node->label_widget->enabled = node->enabled;

  node->action_group_widget = create_box(
      context, PLAINROOT_UI_WIDGET_TREE_ACTION_GROUP,
      PLAINROOT_UI_AXIS_HORIZONTAL,
      plainroot::ui::widgets::spacing_token_internal(
          context, PLAINROOT_UI_SPACE_1));
  if (node->action_group_widget == nullptr) return false;
  node->action_group_widget->tree_owner = state->owner;
  node->action_group_widget->tree_node_id = node_id;
  node->action_group_widget->presence_visible = std::any_of(
      node->actions.begin(), node->actions.end(),
      [](const auto& action) { return action.visible; });
  node->action_group_widget->children.reserve(node->actions.size());
  for (auto& action : node->actions) {
    action.widget = make_action_widget(state, node_id, &action);
    if (action.widget == nullptr ||
        plainroot_ui_widget_add_child_v1(node->action_group_widget,
                                         action.widget) !=
            PLAINROOT_UI_RESULT_OK)
      return false;
  }
  if (plainroot_ui_widget_add_child_v1(row, node->action_group_widget) !=
      PLAINROOT_UI_RESULT_OK)
    return false;
  *result = row;
  return true;
}

bool build_node_widgets(plainroot_ui_tree_state* state, uint64_t id,
                        plainroot_ui_tree_node_data* node,
                        uint32_t level) {
  auto* context = state->owner->owner;
  node->item_widget = create_box(context, PLAINROOT_UI_WIDGET_TREE_ITEM,
                                 PLAINROOT_UI_AXIS_VERTICAL);
  node->children_group_widget = create_box(
      context, PLAINROOT_UI_WIDGET_TREE_GROUP, PLAINROOT_UI_AXIS_VERTICAL);
  if (node->item_widget == nullptr || node->children_group_widget == nullptr)
    return false;
  node->item_widget->tree_owner = state->owner;
  node->item_widget->tree_node_id = id;
  node->item_widget->accessible_name = node->label;
  node->item_widget->accessible_description = node->description;
  node->item_widget->enabled = node->enabled;
  node->children_group_widget->tree_owner = state->owner;
  node->children_group_widget->tree_node_id = id;
  node->children_group_widget->presence_visible = node->expanded;
  node->children_group_widget->children.reserve(2);
  if (!build_row(state, id, node, level, &node->row_widget)) return false;
  if (plainroot_ui_widget_add_child_v1(node->item_widget, node->row_widget) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_widget_add_child_v1(node->item_widget,
                                       node->children_group_widget) !=
          PLAINROOT_UI_RESULT_OK)
    return false;
  return true;
}

bool same_actions(const std::vector<plainroot_ui_tree_action_data>& left,
                  const std::vector<plainroot_ui_tree_action_data>& right) {
  if (left.size() != right.size()) return false;
  for (size_t index = 0; index < left.size(); ++index) {
    const auto& a = left[index];
    const auto& b = right[index];
    if (a.id != b.id || a.label != b.label ||
        a.accessible_name != b.accessible_name ||
        a.description != b.description || a.icon != b.icon ||
        a.enabled != b.enabled || a.visible != b.visible)
      return false;
  }
  return true;
}

bool row_changed(const plainroot_ui_tree_node_data& old_node,
                 const plainroot_ui_tree_node_data& next_node,
                 const tree_nodes& old_nodes, const tree_nodes& next_nodes) {
  return old_node.label != next_node.label ||
         old_node.icon != next_node.icon ||
         old_node.enabled != next_node.enabled ||
         old_node.can_have_children != next_node.can_have_children ||
         old_node.expanded != next_node.expanded ||
         old_node.parent_id != next_node.parent_id ||
         plainroot::ui::widgets::tree_view_detail::node_level_internal(
             old_nodes, old_node.id) !=
             plainroot::ui::widgets::tree_view_detail::node_level_internal(
                 next_nodes, next_node.id) ||
         !same_actions(old_node.actions, next_node.actions);
}

void update_status_widget(plainroot_ui_tree_node_data* node) {
  if (node == nullptr || node->status_widget == nullptr) return;
  node->status_widget->presence_visible =
      node->children_state == PLAINROOT_UI_TREE_CHILDREN_LOADING ||
      node->children_state == PLAINROOT_UI_TREE_CHILDREN_ERROR;
}

bool rebuild_widget_hierarchy(
    plainroot_ui_tree_state* state, tree_nodes* next_nodes,
    const std::vector<uint64_t>& next_roots,
    std::vector<plainroot_ui_widget*>* old_rows,
    std::vector<plainroot_ui_widget*>* removed_items) {
  auto* tree = state->owner;
  try {
    tree->children.reserve(next_roots.size());
    for (auto& [id, node] : *next_nodes) {
      const auto old = state->nodes.find(id);
      const bool is_new = old == state->nodes.end() ||
                          old->second.item_widget == nullptr;
      const bool replace_row = !is_new && row_changed(
          old->second, node, state->nodes, *next_nodes);
      if (is_new) {
        if (!build_node_widgets(
                state, id, &node,
                plainroot::ui::widgets::tree_view_detail::node_level_internal(
                    *next_nodes, id)))
          return false;
      } else {
        node.item_widget = old->second.item_widget;
        node.children_group_widget = old->second.children_group_widget;
        if (replace_row) {
          if (!build_row(
                  state, id, &node,
                  plainroot::ui::widgets::tree_view_detail::node_level_internal(
                      *next_nodes, id),
                  &node.row_widget))
            return false;
          old_rows->push_back(old->second.row_widget);
        } else {
          node.row_widget = old->second.row_widget;
          node.expander_widget = old->second.expander_widget;
          node.indent_widget = old->second.indent_widget;
          node.icon_widget = old->second.icon_widget;
          node.label_widget = old->second.label_widget;
          node.action_group_widget = old->second.action_group_widget;
          for (size_t index = 0; index < node.actions.size(); ++index)
            node.actions[index].widget = old->second.actions[index].widget;
        }
        node.status_widget = old->second.status_widget;
        const bool needs_error_status =
            node.children_state == PLAINROOT_UI_TREE_CHILDREN_ERROR &&
            (old->second.children_state != PLAINROOT_UI_TREE_CHILDREN_ERROR ||
             old->second.error_message != node.error_message);
        if (needs_error_status) {
          auto* status = create_status_label(state->owner->owner,
                                             node.error_message, false);
          if (status == nullptr) return false;
          status->tree_owner = state->owner;
          status->tree_node_id = id;
          (void)plainroot_ui_widget_set_minimum_size_v1(status, 0.0F, 32.0F);
          if (node.status_widget != nullptr)
            old_rows->push_back(node.status_widget);
          node.status_widget = status;
        }
      }
      if (node.item_widget->children.capacity() < 2)
        node.item_widget->children.reserve(2);
      node.item_widget->accessible_name.reserve(node.label.size());
      node.item_widget->accessible_description.reserve(node.description.size());
      const size_t status_count = node.status_widget == nullptr ? 0U : 1U;
      node.children_group_widget->children.reserve(
          status_count + node.children.size());
    }
    for (const auto& [id, old] : state->nodes)
      if (next_nodes->find(id) == next_nodes->end() && old.item_widget != nullptr)
        removed_items->push_back(old.item_widget);

    /* All capacity changes and widget construction have completed. The commit
     * below only moves owned values and writes into reserved child arrays. */
    for (const auto& [id, old] : state->nodes) {
      if (next_nodes->contains(id)) continue;
      // Each removed item is destroyed separately. Its former child items
      // may be reparented or queued for destruction in the same UI event.
      auto& children = old.children_group_widget->children;
      std::erase_if(children, [](auto* child) {
        return child->role == PLAINROOT_UI_WIDGET_TREE_ITEM;
      });
    }
    for (auto& [id, node] : *next_nodes) {
      const auto old = state->nodes.find(id);
      node.item_widget->accessible_name = node.label;
      node.item_widget->accessible_description = node.description;
      node.item_widget->enabled = node.enabled;
      node.item_widget->presence_visible = node.visible;
      node.children_group_widget->presence_visible = node.expanded;
      update_status_widget(&node);
      if (old == state->nodes.end() || old->second.row_widget != node.row_widget) {
        for (auto* child : node.item_widget->children)
          if (child->role == PLAINROOT_UI_WIDGET_TREE_ROW) child->parent = nullptr;
        node.item_widget->children.clear();
        node.row_widget->parent = node.item_widget;
        node.item_widget->children.push_back(node.row_widget);
        node.children_group_widget->parent = node.item_widget;
        node.item_widget->children.push_back(node.children_group_widget);
      }
      node.children_group_widget->children.clear();
      if (node.status_widget != nullptr && node.status_widget->presence_visible) {
        node.status_widget->parent = node.children_group_widget;
        node.children_group_widget->children.push_back(node.status_widget);
      } else if (node.status_widget != nullptr) {
        node.status_widget->parent = nullptr;
      }
      for (uint64_t child_id : node.children) {
        auto& child = next_nodes->at(child_id);
        child.item_widget->parent = node.children_group_widget;
        node.children_group_widget->children.push_back(child.item_widget);
      }
    }
    for (auto* old : *removed_items) old->parent = nullptr;
    tree->children.clear();
    for (uint64_t root_id : next_roots) {
      auto& root = next_nodes->at(root_id);
      root.item_widget->parent = tree;
      tree->children.push_back(root.item_widget);
    }
    return true;
  } catch (...) {
    return false;
  }
}

}  // namespace

namespace plainroot::ui::widgets::tree_view_detail {

plainroot_ui_widget* create_status_label_internal(
    plainroot_ui_context* context, const std::string& text, bool decorative) {
  return create_status_label(context, text, decorative);
}

void update_status_widget_internal(plainroot_ui_tree_node_data* node) {
  update_status_widget(node);
}

bool rebuild_widget_hierarchy_internal(
    plainroot_ui_tree_state* state, tree_nodes* next_nodes,
    const std::vector<uint64_t>& next_roots,
    std::vector<plainroot_ui_widget*>* old_rows,
    std::vector<plainroot_ui_widget*>* removed_items) {
  return rebuild_widget_hierarchy(state, next_nodes, next_roots, old_rows,
                                  removed_items);
}

bool build_row_internal(plainroot_ui_tree_state* state, uint64_t node_id,
                        plainroot_ui_tree_node_data* node, uint32_t level,
                        plainroot_ui_widget** result) {
  return build_row(state, node_id, node, level, result);
}

}  // namespace plainroot::ui::widgets::tree_view_detail
