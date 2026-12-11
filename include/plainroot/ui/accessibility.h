/* SPDX-License-Identifier: LGPL-3.0-or-later */

/**
 * @file
 * @brief Accessible widget semantics, virtual parts, and accessible actions.
 *
 * Expose names, roles, states, and actions for widgets or virtual parts.
 * Toolkit consumes accessibility updates from the UI context after layout.
 */

#ifndef PLAINROOT_UI_ACCESSIBILITY_H
#define PLAINROOT_UI_ACCESSIBILITY_H
#include <plainroot/ui/widgets.h>
#ifdef __cplusplus
extern "C" {
#endif

/** The active surface is the modal subtree or ordinary window root, followed
 * by any separately hosted menus and snackbar. Borrowed on the UI thread.
 * Returns OK and NULL at the end. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_accessible_surface_v1(
    const plainroot_ui_context *context, size_t index, const plainroot_ui_widget **surface);

/** Increases when widget state, appearance or announcements can need a fresh
 * snapshot. A bridge must also refresh after a window resize or focus event. */
PLAINROOT_UI_API uint64_t plainroot_ui_context_accessibility_revision_v1(const plainroot_ui_context *context);

/** Resolve a stable context-local ID immediately before performing an action.
 * Returns NULL when the widget has been removed. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_context_accessible_widget_v1(
    plainroot_ui_context *context, uint64_t id);

typedef struct plainroot_ui_accessible_details_v1 {
  uint32_t struct_size;
  uint8_t has_text, protected_text, editable;
  const char *text_utf8; /**< Borrowed until content changes. Empty for passwords. */
  size_t text_length, anchor_byte, caret_byte;
  double minimum, maximum, increment;
  uint8_t checkable, expandable, focusable;
} plainroot_ui_accessible_details_v1;

PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_accessible_details_v1(
    const plainroot_ui_widget *widget, plainroot_ui_accessible_details_v1 *details);
/** Copy the read-only text and caret of a container with a render callback. The caret
 * is a UTF-8 byte boundary. An empty string exposes an empty text interface.
 * Pass NULL with zero length and caret to remove the text interface. This
 * changes the accessibility snapshot without requesting layout or repaint. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_accessible_text_v1(
    plainroot_ui_widget *widget, const char *text_utf8, uint32_t text_length,
    uint32_t caret_byte);
/**
 * @brief One shaped or caller-supplied span of visible accessible text.
 *
 * Byte ranges are half-open UTF-8 ranges. Several code points may share a
 * rectangle, for example a base character and its combining marks.
 */
typedef struct plainroot_ui_accessible_text_span_v1 {
  uint32_t start_byte; /**< Inclusive UTF-8 byte offset. */
  uint32_t end_byte; /**< Exclusive UTF-8 byte offset. */
  plainroot_ui_rect_v1 bounds; /**< Visible window-relative logical bounds. Initialize struct_size. */
} plainroot_ui_accessible_text_span_v1;

/**
 * @brief Publish read-only text, caret, and text bounds in one update.
 *
 * Use on a custom rendered container on its UI thread. The widget copies
 * both inputs. A null text pointer with zero text length, caret, and span
 * count clears the snapshot. An empty span list exposes text alone, as does
 * plainroot_ui_widget_set_accessible_text_v1().
 *
 * @param[in] widget Custom rendered container.
 * @param[in] text_utf8 UTF-8 text without embedded NUL bytes.
 * @param[in] text_length Length of the text in bytes.
 * @param[in] caret_byte Caret position at a UTF-8 byte boundary.
 * @param[in] spans Ordered, nonoverlapping, nonempty spans. Gaps are allowed.
 *     Supply bounds already clipped to the visible text viewport.
 * @param[in] span_count Number of spans. Must be zero when spans is NULL.
 * @return A UI result. A failed call retains the previous snapshot.
 */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_accessible_text_geometry_v1(
    plainroot_ui_widget *widget, const char *text_utf8, uint32_t text_length,
    uint32_t caret_byte, const plainroot_ui_accessible_text_span_v1 *spans, size_t span_count);

