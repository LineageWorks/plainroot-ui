/**
 * @file
 * @brief Rich text, content views, and disclosure widgets.
 */

#ifndef PLAINROOT_UI_CONTENT_H
#define PLAINROOT_UI_CONTENT_H

#include <plainroot/ui/widgets.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*plainroot_ui_link_activated_fn)(
    void *user_data, const char *uri_utf8, uint32_t uri_length);

typedef enum plainroot_ui_rich_text_decoration_v1 {
  PLAINROOT_UI_RICH_TEXT_UNDERLINE = 1u << 0,
  PLAINROOT_UI_RICH_TEXT_STRIKETHROUGH = 1u << 1,
  PLAINROOT_UI_RICH_TEXT_CODE = 1u << 2,
  PLAINROOT_UI_RICH_TEXT_BOLD = 1u << 3,
  PLAINROOT_UI_RICH_TEXT_ITALIC = 1u << 4,
  PLAINROOT_UI_RICH_TEXT_LINK_CUSTOM_COLOR = 1u << 5,
} plainroot_ui_rich_text_decoration_v1;

typedef struct plainroot_ui_rich_text_span_v1 {
  uint32_t struct_size;
  const char *utf8;
  uint32_t utf8_length;
  uint32_t color_role;
  uint32_t decorations;
  const char *link_uri_utf8;
  uint32_t link_uri_length;
  plainroot_ui_link_activated_fn activated;
  void *user_data;
} plainroot_ui_rich_text_span_v1;

/** Two positive image dimensions reserve an inline image box. The base text
 * is its alternative text for selection, and the image ID is borrowed.
 * A zero ID reserves space without drawing.
 * Adjacent spans in the same batch with the same nonzero link_group and
 * link destination form one keyboard stop. */
typedef struct plainroot_ui_rich_text_span_v2 {
  uint32_t struct_size;
  plainroot_ui_rich_text_span_v1 base;
  plainroot_render_image_id image_id;
  float image_width;
  float image_height;
  uint32_t link_group;
} plainroot_ui_rich_text_span_v2;

/** Supply an ordered font set for bold, italic, or their combination. A
 * previously unset style can be initialized after creating widgets. Existing
 * spans using it are reshaped at the next layout. Replacing a configured
 * style requires an empty context. The context copies the face data and uses
 * the regular font set with the requested weight when no styled set exists. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_set_rich_text_faces_v1(
    plainroot_ui_context *context, uint32_t style,
    const plainroot_ui_font_face_v1 *faces, size_t face_count);

/** Rich text is a wrapped sequence of styleable UTF-8 spans. A positive
 * preferred width is used by horizontal layouts; zero lets the parent choose
 * the width. Appending copies all text and URI bytes. Links are activated only
 * through the supplied callback; the UI library does not open destinations. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_rich_text_create_v1(
    plainroot_ui_context *context, float preferred_width, float flex_weight);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_rich_text_append_v1(
    plainroot_ui_widget *rich_text, const char *utf8, uint32_t utf8_length,
    uint32_t color_role, uint32_t decorations, const char *link_uri_utf8,
    uint32_t link_uri_length, plainroot_ui_link_activated_fn activated,
    void *user_data);
/** Appends the spans atomically and lays them out together. Strings and URIs
 * are copied and link user_data remains borrowed. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_rich_text_append_spans_v1(
    plainroot_ui_widget *rich_text, const plainroot_ui_rich_text_span_v1 *spans,
    size_t count);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_rich_text_append_spans_v2(
    plainroot_ui_widget *rich_text, const plainroot_ui_rich_text_span_v2 *spans,
    size_t count);
/** Atomically replace the contents with a single, undecorated text run. A
 * successful update clears selection and keeps the widget's wrapping and
 * direction. A failed update preserves the previous contents. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_rich_text_set_plain_text_v1(
    plainroot_ui_widget *rich_text, const char *utf8, uint32_t utf8_length);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_rich_text_clear_v1(
    plainroot_ui_widget *rich_text);
/** Selection is returned as UTF-8 bytes without a trailing NUL. Set output to
 * NULL and capacity to zero to query the required length. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_rich_text_get_selection_v1(
    const plainroot_ui_widget *rich_text, char *output, size_t capacity,
    size_t *required_length);

/** Standalone link for short inline actions outside a rich text paragraph. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_link_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, const char *uri_utf8, uint32_t uri_length,
    float flex_weight, plainroot_ui_link_activated_fn activated,
    void *user_data);

/** Callout is a themed container with a colored leading edge. Add its content
 * as children using plainroot_ui_widget_add_child_v1. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_callout_create_v1(
    plainroot_ui_context *context, uint32_t accent_color_role,
    float flex_weight);

/** Divider occupies one logical unit on its cross axis. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_divider_create_v1(
    plainroot_ui_context *context, uint32_t axis, uint32_t color_role,
    float flex_weight);

/** Disclosure is a focusable titled container. Children form its collapsible
 * body. A header action is an owned child rendered at the trailing end of the
 * header and remains available while the body is collapsed. It may be
 * unattached or an existing direct child. Replacing or setting it to NULL
 * detaches the previous action without destroying it. Expanded state changes
 * synchronously and calls changed when toggled. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_disclosure_create_v1(
    plainroot_ui_context *context, const char *title_utf8,
    uint32_t title_length, uint32_t expanded, float flex_weight,
    plainroot_ui_value_changed_fn changed, void *user_data);
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_disclosure_set_header_action_v1(
    plainroot_ui_widget *disclosure, plainroot_ui_widget *action);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_disclosure_get_expanded_v1(
    const plainroot_ui_widget *disclosure, uint32_t *expanded);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_disclosure_set_expanded_v1(
    plainroot_ui_widget *disclosure, uint32_t expanded);

/** Code block is read-only and selectable. Unwrapped source uses a left-to-right
 * base direction and a keyboard-scrollable viewport. The rich text child is
 * borrowed and remains available after changing the accessible name. */
PLAINROOT_UI_API plainroot_ui_widget *plainroot_ui_code_block_create_v1(
    plainroot_ui_context *context, const char *utf8, uint32_t utf8_length,
    float viewport_width, uint32_t visible_lines, float flex_weight);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_code_block_get_text_widget_v1(
    const plainroot_ui_widget *code_block, plainroot_ui_widget **text_widget);
/** Read or set the selection using UTF-8 byte offsets. Setting the selection
 * scrolls to its start on the next layout, including for a collapsed range.
 * Both offsets must be at code point boundaries. Focus stays with its owner. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_code_block_get_selection_v1(
    const plainroot_ui_widget *code_block, size_t *anchor, size_t *cursor);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_code_block_select_range_v1(
    plainroot_ui_widget *code_block, size_t anchor, size_t cursor);

#ifdef __cplusplus
}
#endif

#endif
