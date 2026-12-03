#include "widget_tree_view_internal.hpp"

#include <cmath>
#include <limits>
#include <memory>
#include <new>
#include <unordered_set>
#include <utility>

namespace tree_view_detail = plainroot::ui::widgets::tree_view_detail;
using tree_nodes = tree_view_detail::tree_nodes;

extern "C" {

plainroot_ui_widget *plainroot_ui_tree_create_v1(
    plainroot_ui_context *context, const char *accessible_name_utf8,
    uint32_t accessible_name_length, float flex_weight,
    plainroot_ui_tree_event_fn callback, void *user_data) {
  if (context == nullptr ||
      !tree_view_detail::valid_text_internal(accessible_name_utf8,
                                             accessible_name_length, true) ||
      !std::isfinite(flex_weight) || flex_weight < 0.0F)
    return nullptr;
  try {
    auto *tree = tree_view_detail::create_tree_container_internal(
        context, PLAINROOT_UI_WIDGET_TREE, PLAINROOT_UI_AXIS_VERTICAL);
    if (tree == nullptr)
      return nullptr;
    tree->flex_weight = flex_weight;
    tree->accessible_name.assign(accessible_name_utf8, accessible_name_length);
    tree->tree_state = std::make_shared<plainroot_ui_tree_state>();
    tree->tree_state->owner = tree;
    tree->tree_state->callback = callback;
    tree->tree_state->user_data = user_data;
    return tree;
  } catch (...) {
    return nullptr;
  }
}

plainroot_ui_result_v1
plainroot_ui_tree_apply_nodes_v1(plainroot_ui_widget *tree,
                                 const plainroot_ui_tree_node_v1 *nodes,
                                 size_t node_count) {
  auto *state = tree_view_detail::state_for_internal(tree);
  if (state == nullptr || (node_count != 0 && nodes == nullptr) ||
      node_count > 100000 || !tree_view_detail::owns_tree_internal(state))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot::ui::widgets::context_operation_scope operation(tree->owner);
  try {
    tree_nodes next = state->nodes;
    std::vector<uint64_t> expanded_unloaded;
    expanded_unloaded.reserve(node_count);
    std::unordered_set<uint64_t> batch_ids;
    batch_ids.reserve(node_count);
    for (size_t index = 0; index < node_count; ++index) {
      const auto &source = nodes[index];
      if (!batch_ids.insert(source.id).second)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      const auto found = next.find(source.id);
      if (found == next.end()) {
        plainroot_ui_tree_node_data blank;
        auto [inserted, ok] = next.emplace(source.id, std::move(blank));
        (void)ok;
        const auto result = tree_view_detail::copy_descriptor_internal(
            source, &inserted->second);
        if (result != PLAINROOT_UI_RESULT_OK)
          return result;
      } else {
        const auto result =
            tree_view_detail::copy_descriptor_internal(source, &found->second);
        if (result != PLAINROOT_UI_RESULT_OK)
          return result;
      }
    }
    for (auto &[id, node] : next) {
      const auto old = state->nodes.find(id);
      if (old != state->nodes.end() &&
          old->second.children_state == PLAINROOT_UI_TREE_CHILDREN_LOADING &&
          node.children_state == PLAINROOT_UI_TREE_CHILDREN_UNLOADED) {
        node.children_state = old->second.children_state;
        node.has_loaded_children_snapshot =
            old->second.has_loaded_children_snapshot;
        node.request_token = old->second.request_token;
      }
      if (node.expanded &&
          node.children_state == PLAINROOT_UI_TREE_CHILDREN_UNLOADED)
        expanded_unloaded.push_back(id);
    }
    const auto result =
        tree_view_detail::commit_model_internal(state, std::move(next));
    if (result != PLAINROOT_UI_RESULT_OK)
      return result;
    if (state->callback != nullptr) {
      for (uint64_t id : expanded_unloaded) {
        auto *node = tree_view_detail::node_for_internal(state, id);
        if (node != nullptr && node->expanded &&
            node->children_state == PLAINROOT_UI_TREE_CHILDREN_UNLOADED)
          tree_view_detail::start_child_request_internal(
              state, node, PLAINROOT_UI_TREE_SOURCE_PROGRAMMATIC);
      }
      tree_view_detail::dispatch_events_internal(state);
    }
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc &) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

plainroot_ui_result_v1
plainroot_ui_tree_remove_nodes_v1(plainroot_ui_widget *tree,
                                  const uint64_t *node_ids, size_t node_count) {
  auto *state = tree == nullptr ? nullptr : tree->tree_state.get();
  if (!tree_view_detail::owns_tree_internal(state) ||
      (node_count != 0 && node_ids == nullptr) || node_count > 100000)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot::ui::widgets::context_operation_scope operation(tree->owner);
  try {
    tree_nodes next = state->nodes;
    std::unordered_set<uint64_t> requested;
    requested.reserve(node_count);
    for (size_t index = 0; index < node_count; ++index) {
      if (node_ids[index] == 0 || !requested.insert(node_ids[index]).second ||
          next.find(node_ids[index]) == next.end())
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
    std::unordered_set<uint64_t> affected_parents;
    for (size_t index = 0; index < node_count; ++index) {
      const uint64_t id = node_ids[index];
      const uint64_t parent_id = tree_view_detail::parent_of_internal(next, id);
      if (parent_id != 0)
        affected_parents.insert(parent_id);
      tree_view_detail::erase_subtree_internal(&next, id);
    }
    for (uint64_t parent_id : affected_parents) {
      const auto parent = next.find(parent_id);
      if (parent != next.end() &&
          parent->second.children_state != PLAINROOT_UI_TREE_CHILDREN_LOADING) {
        parent->second.children_state = PLAINROOT_UI_TREE_CHILDREN_LOADED;
        parent->second.has_loaded_children_snapshot = true;
      }
    }
    return tree_view_detail::commit_model_internal(state, std::move(next));
  } catch (const std::bad_alloc &) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

plainroot_ui_result_v1 plainroot_ui_tree_request_children_v1(
    plainroot_ui_widget *tree, uint64_t node_id, uint64_t *request_token) {
  auto *state = tree == nullptr ? nullptr : tree->tree_state.get();
  auto *node = tree_view_detail::node_for_internal(state, node_id);
  if (!tree_view_detail::owns_tree_internal(state) || node == nullptr ||
      request_token == nullptr || !node->can_have_children ||
      state->next_request_token == 0 ||
      state->next_request_token == std::numeric_limits<uint64_t>::max())
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot::ui::widgets::context_operation_scope operation(tree->owner);
  tree_view_detail::start_child_request_internal(
      state, node, PLAINROOT_UI_TREE_SOURCE_PROGRAMMATIC);
  *request_token = node->request_token;
  tree_view_detail::dispatch_events_internal(state);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_tree_complete_children_v1(
    plainroot_ui_widget *tree, uint64_t parent_id, uint64_t request_token,
    const plainroot_ui_tree_node_v1 *children, size_t child_count,
    uint32_t final_state, const char *error_utf8, uint32_t error_length,
    uint8_t *accepted) {
  auto *state = tree == nullptr ? nullptr : tree->tree_state.get();
  auto *parent = tree_view_detail::node_for_internal(state, parent_id);
  if (!tree_view_detail::owns_tree_internal(state) || parent == nullptr ||
      request_token == 0 || accepted == nullptr || child_count > 100000 ||
      (child_count != 0 && children == nullptr) ||
      (final_state != PLAINROOT_UI_TREE_CHILDREN_LOADED &&
       final_state != PLAINROOT_UI_TREE_CHILDREN_ERROR) ||
      !tree_view_detail::valid_text_internal(
          error_utf8, error_length,
          final_state == PLAINROOT_UI_TREE_CHILDREN_ERROR) ||
      (final_state == PLAINROOT_UI_TREE_CHILDREN_LOADED && error_length != 0) ||
      (final_state == PLAINROOT_UI_TREE_CHILDREN_ERROR && child_count != 0))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *accepted = 0;
  if (parent->children_state != PLAINROOT_UI_TREE_CHILDREN_LOADING ||
      parent->request_token != request_token)
    return PLAINROOT_UI_RESULT_OK;
  plainroot::ui::widgets::context_operation_scope operation(tree->owner);
  try {
    tree_nodes next = state->nodes;
    auto &next_parent = next.at(parent_id);
    if (final_state == PLAINROOT_UI_TREE_CHILDREN_ERROR) {
      next_parent.children_state = PLAINROOT_UI_TREE_CHILDREN_ERROR;
      next_parent.request_token = 0;
      next_parent.error_message.assign(error_utf8, error_length);
    } else {
      std::vector<uint64_t> old_children = next_parent.children;
      for (uint64_t old_id : old_children)
        tree_view_detail::erase_subtree_internal(&next, old_id);
      auto &refreshed_parent = next.at(parent_id);
      refreshed_parent.children_state = PLAINROOT_UI_TREE_CHILDREN_LOADED;
      refreshed_parent.has_loaded_children_snapshot = true;
      refreshed_parent.request_token = 0;
      refreshed_parent.error_message.clear();
      std::unordered_set<uint64_t> seen;
      seen.reserve(child_count);
      for (size_t index = 0; index < child_count; ++index) {
        if (children[index].parent_id != parent_id ||
            !seen.insert(children[index].id).second)
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
        plainroot_ui_tree_node_data descriptor;
        const auto result = tree_view_detail::copy_descriptor_internal(
            children[index], &descriptor);
        if (result != PLAINROOT_UI_RESULT_OK)
          return result;
        descriptor.parent_id = parent_id;
        descriptor.children_state = children[index].children_state;
        if (!next.emplace(descriptor.id, std::move(descriptor)).second)
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      }
    }
    const auto result =
        tree_view_detail::commit_model_internal(state, std::move(next));
    if (result != PLAINROOT_UI_RESULT_OK)
      return result;
    *accepted = 1;
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc &) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

plainroot_ui_result_v1
plainroot_ui_tree_cancel_children_v1(plainroot_ui_widget *tree,
                                     uint64_t node_id, uint64_t request_token) {
  auto *state = tree == nullptr ? nullptr : tree->tree_state.get();
  auto *node = tree_view_detail::node_for_internal(state, node_id);
  if (!tree_view_detail::owns_tree_internal(state) || node == nullptr ||
      request_token == 0)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (node->children_state != PLAINROOT_UI_TREE_CHILDREN_LOADING ||
      node->request_token != request_token)
    return PLAINROOT_UI_RESULT_OK;
  plainroot::ui::widgets::context_operation_scope operation(tree->owner);
  node->children_state = node->has_loaded_children_snapshot
                             ? PLAINROOT_UI_TREE_CHILDREN_LOADED
                             : PLAINROOT_UI_TREE_CHILDREN_UNLOADED;
  node->request_token = 0;
  node->error_message.clear();
  tree_view_detail::update_status_widget_internal(node);
  tree_view_detail::notify_node_internal(
      state, node_id, PLAINROOT_UI_ACCESSIBILITY_CHANGE_STATE);
  tree_view_detail::mark_tree_dirty_internal(state);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1
plainroot_ui_tree_set_expanded_v1(plainroot_ui_widget *tree, uint64_t node_id,
                                  uint32_t expanded) {
  return plainroot::ui::widgets::tree_view_set_expanded_internal(
      tree, node_id, expanded, PLAINROOT_UI_TREE_SOURCE_PROGRAMMATIC);
}

plainroot_ui_result_v1
plainroot_ui_tree_set_selected_v1(plainroot_ui_widget *tree, uint64_t node_id) {
  auto *state = tree == nullptr ? nullptr : tree->tree_state.get();
  if (!tree_view_detail::owns_tree_internal(state) ||
      (node_id != 0 &&
       (tree_view_detail::node_for_internal(state, node_id) == nullptr ||
        !tree_view_detail::node_for_internal(state, node_id)->enabled ||
        !tree_view_detail::node_for_internal(state, node_id)->selectable ||
        !tree_view_detail::visible_node_internal(state, node_id))))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot::ui::widgets::context_operation_scope operation(tree->owner);
  tree_view_detail::set_selected_node_internal(
      state, node_id, PLAINROOT_UI_TREE_SOURCE_PROGRAMMATIC);
  tree_view_detail::dispatch_events_internal(state);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1
plainroot_ui_tree_get_selected_v1(const plainroot_ui_widget *tree,
                                  uint64_t *node_id) {
  const auto *state = tree_view_detail::state_for_internal(tree);
  if (state == nullptr || node_id == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *node_id = state->selected_id;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1
plainroot_ui_tree_focus_node_v1(plainroot_ui_widget *tree, uint64_t node_id) {
  auto *state = tree == nullptr ? nullptr : tree->tree_state.get();
  if (!tree_view_detail::owns_tree_internal(state) ||
      (node_id != 0 &&
       (tree_view_detail::node_for_internal(state, node_id) == nullptr ||
        !tree_view_detail::visible_node_internal(state, node_id))))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot::ui::widgets::context_operation_scope operation(tree->owner);
  tree_view_detail::set_focused_node_internal(
      state, node_id, PLAINROOT_UI_TREE_SOURCE_PROGRAMMATIC);
  plainroot::ui::widgets::mark_dirty(tree->owner);
  tree_view_detail::dispatch_events_internal(state);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_widget *plainroot_ui_tree_get_item_v1(
    plainroot_ui_widget *tree, uint64_t node_id) {
  auto *state = tree_view_detail::state_for_internal(tree);
  if (!tree_view_detail::owns_tree_internal(state)) return nullptr;
  const auto *node = tree_view_detail::node_for_internal(state, node_id);
  return node == nullptr ? nullptr : node->item_widget;
}

plainroot_ui_result_v1 plainroot_ui_tree_get_node_info_v1(
    const plainroot_ui_widget *tree, uint64_t node_id,
    plainroot_ui_tree_node_info_v1 *information) {
  const auto *state = tree_view_detail::state_for_internal(tree);
  const auto *node = tree_view_detail::node_for_internal(state, node_id);
  if (state == nullptr || node == nullptr || information == nullptr ||
      information->struct_size < sizeof(*information))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const uint32_t output_size = information->struct_size;
  plainroot_ui_tree_node_info_v1 result{};
  result.struct_size = output_size;
  result.level = tree_view_detail::node_level_internal(state->nodes, node_id);
  result.id = node->id;
  result.parent_id = node->parent_id;
  result.child_count = node->children.size();
  result.selected = state->selected_id == node_id ? 1U : 0U;
  result.focused = state->focused_id == node_id ? 1U : 0U;
  result.enabled = node->enabled ? 1U : 0U;
  result.visible =
      tree_view_detail::visible_node_internal(state, node_id) ? 1U : 0U;
  result.selectable = node->selectable ? 1U : 0U;
  result.can_have_children = node->can_have_children ? 1U : 0U;
  result.expanded = node->expanded ? 1U : 0U;
  result.children_state = node->children_state;
  result.request_token = node->request_token;
  result.action_count = node->actions.size();
  const auto siblings =
      node->parent_id == 0
          ? state->roots
          : tree_view_detail::node_for_internal(state, node->parent_id)
                ->children;
  uint64_t position = 0;
  uint64_t count = 0;
  for (uint64_t sibling : siblings) {
    if (!tree_view_detail::visible_node_internal(state, sibling))
      continue;
    if (sibling == node_id)
      position = count;
    ++count;
  }
  result.sibling_index = position;
  result.sibling_count = count;
  *information = result;
  return PLAINROOT_UI_RESULT_OK;
}

} // extern "C"