/**
 * @brief Read visible text geometry in window coordinates.
 *
 * Call on the UI thread. Rich text, text fields and text areas use the latest
 * layout and clip spans to the visible viewport. Spans use UTF-8 offsets into
 * the accessible text. Masked password fields return empty geometry.
 * Custom renderers publish their own geometry with
 * plainroot_ui_widget_set_accessible_text_geometry_v1().
 * The returned storage is borrowed until the next geometry query on the
 * widget, snapshot change, or widget destruction. Empty geometry yields NULL
 * and zero. Failure leaves both outputs untouched.
 */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_accessible_text_geometry_v1(
    const plainroot_ui_widget *widget, const plainroot_ui_accessible_text_span_v1 **spans,
    size_t *span_count);

/** Window-relative, unclipped bounds for the semantic node. For example, a tab
 * exposes its tab header. SHOWING in its accessibility state additionally
 * accounts for the viewport and enclosing clips. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_accessible_bounds_v1(
    const plainroot_ui_widget *widget, plainroot_ui_rect_v1 *bounds);

/** Updates an enabled editable control in the active input surface. Offsets
 * are validated UTF-8 byte boundaries. Password contents stay private. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_accessible_select_text_v1(
    plainroot_ui_widget *widget, size_t anchor_byte, size_t caret_byte);
/** Report whether a live widget uses the built-in accessible text editing
 * contract. Passwords and widgets with their own text-input callback use
 * their existing input paths. The enabled state remains separate. */
PLAINROOT_UI_API uint32_t plainroot_ui_widget_supports_accessible_text_edit_v1(
    const plainroot_ui_widget *widget);

/**
 * @brief Replace a UTF-8 byte range in a built-in text field or area.
 *
 * Call on the owning UI thread after layout. The widget must be enabled and
 * in the active input surface. An active composition takes precedence.
 * The replacement can be NULL when its length is zero. Ranges are ordered,
 * half-open UTF-8 byte offsets. The usual byte limit applies.
 *
 * The widget copies the replacement. A change collapses selection to its end
 * and invokes the normal value callback on this thread. Focus stays in place.
 * Invalid input and unchanged text leave the widget and its selection intact.
 */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_accessible_replace_text_v1(
    plainroot_ui_widget *widget, size_t start, size_t end,
    const char *replacement_utf8, uint32_t replacement_length);

/** Some composites paint their own contents. Their semantic children have
 * keys scoped to the owning widget. Strings are borrowed during the visitor.
 * Row and column are zero-based data indices, with header cells preceding
 * the data. In a sortable table, the header with virtual keyboard focus
 * carries `PLAINROOT_UI_WIDGET_STATE_FOCUSED`. The table widget remains the
 * keyboard input target. */
typedef enum plainroot_ui_accessible_part_role_v1 {
  PLAINROOT_UI_ACCESSIBLE_TABLE_HEADER = 1,
  PLAINROOT_UI_ACCESSIBLE_TABLE_CELL = 2,
  PLAINROOT_UI_ACCESSIBLE_LINK = 3,
  PLAINROOT_UI_ACCESSIBLE_DATE = 4,
} plainroot_ui_accessible_part_role_v1;
typedef struct plainroot_ui_accessible_part_v1 {
  uint32_t struct_size, role, row, column, state;
  uint64_t key;
  const char *name_utf8;
  size_t name_length;
  plainroot_ui_rect_v1 bounds;
  uint8_t actionable;
} plainroot_ui_accessible_part_v1;
typedef void (*plainroot_ui_accessible_part_fn)(void *user_data,
    const plainroot_ui_accessible_part_v1 *part);
/** Visitor is read-only. Mutation is supported by the action call after
 * traversal. A removed part, hidden owner or disabled action is rejected. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_visit_accessible_parts_v1(
    const plainroot_ui_widget *widget, plainroot_ui_accessible_part_fn visit, void *user_data);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_activate_accessible_part_v1(
    plainroot_ui_widget *widget, uint64_t key);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_accessible_value_v1(
    plainroot_ui_widget *widget, double value);
#ifdef __cplusplus
}
#endif
#endif
