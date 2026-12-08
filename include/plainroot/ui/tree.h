/**
 * @file
 * @brief Tree widget nodes, selection, actions, and deferred child loading.
 *
 * Tree callbacks report node events using stable IDs. A host can request
 * deferred children and reconcile the supplied results against its own model.
 */

#ifndef PLAINROOT_UI_TREE_H
#define PLAINROOT_UI_TREE_H

#include <plainroot/ui/widgets.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum plainroot_ui_tree_children_state_v1 {
  PLAINROOT_UI_TREE_CHILDREN_UNLOADED = 1,
  PLAINROOT_UI_TREE_CHILDREN_LOADING = 2,
  PLAINROOT_UI_TREE_CHILDREN_LOADED = 3,
  PLAINROOT_UI_TREE_CHILDREN_ERROR = 4,
} plainroot_ui_tree_children_state_v1;

typedef enum plainroot_ui_tree_event_kind_v1 {
  PLAINROOT_UI_TREE_EVENT_NODE_ACTIVATED = 1,
  PLAINROOT_UI_TREE_EVENT_ACTION_ACTIVATED = 2,
  PLAINROOT_UI_TREE_EVENT_EXPANSION_CHANGED = 3,
  PLAINROOT_UI_TREE_EVENT_SELECTION_CHANGED = 4,
  PLAINROOT_UI_TREE_EVENT_FOCUS_CHANGED = 5,
  PLAINROOT_UI_TREE_EVENT_ROW_ENTERED = 6,
  PLAINROOT_UI_TREE_EVENT_ROW_LEFT = 7,
  PLAINROOT_UI_TREE_EVENT_CHILDREN_REQUESTED = 8,
} plainroot_ui_tree_event_kind_v1;

typedef enum plainroot_ui_tree_event_source_v1 {
  PLAINROOT_UI_TREE_SOURCE_POINTER = 1,
  PLAINROOT_UI_TREE_SOURCE_KEYBOARD = 2,
  PLAINROOT_UI_TREE_SOURCE_PROGRAMMATIC = 3,
  PLAINROOT_UI_TREE_SOURCE_ACCESSIBILITY = 4,
} plainroot_ui_tree_event_source_v1;

typedef enum plainroot_ui_tree_action_flag_v1 {
  PLAINROOT_UI_TREE_ACTION_ENABLED = 1u << 0,
  PLAINROOT_UI_TREE_ACTION_VISIBLE = 1u << 1,
} plainroot_ui_tree_action_flag_v1;

typedef struct plainroot_ui_tree_action_v1 {
  uint32_t struct_size;
  uint64_t id; /**< Nonzero and unique within its node. */
  const char *label_utf8; /**< Visible text for text actions; copied. */
  uint32_t label_length;
  uint32_t icon; /**< Zero for text; otherwise icon-only action. */
  const char *accessible_name_utf8; /**< Required, copied. */
  uint32_t accessible_name_length;
  const char *description_utf8; /**< Optional, copied. */
  uint32_t description_length;
  uint32_t flags; /**< One or both plainroot_ui_tree_action_flag_v1 values. */
} plainroot_ui_tree_action_v1;

typedef struct plainroot_ui_tree_node_v1 {
  uint32_t struct_size;
  uint64_t id; /**< Nonzero and unique among live nodes. */
  uint64_t parent_id; /**< Zero means a root-level node. */
  uint64_t sibling_order; /**< Consumer-defined order within one parent. */
  const char *label_utf8; /**< Required and copied. */
  uint32_t label_length;
  const char *description_utf8; /**< Optional, copied for accessibility. */
  uint32_t description_length;
  uint32_t icon; /**< Zero or a plainroot_ui_icon_v1. */
  uint32_t enabled;
  uint32_t visible;
  uint32_t selectable;
  uint32_t can_have_children;
  uint32_t expanded;
  uint32_t children_state; /**< plainroot_ui_tree_children_state_v1. */
  const plainroot_ui_tree_action_v1 *actions; /**< Copied with the node. */
  size_t action_count;
} plainroot_ui_tree_node_v1;

typedef struct plainroot_ui_tree_event_v1 {
  uint32_t struct_size;
  uint32_t kind; /**< plainroot_ui_tree_event_kind_v1. */
  uint32_t source; /**< plainroot_ui_tree_event_source_v1. */
  uint32_t state; /**< New boolean state for expansion/selection; else zero. */
  uint64_t node_id;
  uint64_t action_id; /**< Zero unless an action is activated. */
  uint64_t request_token; /**< Nonzero for CHILDREN_REQUESTED. */
} plainroot_ui_tree_event_v1;

