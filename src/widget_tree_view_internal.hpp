#pragma once

#include "widgets_internal.hpp"

#include <chrono>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

struct plainroot_ui_tree_action_data {
  uint64_t id = 0;
  std::string label;
  std::string accessible_name;
  std::string description;
  uint32_t icon = 0;
  bool enabled = false;
  bool visible = false;
  plainroot_ui_widget* widget = nullptr;
};

struct plainroot_ui_tree_node_data {
  uint64_t id = 0;
  uint64_t parent_id = 0;
  uint64_t sibling_order = 0;
  std::string label;
  std::string description;
  std::string error_message;
  uint32_t icon = 0;
  bool enabled = true;
  bool visible = true;
  bool selectable = true;
  bool can_have_children = false;
  bool expanded = false;
  uint32_t children_state = PLAINROOT_UI_TREE_CHILDREN_UNLOADED;
  bool has_loaded_children_snapshot = false;
  uint64_t request_token = 0;
  std::vector<uint64_t> children;
  std::vector<plainroot_ui_tree_action_data> actions;
  plainroot_ui_widget* item_widget = nullptr;
  plainroot_ui_widget* row_widget = nullptr;
  plainroot_ui_widget* expander_widget = nullptr;
  plainroot_ui_widget* indent_widget = nullptr;
  plainroot_ui_widget* icon_widget = nullptr;
  plainroot_ui_widget* label_widget = nullptr;
  plainroot_ui_widget* action_group_widget = nullptr;
  plainroot_ui_widget* children_group_widget = nullptr;
  plainroot_ui_widget* progress_widget = nullptr;
  plainroot_ui_widget* error_widget = nullptr;
  plainroot_ui_widget* status_widget = nullptr;
};

struct plainroot_ui_tree_state {
  plainroot_ui_widget* owner = nullptr;
  plainroot_ui_tree_event_fn callback = nullptr;
  void* user_data = nullptr;
  std::unordered_map<uint64_t, plainroot_ui_tree_node_data> nodes;
  std::vector<uint64_t> roots;
  uint64_t selected_id = 0;
  uint64_t focused_id = 0;
  uint64_t focused_action_id = 0;
  uint64_t next_request_token = 1;
  uint64_t hovered_id = 0;
  uint64_t pointer_press_id = 0;
  uint32_t pointer_press_kind = 0;
  bool f2_down = false;
  uint32_t activation_key_down = 0;
  bool dispatching = false;
  std::deque<plainroot_ui_tree_event_v1> pending_events;
  std::string typeahead;
  std::chrono::steady_clock::time_point typeahead_deadline{};
};

namespace plainroot::ui::widgets {

namespace tree_view_detail {

using tree_nodes = std::unordered_map<uint64_t, plainroot_ui_tree_node_data>;

plainroot_ui_tree_state* state_for_internal(plainroot_ui_widget* tree);
const plainroot_ui_tree_state* state_for_internal(
    const plainroot_ui_widget* tree);
bool owns_tree_internal(const plainroot_ui_tree_state* state);
bool valid_bool_internal(uint32_t value);
bool valid_text_internal(const char* text, uint32_t length, bool required);
plainroot_ui_widget* create_tree_container_internal(
    plainroot_ui_context* context, uint32_t role, uint32_t axis);
plainroot_ui_tree_node_data* node_for_internal(
    plainroot_ui_tree_state* state, uint64_t node_id);
const plainroot_ui_tree_node_data* node_for_internal(
    const plainroot_ui_tree_state* state, uint64_t node_id);
bool visible_node_internal(const plainroot_ui_tree_state* state,
                           uint64_t node_id);
uint32_t node_level_internal(const tree_nodes& nodes, uint64_t node_id);
std::vector<uint64_t> visible_order_internal(
    const plainroot_ui_tree_state* state);
void queue_event_internal(plainroot_ui_tree_state* state, uint32_t kind,
                          uint32_t source, uint64_t node_id,
                          uint32_t value = 0, uint64_t action_id = 0,
                          uint64_t request_token = 0);
void dispatch_events_internal(plainroot_ui_tree_state* state);
void notify_node_internal(plainroot_ui_tree_state* state, uint64_t node_id,
                          uint32_t changes);
void mark_tree_dirty_internal(plainroot_ui_tree_state* state);
void set_focused_node_internal(plainroot_ui_tree_state* state,
                               uint64_t node_id, uint32_t source);
void set_selected_node_internal(plainroot_ui_tree_state* state,
                                uint64_t node_id, uint32_t source);
uint64_t first_action_internal(const plainroot_ui_tree_node_data* node);
plainroot_ui_widget* action_widget_for_internal(
    plainroot_ui_tree_state* state, uint64_t node_id, uint64_t action_id);
void start_child_request_internal(plainroot_ui_tree_state* state,
                                  plainroot_ui_tree_node_data* node,
                                  uint32_t source);
plainroot_ui_result_v1 commit_model_internal(
    plainroot_ui_tree_state* state, tree_nodes&& nodes);
plainroot_ui_result_v1 copy_descriptor_internal(
    const plainroot_ui_tree_node_v1& source,
    plainroot_ui_tree_node_data* destination);
uint64_t parent_of_internal(const tree_nodes& nodes, uint64_t node_id);
void erase_subtree_internal(tree_nodes* nodes, uint64_t root_id);
void update_status_widget_internal(plainroot_ui_tree_node_data* node);
plainroot_ui_widget* create_status_label_internal(
    plainroot_ui_context* context, const std::string& text, bool decorative);
bool rebuild_widget_hierarchy_internal(
    plainroot_ui_tree_state* state, tree_nodes* next_nodes,
    const std::vector<uint64_t>& next_roots,
    std::vector<plainroot_ui_widget*>* old_rows,
    std::vector<plainroot_ui_widget*>* removed_items);
bool build_row_internal(plainroot_ui_tree_state* state, uint64_t node_id,
                        plainroot_ui_tree_node_data* node, uint32_t level,
                        plainroot_ui_widget** result);
std::string fold_utf8_internal(const std::string& text);
bool utf8_prefix_internal(const std::string& value,
                          const std::string& prefix);

}  // namespace tree_view_detail

plainroot_ui_widget* tree_view_root_for_widget_internal(
    const plainroot_ui_widget* widget);
bool tree_view_handle_key_internal(plainroot_ui_context* context,
                                   const plainroot_ui_event_v1* event);
bool tree_view_handle_pointer_internal(plainroot_ui_context* context,
                                       const plainroot_ui_event_v1* event,
                                       plainroot_ui_widget* hit,
                                       plainroot_ui_widget** custom_target,
                                       bool* handled);
bool tree_view_handle_text_internal(plainroot_ui_context* context,
                                    const char* utf8, uint32_t length);
void tree_view_focus_initial_internal(
    plainroot_ui_widget* tree,
    uint32_t source = PLAINROOT_UI_TREE_SOURCE_KEYBOARD);
plainroot_ui_result_v1 tree_view_accessibility_action_internal(
    plainroot_ui_widget* widget, uint32_t action);
plainroot_ui_result_v1 tree_view_set_expanded_internal(
    plainroot_ui_widget* tree, uint64_t node_id, uint32_t expanded,
    uint32_t source);

}  // namespace plainroot::ui::widgets
