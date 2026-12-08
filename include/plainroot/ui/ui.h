/**
 * @file
 * @brief Core UI context, geometry, layout, event dispatch, focus, and drawing interfaces.
 *
 * A context hosts widget state and supplies layout, drawing, focus, and input
 * dispatch. Toolkit applications generally attach that context to a window
 * and let the Toolkit coordinate frame presentation.
 */

#ifndef PLAINROOT_UI_UI_H
#define PLAINROOT_UI_UI_H

#include <plainroot/render/render.h>

#include <stddef.h>
#include <stdint.h>

#if defined _WIN32 || defined __CYGWIN__
#  ifdef PLAINROOT_UI_BUILD
#    define PLAINROOT_UI_API __declspec(dllexport)
#  else
#    define PLAINROOT_UI_API __declspec(dllimport)
#  endif
#elif defined __GNUC__
#  define PLAINROOT_UI_API __attribute__((visibility("default")))
#else
#  define PLAINROOT_UI_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define PLAINROOT_UI_ABI_VERSION 1u
#define PLAINROOT_UI_COLOR_ROLE_COUNT 9u

typedef enum plainroot_ui_result_v1 {
  PLAINROOT_UI_RESULT_OK = 0,
  PLAINROOT_UI_RESULT_INVALID_ARGUMENT = 1,
  PLAINROOT_UI_RESULT_INSUFFICIENT_SPACE = 2,
  PLAINROOT_UI_RESULT_RENDER_ERROR = 3,
  PLAINROOT_UI_RESULT_OUT_OF_MEMORY = 4,
  PLAINROOT_UI_RESULT_INTERNAL_ERROR = 5,
} plainroot_ui_result_v1;

typedef enum plainroot_ui_theme_preset_v1 {
  PLAINROOT_UI_THEME_LIGHT = 1,
  PLAINROOT_UI_THEME_DARK = 2,
  PLAINROOT_UI_THEME_HIGH_CONTRAST = 3,
} plainroot_ui_theme_preset_v1;

typedef enum plainroot_ui_color_role_v1 {
  PLAINROOT_UI_COLOR_CANVAS = 0,
  PLAINROOT_UI_COLOR_SURFACE = 1,
  PLAINROOT_UI_COLOR_SURFACE_VARIANT = 2,
  PLAINROOT_UI_COLOR_TEXT_PRIMARY = 3,
  PLAINROOT_UI_COLOR_TEXT_SECONDARY = 4,
  PLAINROOT_UI_COLOR_ACCENT = 5,
  PLAINROOT_UI_COLOR_ON_ACCENT = 6,
  PLAINROOT_UI_COLOR_FOCUS = 7,
  PLAINROOT_UI_COLOR_DANGER = 8,
} plainroot_ui_color_role_v1;

typedef enum plainroot_ui_axis_v1 {
  PLAINROOT_UI_AXIS_HORIZONTAL = 1,
  PLAINROOT_UI_AXIS_VERTICAL = 2,
} plainroot_ui_axis_v1;

/** Color channels are passed through as normalized RGBA values. Distances are
 * logical UI units; line_height is a multiplier of font_size. */
typedef struct plainroot_ui_theme_v1 {
  uint32_t struct_size;
  float colors[PLAINROOT_UI_COLOR_ROLE_COUNT][4];
  float font_size;
  float line_height;
  float spacing;
  float control_radius;
  float focus_width;
  float motion_scale;
  uint32_t reduced_motion;
} plainroot_ui_theme_v1;

typedef struct plainroot_ui_rect_v1 {
  uint32_t struct_size;
  float x;
  float y;
  float width;
  float height;
} plainroot_ui_rect_v1;

/** Linear layout items use main-axis sizes. Flexible items share extra space
 * by flex_weight and shrink toward minimum_size when space is tight. Items
 * with zero flex_weight remain at preferred_size. Cross-axis geometry fills
 * the supplied bounds. */
typedef struct plainroot_ui_linear_item_v1 {
  uint32_t struct_size;
  float minimum_size;
  float preferred_size;
  float flex_weight;
} plainroot_ui_linear_item_v1;

PLAINROOT_UI_API uint32_t plainroot_ui_abi_version(void);
/** Initialize output structs with struct_size = sizeof(struct) before use. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_theme_default_v1(
    uint32_t preset, plainroot_ui_theme_v1 *theme);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_theme_validate_v1(
    const plainroot_ui_theme_v1 *theme);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_theme_color_v1(
    const plainroot_ui_theme_v1 *theme, uint32_t role, float rgba[4]);

/** On failure, output rectangles are left unchanged. Callers initialize each
 * output struct's struct_size before calling. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_layout_linear_v1(
    uint32_t axis, float spacing, const plainroot_ui_rect_v1 *bounds,
    const plainroot_ui_linear_item_v1 *items, size_t item_count,
    plainroot_ui_rect_v1 *outputs);

PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_emit_surface_v1(
    const plainroot_ui_theme_v1 *theme, uint32_t color_role,
    const plainroot_ui_rect_v1 *bounds, float corner_radius,
    plainroot_render_command_list *commands);

#ifdef __cplusplus
}
#endif

#endif
