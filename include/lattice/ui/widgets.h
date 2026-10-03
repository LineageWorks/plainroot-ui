#ifndef LATTICE_UI_WIDGETS_H
#define LATTICE_UI_WIDGETS_H

#include <lattice/ui/ui.h>
#include <lattice/render/text.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct lattice_ui_context lattice_ui_context;
typedef struct lattice_ui_widget lattice_ui_widget;

typedef enum lattice_ui_text_direction_v1 {
  LATTICE_UI_TEXT_LTR = 1,
  LATTICE_UI_TEXT_RTL = 2,
} lattice_ui_text_direction_v1;

typedef enum lattice_ui_widget_role_v1 {
  LATTICE_UI_WIDGET_CONTAINER = 1,
  LATTICE_UI_WIDGET_LABEL = 2,
  LATTICE_UI_WIDGET_BUTTON = 3,
} lattice_ui_widget_role_v1;

typedef enum lattice_ui_widget_state_v1 {
  LATTICE_UI_WIDGET_STATE_FOCUSED = 1u << 0,
  LATTICE_UI_WIDGET_STATE_PRESSED = 1u << 1,
  LATTICE_UI_WIDGET_STATE_ENABLED = 1u << 2,
} lattice_ui_widget_state_v1;

typedef enum lattice_ui_event_type_v1 {
  LATTICE_UI_EVENT_POINTER_DOWN = 1,
  LATTICE_UI_EVENT_POINTER_UP = 2,
  LATTICE_UI_EVENT_KEY_DOWN = 3,
  LATTICE_UI_EVENT_FOCUS_LOST = 4,
} lattice_ui_event_type_v1;

typedef enum lattice_ui_key_v1 {
  LATTICE_UI_KEY_TAB = 1,
  LATTICE_UI_KEY_ENTER = 2,
  LATTICE_UI_KEY_SPACE = 3,
  LATTICE_UI_KEY_ESCAPE = 4,
} lattice_ui_key_v1;

enum { LATTICE_UI_MODIFIER_SHIFT = 1u << 0 };

typedef struct lattice_ui_context_options_v1 {
  uint32_t struct_size;
  const lattice_ui_theme_v1 *theme; /* NULL selects the built-in dark theme. */
  const void *font_data;
  size_t font_data_size;
  uint32_t font_face_index;
  uint32_t text_direction;
  const char *language; /* BCP 47 tag, copied by context creation. */
} lattice_ui_context_options_v1;

/* V2 carries the same UI settings as v1 and adds OpenType variable-font axis
 * coordinates. The variation values and axis tags follow lattice-render's
 * `lattice_render_text_variation_v1` contract. */
typedef struct lattice_ui_context_options_v2 {
  uint32_t struct_size;
  lattice_ui_context_options_v1 base;
  const lattice_render_text_variation_v1 *font_variations;
  size_t font_variation_count;
} lattice_ui_context_options_v2;

typedef struct lattice_ui_event_v1 {
  uint32_t struct_size;
  uint32_t type;
  uint32_t key;
  uint32_t modifiers;
  /* Pointer positions use logical UI units, top-left origin, +Y downward. */
  float x;
  float y;
} lattice_ui_event_v1;

typedef struct lattice_ui_accessibility_info_v1 {
  uint32_t struct_size;
  uint32_t role;
  uint32_t state;
  const char *name_utf8; /* Borrowed until the widget text changes. */
  uint32_t name_length;
} lattice_ui_accessibility_info_v1;

typedef void (*lattice_ui_button_activated_fn)(void *user_data,
                                               lattice_ui_widget *button);

typedef enum lattice_ui_modal_dismiss_reason_v1 {
  LATTICE_UI_MODAL_DISMISS_PROGRAMMATIC = 1,
  LATTICE_UI_MODAL_DISMISS_ESCAPE = 2,
  LATTICE_UI_MODAL_DISMISS_BACKDROP = 3,
} lattice_ui_modal_dismiss_reason_v1;

typedef struct lattice_ui_modal_options_v1 {
  uint32_t struct_size;
  uint32_t dismiss_on_escape;
  uint32_t dismiss_on_backdrop;
  /* Zero sizes use the content's preferred size. Otherwise these are desired
   * panel sizes in logical units; the panel is constrained to the window. */
  float width;
  float height;
} lattice_ui_modal_options_v1;

typedef void (*lattice_ui_modal_dismissed_fn)(
    void *user_data, uint32_t reason);

/* Text uses lattice-render's single-font, single-script horizontal run
 * contract. Paragraph bidi, font fallback, wrapping, and shaping across
 * multiple runs remain the application's responsibility. The context copies
 * theme/font inputs and owns all widget handles it creates. Context mutation
 * and widget access require external synchronization. Activation callbacks
 * run synchronously inside handle_event and user_data remains caller-owned.
 * Widget handles are borrowed and become invalid when context_clear/destroy is
 * called. Children may only be attached once and must share a context. */
LATTICE_UI_API lattice_ui_context *lattice_ui_context_create_v1(
    const lattice_ui_context_options_v1 *options);
LATTICE_UI_API lattice_ui_context *lattice_ui_context_create_v2(
    const lattice_ui_context_options_v2 *options);
LATTICE_UI_API void lattice_ui_context_destroy(lattice_ui_context *context);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_context_clear(
    lattice_ui_context *context);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_context_set_theme_v1(
    lattice_ui_context *context, const lattice_ui_theme_v1 *theme);

LATTICE_UI_API lattice_ui_widget *lattice_ui_box_create_v1(
    lattice_ui_context *context, uint32_t axis, float spacing,
    float flex_weight);
LATTICE_UI_API lattice_ui_widget *lattice_ui_label_create_v1(
    lattice_ui_context *context, const char *utf8, uint32_t utf8_length,
    uint32_t text_color_role, float flex_weight);
LATTICE_UI_API lattice_ui_widget *lattice_ui_button_create_v1(
    lattice_ui_context *context, const char *utf8, uint32_t utf8_length,
    float flex_weight, lattice_ui_button_activated_fn callback,
    void *user_data);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_widget_add_child_v1(
    lattice_ui_widget *parent, lattice_ui_widget *child);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_context_set_root_v1(
    lattice_ui_context *context, lattice_ui_widget *root);
/* A modal is a detached container in the same context. It is drawn above the
 * window content with a dimmed backdrop and receives all input while open.
 * Only one modal can be open initially. Closing restores the prior focus. */
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_context_show_modal_v1(
    lattice_ui_context *context, lattice_ui_widget *content,
    const lattice_ui_modal_options_v1 *options,
    lattice_ui_modal_dismissed_fn dismissed, void *user_data);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_context_dismiss_modal_v1(
    lattice_ui_context *context);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_widget_set_flex_v1(
    lattice_ui_widget *widget, float flex_weight);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_widget_set_text_v1(
    lattice_ui_widget *widget, const char *utf8, uint32_t utf8_length);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_widget_bounds_v1(
    const lattice_ui_widget *widget, lattice_ui_rect_v1 *bounds);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_widget_accessibility_v1(
    const lattice_ui_widget *widget,
    lattice_ui_accessibility_info_v1 *information);

/* Layout assigns the root the supplied bounds and arranges all descendants.
 * Emit appends commands to the supplied list; callers clear it between frames. */
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_context_layout_v1(
    lattice_ui_context *context, const lattice_ui_rect_v1 *bounds);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_context_emit_v1(
    lattice_ui_context *context, lattice_render_command_list_v2 *commands);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_context_handle_event_v1(
    lattice_ui_context *context, const lattice_ui_event_v1 *event);

#ifdef __cplusplus
}
#endif

#endif