typedef struct plainroot_ui_tree_node_info_v1 {
  uint32_t struct_size;
  uint32_t level; /**< Root nodes are level 1. */
  uint64_t id;
  uint64_t parent_id;
  uint64_t sibling_index; /**< Zero-based among visible siblings. */
  uint64_t sibling_count;
  uint64_t child_count;
  uint32_t selected;
  uint32_t focused;
  uint32_t enabled;
  uint32_t visible;
  uint32_t selectable;
  uint32_t can_have_children;
  uint32_t expanded;
  uint32_t children_state;
  uint64_t request_token; /**< Zero when no child request is outstanding. */
  uint64_t action_count;
} plainroot_ui_tree_node_info_v1;

typedef void (*plainroot_ui_tree_event_fn)(
    void *user_data, plainroot_ui_widget *tree,
    const plainroot_ui_tree_event_v1 *event);

/** Creates a backend-neutral single-select tree. The tree owns its node and
 * action widget subtrees; applications change them through this API. All
 * functions operate on the owning UI context thread, so asynchronous child
 * loading must marshal completion back to that thread. Callback data is
 * borrowed until the tree is destroyed. Mutations requested from a callback
 * commit synchronously, while their notifications are delivered after the
 * current callback returns. Destroying the UI context from a tree callback is
 * unsupported. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_tree_create_v1(
    plainroot_ui_context *context, const char *accessible_name_utf8,
    uint32_t accessible_name_length, float flex_weight,
    plainroot_ui_tree_event_fn callback, void *user_data);

/** Upserts a batch of nodes atomically. Parent IDs may refer to existing nodes
 * or another descriptor in this batch. Omitted nodes are retained. Descriptors
 * and actions are copied. Node IDs are stable while live; a removed ID may be
 * reused, but outstanding requests remain distinguished by request tokens. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_tree_apply_nodes_v1(
    plainroot_ui_widget *tree, const plainroot_ui_tree_node_v1 *nodes,
    size_t node_count);

/** Removes each identified node and its descendants atomically. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_tree_remove_nodes_v1(
    plainroot_ui_widget *tree, const uint64_t *node_ids, size_t node_count);

/** Request or refresh one node's children. A new UI-owned token is emitted in
 * CHILDREN_REQUESTED. Existing children remain available during refresh. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_tree_request_children_v1(plainroot_ui_widget *tree,
                                      uint64_t node_id,
                                      uint64_t *request_token);

/** Completes the current request if its token still matches. A stale token or
 * removed node is ignored and sets accepted to zero. On success, the supplied
 * direct children replace that parent's previous children atomically. A
 * refresh error keeps the last successful children and sets ERROR state. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_tree_complete_children_v1(
    plainroot_ui_widget *tree, uint64_t parent_id, uint64_t request_token,
    const plainroot_ui_tree_node_v1 *children, size_t child_count,
    uint32_t final_state, const char *error_utf8, uint32_t error_length,
    uint8_t *accepted);

/** Invalidates a pending request and restores the last successful child state:
 * LOADED when a snapshot exists, otherwise UNLOADED. Existing children remain. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_tree_cancel_children_v1(plainroot_ui_widget *tree,
                                     uint64_t node_id,
                                     uint64_t request_token);

PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_tree_set_expanded_v1(
    plainroot_ui_widget *tree, uint64_t node_id, uint32_t expanded);
/** A node ID of zero clears the current selection. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_tree_set_selected_v1(
    plainroot_ui_widget *tree, uint64_t node_id);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_tree_get_selected_v1(
    const plainroot_ui_widget *tree, uint64_t *node_id);
/** A node ID of zero focuses the tree container without choosing a row. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_tree_focus_node_v1(
    plainroot_ui_widget *tree, uint64_t node_id);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_tree_get_node_info_v1(
    const plainroot_ui_widget *tree, uint64_t node_id,
    plainroot_ui_tree_node_info_v1 *information);
/** Returns the borrowed item for a live node, or NULL. The item's visual
 * bounds describe its row. A custom input handler installed on the item
 * owns pointer gestures on the row body. The expander and named actions
 * keep their native behavior. The Tree owns the item and its children. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_tree_get_item_v1(
    plainroot_ui_widget *tree, uint64_t node_id);

#ifdef __cplusplus
}
#endif

#endif
