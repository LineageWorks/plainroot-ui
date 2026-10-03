#ifndef LATTICE_UI_CONTENT_H
#define LATTICE_UI_CONTENT_H

#include <lattice/ui/widgets.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*lattice_ui_link_activated_fn)(
    void *user_data, const char *uri_utf8, uint32_t uri_length);

typedef enum lattice_ui_rich_text_decoration_v1 {
  LATTICE_UI_RICH_TEXT_UNDERLINE = 1u << 0,
  LATTICE_UI_RICH_TEXT_STRIKETHROUGH = 1u << 1,
  LATTICE_UI_RICH_TEXT_CODE = 1u << 2,
} lattice_ui_rich_text_decoration_v1;

/* Rich text is a wrapped sequence of styleable UTF-8 spans. A positive
 * preferred width is used by horizontal layouts; zero lets the parent choose
 * the width. Appending copies all text and URI bytes. Links are activated only
 * through the supplied callback; the UI library does not open destinations. */
LATTICE_UI_API lattice_ui_widget *lattice_ui_rich_text_create_v1(
    lattice_ui_context *context, float preferred_width, float flex_weight);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_rich_text_append_v1(
    lattice_ui_widget *rich_text, const char *utf8, uint32_t utf8_length,
    uint32_t color_role, uint32_t decorations, const char *link_uri_utf8,
    uint32_t link_uri_length, lattice_ui_link_activated_fn activated,
    void *user_data);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_rich_text_clear_v1(
    lattice_ui_widget *rich_text);
/* Selection is returned as UTF-8 bytes without a trailing NUL. Set output to
 * NULL and capacity to zero to query the required length. */
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_rich_text_get_selection_v1(
    const lattice_ui_widget *rich_text, char *output, size_t capacity,
    size_t *required_length);

#ifdef __cplusplus
}
#endif

#endif
