#include "widget_tree_view_internal.hpp"

#include <algorithm>
#include <cmath>

namespace plainroot::ui::widgets {

using namespace tree_view_detail;

plainroot_ui_widget* tree_view_root_for_widget_internal(
    const plainroot_ui_widget* widget) {
  for (auto* current = const_cast<plainroot_ui_widget*>(widget);
       current != nullptr; current = current->parent) {
    if (current->role == PLAINROOT_UI_WIDGET_TREE &&
        current->tree_state != nullptr)
      return current;
    if (current->tree_owner != nullptr) return current->tree_owner;
  }
  return nullptr;
}

void tree_view_focus_initial_internal(plainroot_ui_widget* tree,
                                      uint32_t source) {
  auto* state = state_for_internal(tree);
  if (state == nullptr) return;
  if (state->focused_id != 0 && visible_node_internal(state, state->focused_id))
    return;
  uint64_t next = 0;
  if (state->selected_id != 0 && visible_node_internal(state, state->selected_id))
    next = state->selected_id;
  else {
    const auto order = visible_order_internal(state);
    next = order.empty() ? 0 : order.front();
  }
  if (next != 0) {
    set_focused_node_internal(state, next, source);
    dispatch_events_internal(state);
  }
}

bool tree_view_handle_text_internal(plainroot_ui_context* context,
                                    const char* utf8, uint32_t length) {
  if (context == nullptr || utf8 == nullptr || length == 0 ||
      context->focused == nullptr)
    return false;
  auto* tree = tree_view_root_for_widget_internal(context->focused);
  auto* state = state_for_internal(tree);
  if (state == nullptr || context->focused != tree ||
      state->focused_action_id != 0 || length > 256)
    return false;
  std::string incoming(utf8, length);
  const std::string folded = fold_utf8_internal(incoming);
  if (folded.empty()) return false;
  const auto now = std::chrono::steady_clock::now();
  if (now >= state->typeahead_deadline) state->typeahead.clear();
  if (state->typeahead.size() + folded.size() > 256) state->typeahead.clear();
  state->typeahead += folded;
  state->typeahead_deadline = now + std::chrono::milliseconds(750);
  const auto order = visible_order_internal(state);
  if (order.empty()) return true;
  const auto current = std::find(order.begin(), order.end(), state->focused_id);
  size_t start = current == order.end()
      ? 0U
      : (static_cast<size_t>(current - order.begin()) + 1U) % order.size();
  for (size_t offset = 0; offset < order.size(); ++offset) {
    const uint64_t id = order[(start + offset) % order.size()];
    const auto* node = node_for_internal(state, id);
    if (node != nullptr && node->enabled &&
        utf8_prefix_internal(fold_utf8_internal(node->label), state->typeahead)) {
      set_focused_node_internal(state, id, PLAINROOT_UI_TREE_SOURCE_KEYBOARD);
      break;
    }
  }
  dispatch_events_internal(state);
  return true;
}

bool tree_view_handle_key_internal(plainroot_ui_context* context,
                                   const plainroot_ui_event_v1* event) {
  if (context == nullptr || event == nullptr || context->focused == nullptr)
    return false;
  auto* tree = tree_view_root_for_widget_internal(context->focused);
  auto* state = state_for_internal(tree);
  if (state == nullptr) return false;
  if (event->type == PLAINROOT_UI_EVENT_KEY_UP) {
    if (event->key == PLAINROOT_UI_KEY_F2) state->f2_down = false;
    if (event->key == PLAINROOT_UI_KEY_ENTER ||
        event->key == PLAINROOT_UI_KEY_SPACE)
      state->activation_key_down = 0;
    return false;
  }
  if (event->type != PLAINROOT_UI_EVENT_KEY_DOWN) return false;
  const bool action_mode = state->focused_action_id != 0 &&
      context->focused != tree &&
      tree_view_root_for_widget_internal(context->focused) == tree;
  if (event->key == PLAINROOT_UI_KEY_F2) {
    if (state->f2_down) return true;
    state->f2_down = true;
    if (action_mode) {
      state->focused_action_id = 0;
      context->focused = tree;
      context->focused_link_run = static_cast<size_t>(-1);
      plainroot::ui::widgets::mark_dirty(context);
      return true;
    }
    auto* node = node_for_internal(state, state->focused_id);
    const uint64_t action = first_action_internal(node);
    if (action != 0) {
      state->focused_action_id = action;
      context->focused = action_widget_for_internal(state, state->focused_id, action);
      context->focused_link_run = static_cast<size_t>(-1);
      plainroot::ui::widgets::mark_dirty(context);
    }
    return true;
  }
  if (action_mode) {
    if (event->key == PLAINROOT_UI_KEY_ESCAPE) {
      state->focused_action_id = 0;
      context->focused = tree;
      context->focused_link_run = static_cast<size_t>(-1);
      plainroot::ui::widgets::mark_dirty(context);
      return true;
    }
    if (event->key == PLAINROOT_UI_KEY_LEFT ||
        event->key == PLAINROOT_UI_KEY_RIGHT) {
      auto* node = node_for_internal(state, state->focused_id);
      if (node == nullptr || node->actions.empty()) return true;
      std::vector<const plainroot_ui_tree_action_data*> actions;
      for (const auto& action : node->actions)
        if (action.visible && action.enabled) actions.push_back(&action);
      if (actions.empty()) return true;
      auto current = std::find_if(actions.begin(), actions.end(),
          [state](const auto* action) {
            return action->id == state->focused_action_id;
          });
      size_t index = current == actions.end()
          ? 0U : static_cast<size_t>(current - actions.begin());
      const bool reverse = (event->key == PLAINROOT_UI_KEY_LEFT) !=
          (plainroot::ui::widgets::text_direction_internal(tree) ==
           PLAINROOT_UI_TEXT_RTL);
      index = reverse ? (index + actions.size() - 1U) % actions.size()
                      : (index + 1U) % actions.size();
      state->focused_action_id = actions[index]->id;
      context->focused = actions[index]->widget;
      context->focused_link_run = static_cast<size_t>(-1);
      plainroot::ui::widgets::mark_dirty(context);
      return true;
    }
    return false;
  }
  if (context->focused != tree) return false;
  const auto order = visible_order_internal(state);
  if (order.empty()) return event->key == PLAINROOT_UI_KEY_UP ||
                               event->key == PLAINROOT_UI_KEY_DOWN ||
                               event->key == PLAINROOT_UI_KEY_HOME ||
                               event->key == PLAINROOT_UI_KEY_END;
  auto current = std::find(order.begin(), order.end(), state->focused_id);
  if (current == order.end()) {
    const uint64_t first = order.front();
    if (event->key == PLAINROOT_UI_KEY_UP ||
        event->key == PLAINROOT_UI_KEY_DOWN ||
        event->key == PLAINROOT_UI_KEY_LEFT ||
        event->key == PLAINROOT_UI_KEY_RIGHT ||
        event->key == PLAINROOT_UI_KEY_SPACE ||
        event->key == PLAINROOT_UI_KEY_ENTER) {
      set_focused_node_internal(state, first,
                                PLAINROOT_UI_TREE_SOURCE_KEYBOARD);
      current = order.begin();
      if (event->key != PLAINROOT_UI_KEY_LEFT &&
          event->key != PLAINROOT_UI_KEY_RIGHT) {
        dispatch_events_internal(state);
        return true;
      }
    }
  }
  size_t index = current == order.end() ? 0U
                 : static_cast<size_t>(current - order.begin());
  switch (event->key) {
    case PLAINROOT_UI_KEY_UP:
      if (index > 0) set_focused_node_internal(state, order[index - 1],
                                       PLAINROOT_UI_TREE_SOURCE_KEYBOARD);
      dispatch_events_internal(state);
      return true;
    case PLAINROOT_UI_KEY_DOWN:
      if (index + 1 < order.size()) set_focused_node_internal(
          state, order[index + 1], PLAINROOT_UI_TREE_SOURCE_KEYBOARD);
      dispatch_events_internal(state);
      return true;
    case PLAINROOT_UI_KEY_HOME:
      set_focused_node_internal(state, order.front(), PLAINROOT_UI_TREE_SOURCE_KEYBOARD);
      dispatch_events_internal(state);
      return true;
    case PLAINROOT_UI_KEY_END:
      set_focused_node_internal(state, order.back(), PLAINROOT_UI_TREE_SOURCE_KEYBOARD);
      dispatch_events_internal(state);
      return true;
    case PLAINROOT_UI_KEY_LEFT: {
      auto* node = node_for_internal(state, state->focused_id);
      if (node == nullptr) return true;
      if (node->expanded)
        (void)tree_view_set_expanded_internal(
            tree, node->id, 0, PLAINROOT_UI_TREE_SOURCE_KEYBOARD);
      else if (node->parent_id != 0)
        set_focused_node_internal(state, node->parent_id,
                         PLAINROOT_UI_TREE_SOURCE_KEYBOARD);
      dispatch_events_internal(state);
      return true;
    }
    case PLAINROOT_UI_KEY_RIGHT: {
      auto* node = node_for_internal(state, state->focused_id);
      if (node == nullptr || !node->can_have_children) return true;
      if (!node->expanded)
        (void)tree_view_set_expanded_internal(
            tree, node->id, 1, PLAINROOT_UI_TREE_SOURCE_KEYBOARD);
      else if (!node->children.empty())
        set_focused_node_internal(state, node->children.front(),
                         PLAINROOT_UI_TREE_SOURCE_KEYBOARD);
      dispatch_events_internal(state);
      return true;
    }
    case PLAINROOT_UI_KEY_SPACE: {
      if (state->activation_key_down == PLAINROOT_UI_KEY_SPACE) return true;
      state->activation_key_down = PLAINROOT_UI_KEY_SPACE;
      auto* node = node_for_internal(state, state->focused_id);
      if (node != nullptr && node->selectable)
        set_selected_node_internal(state, node->id,
                          PLAINROOT_UI_TREE_SOURCE_KEYBOARD);
      dispatch_events_internal(state);
      return true;
    }
    case PLAINROOT_UI_KEY_ENTER: {
      if (state->activation_key_down == PLAINROOT_UI_KEY_ENTER) return true;
      state->activation_key_down = PLAINROOT_UI_KEY_ENTER;
      auto* node = node_for_internal(state, state->focused_id);
      if (node != nullptr && node->enabled) {
        if (node->children_state == PLAINROOT_UI_TREE_CHILDREN_ERROR)
          start_child_request_internal(state, node, PLAINROOT_UI_TREE_SOURCE_KEYBOARD);
        else {
          queue_event_internal(state, PLAINROOT_UI_TREE_EVENT_NODE_ACTIVATED,
                      PLAINROOT_UI_TREE_SOURCE_KEYBOARD, node->id);
          dispatch_events_internal(state);
        }
      }
      dispatch_events_internal(state);
      return true;
    }
    case PLAINROOT_UI_KEY_ESCAPE:
      state->typeahead.clear();
      return true;
    default:
      return false;
  }
}

bool tree_view_handle_pointer_internal(plainroot_ui_context* context,
                                       const plainroot_ui_event_v1* event,
                                       bool* handled) {
  if (handled != nullptr) *handled = false;
  if (context == nullptr || event == nullptr || handled == nullptr ||
      (event->type != PLAINROOT_UI_EVENT_POINTER_DOWN &&
       event->type != PLAINROOT_UI_EVENT_POINTER_UP &&
       event->type != PLAINROOT_UI_EVENT_POINTER_MOVE))
    return false;
  plainroot_ui_widget* tree = nullptr;
  plainroot_ui_tree_state* state = nullptr;
  uint64_t hovered_id = 0;
  const auto* active_root = context->modal_root != nullptr
      ? context->modal_root : context->root;
  for (const auto& owned : context->widgets) {
    if (owned->role != PLAINROOT_UI_WIDGET_TREE ||
        owned->tree_state == nullptr || owned->pending_destroy)
      continue;
    auto* candidate = owned.get();
    bool in_active_scope = false;
    for (auto* parent = candidate; parent != nullptr; parent = parent->parent) {
      if (parent == active_root) {
        in_active_scope = true;
        break;
      }
    }
    if (!in_active_scope) continue;
    auto* candidate_state = state_for_internal(candidate);
    if (candidate_state == nullptr) continue;
    for (const auto& [id, node] : candidate_state->nodes) {
      if (node.row_widget != nullptr && visible_node_internal(candidate_state, id) &&
          event->x >= node.row_widget->bounds.x &&
          event->x < node.row_widget->bounds.x + node.row_widget->bounds.width &&
          event->y >= node.row_widget->bounds.y &&
          event->y < node.row_widget->bounds.y + node.row_widget->bounds.height) {
        tree = candidate;
        state = candidate_state;
        hovered_id = id;
        break;
      }
    }
    if (tree != nullptr) break;
  }
  for (const auto& owned : context->widgets) {
    if (owned->role != PLAINROOT_UI_WIDGET_TREE || owned->tree_state == nullptr)
      continue;
    auto* candidate_state = state_for_internal(owned.get());
    if (candidate_state == nullptr || candidate_state == state) continue;
    if (candidate_state->hovered_id != 0) {
      queue_event_internal(candidate_state, PLAINROOT_UI_TREE_EVENT_ROW_LEFT,
                  PLAINROOT_UI_TREE_SOURCE_POINTER,
                  candidate_state->hovered_id);
      candidate_state->hovered_id = 0;
      dispatch_events_internal(candidate_state);
    }
  }
  if (state == nullptr) {
    if (event->type == PLAINROOT_UI_EVENT_POINTER_UP) {
      for (const auto& owned : context->widgets) {
        if (owned->role == PLAINROOT_UI_WIDGET_TREE &&
            owned->tree_state != nullptr) {
          owned->tree_state->pointer_press_id = 0;
          owned->tree_state->pointer_press_kind = 0;
        }
      }
    }
    return false;
  }
  if (state->hovered_id != hovered_id) {
    if (state->hovered_id != 0)
      queue_event_internal(state, PLAINROOT_UI_TREE_EVENT_ROW_LEFT,
                  PLAINROOT_UI_TREE_SOURCE_POINTER, state->hovered_id);
    state->hovered_id = hovered_id;
    if (hovered_id != 0)
      queue_event_internal(state, PLAINROOT_UI_TREE_EVENT_ROW_ENTERED,
                  PLAINROOT_UI_TREE_SOURCE_POINTER, hovered_id);
    mark_tree_dirty_internal(state);
    dispatch_events_internal(state);
  }
  auto* node = node_for_internal(state, hovered_id);
  if (node == nullptr) return false;
  if (event->type == PLAINROOT_UI_EVENT_POINTER_MOVE) {
    context->hovered = node->row_widget;
    return false;
  }
  if (event->type == PLAINROOT_UI_EVENT_POINTER_DOWN) {
    for (const auto& action : node->actions) {
      if (action.widget != nullptr && action.visible && action.enabled &&
          event->x >= action.widget->bounds.x &&
          event->x < action.widget->bounds.x + action.widget->bounds.width &&
          event->y >= action.widget->bounds.y &&
          event->y < action.widget->bounds.y + action.widget->bounds.height) {
        context->pointer_modality = true;
        set_focused_node_internal(state, node->id,
                         PLAINROOT_UI_TREE_SOURCE_POINTER);
        state->focused_action_id = action.id;
        context->focused = action.widget;
        context->pressed = action.widget;
        dispatch_events_internal(state);
        return false;
      }
    }
    state->pointer_press_id = node->id;
    state->pointer_press_kind = node->enabled && node->can_have_children &&
        node->expander_widget != nullptr &&
        event->x >= node->expander_widget->bounds.x &&
        event->x < node->expander_widget->bounds.x +
                       node->expander_widget->bounds.width
            ? 1U : 2U;
    context->pointer_modality = true;
    set_focused_node_internal(state, node->id, PLAINROOT_UI_TREE_SOURCE_POINTER);
    context->pressed = nullptr;
    mark_tree_dirty_internal(state);
    dispatch_events_internal(state);
    *handled = true;
    return true;
  }
  if (event->type == PLAINROOT_UI_EVENT_POINTER_UP) {
    for (const auto& owned : context->widgets) {
      if (owned->role != PLAINROOT_UI_WIDGET_TREE ||
          owned->tree_state == nullptr)
        continue;
      auto* pressed_state = owned->tree_state.get();
      if (pressed_state != state ||
          pressed_state->pointer_press_id != hovered_id) {
        pressed_state->pointer_press_id = 0;
        pressed_state->pointer_press_kind = 0;
      }
    }
  }
  if (state->pointer_press_id == node->id) {
    const uint32_t kind = state->pointer_press_kind;
    state->pointer_press_id = 0;
    state->pointer_press_kind = 0;
    set_focused_node_internal(state, node->id, PLAINROOT_UI_TREE_SOURCE_POINTER);
    if (kind == 1U) {
      (void)tree_view_set_expanded_internal(
          tree, node->id, node->expanded ? 0U : 1U,
          PLAINROOT_UI_TREE_SOURCE_POINTER);
    } else {
      if (!node->enabled) {
        *handled = true;
        return true;
      }
      if (node->selectable)
        set_selected_node_internal(state, node->id, PLAINROOT_UI_TREE_SOURCE_POINTER);
      queue_event_internal(state, PLAINROOT_UI_TREE_EVENT_NODE_ACTIVATED,
                  PLAINROOT_UI_TREE_SOURCE_POINTER, node->id);
      dispatch_events_internal(state);
    }
    *handled = true;
    return true;
  }
  return false;
}


plainroot_ui_result_v1 tree_view_accessibility_action_internal(
    plainroot_ui_widget* widget, uint32_t action) {
  auto* tree = tree_view_root_for_widget_internal(widget);
  auto* state = state_for_internal(tree);
  if (state == nullptr || widget == nullptr ||
      (widget->role != PLAINROOT_UI_WIDGET_TREE &&
       widget->role != PLAINROOT_UI_WIDGET_TREE_ITEM))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const uint64_t node_id = widget->role == PLAINROOT_UI_WIDGET_TREE_ITEM
      ? widget->tree_node_id : 0;
  auto* node = node_for_internal(state, node_id);
  const uint32_t source = PLAINROOT_UI_TREE_SOURCE_ACCESSIBILITY;
  switch (action) {
    case PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS:
      if (node_id != 0) set_focused_node_internal(state, node_id, source);
      else {
        tree->owner->focused = tree;
        tree_view_focus_initial_internal(
            tree, PLAINROOT_UI_TREE_SOURCE_ACCESSIBILITY);
      }
      dispatch_events_internal(state);
      return PLAINROOT_UI_RESULT_OK;
    case PLAINROOT_UI_ACCESSIBILITY_ACTION_DEFAULT:
      if (node == nullptr || !node->enabled)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      if (node->children_state == PLAINROOT_UI_TREE_CHILDREN_ERROR)
        start_child_request_internal(state, node, source);
      else
        queue_event_internal(state, PLAINROOT_UI_TREE_EVENT_NODE_ACTIVATED, source,
                    node_id);
      dispatch_events_internal(state);
      return PLAINROOT_UI_RESULT_OK;
    case PLAINROOT_UI_ACCESSIBILITY_ACTION_EXPAND:
      if (node == nullptr || !node->enabled || !node->can_have_children)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      return tree_view_set_expanded_internal(tree, node_id, 1, source);
    case PLAINROOT_UI_ACCESSIBILITY_ACTION_COLLAPSE:
      if (node == nullptr || !node->enabled || !node->can_have_children)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      return tree_view_set_expanded_internal(tree, node_id, 0, source);
    case PLAINROOT_UI_ACCESSIBILITY_ACTION_SELECT:
      if (node == nullptr || !node->enabled || !node->selectable)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      set_selected_node_internal(state, node_id, source);
      dispatch_events_internal(state);
      return PLAINROOT_UI_RESULT_OK;
    default:
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }
}

}  // namespace plainroot::ui::widgets
