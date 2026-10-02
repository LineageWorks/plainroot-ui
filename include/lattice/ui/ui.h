#ifndef LATTICE_UI_UI_H
#define LATTICE_UI_UI_H

#include <lattice/render/render.h>

#include <stddef.h>
#include <stdint.h>

#if defined _WIN32 || defined __CYGWIN__
#  ifdef LATTICE_UI_BUILD
#    define LATTICE_UI_API __declspec(dllexport)
#  else
#    define LATTICE_UI_API __declspec(dllimport)
#  endif
#elif defined __GNUC__
#  define LATTICE_UI_API __attribute__((visibility("default")))
#else
#  define LATTICE_UI_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define LATTICE_UI_ABI_VERSION 1u
#define LATTICE_UI_COLOR_ROLE_COUNT 9u

typedef enum lattice_ui_result_v1 {
  LATTICE_UI_RESULT_OK = 0,
  LATTICE_UI_RESULT_INVALID_ARGUMENT = 1,
  LATTICE_UI_RESULT_INSUFFICIENT_SPACE = 2,
  LATTICE_UI_RESULT_RENDER_ERROR = 3,
  LATTICE_UI_RESULT_OUT_OF_MEMORY = 4,
  LATTICE_UI_RESULT_INTERNAL_ERROR = 5,
} lattice_ui_result_v1;

typedef enum lattice_ui_theme_preset_v1 {
  LATTICE_UI_THEME_LIGHT = 1,
  LATTICE_UI_THEME_DARK = 2,
  LATTICE_UI_THEME_HIGH_CONTRAST = 3,
} lattice_ui_theme_preset_v1;

typedef enum lattice_ui_color_role_v1 {
  LATTICE_UI_COLOR_CANVAS = 0,
  LATTICE_UI_COLOR_SURFACE = 1,
  LATTICE_UI_COLOR_SURFACE_VARIANT = 2,
  LATTICE_UI_COLOR_TEXT_PRIMARY = 3,
  LATTICE_UI_COLOR_TEXT_SECONDARY = 4,
  LATTICE_UI_COLOR_ACCENT = 5,
  LATTICE_UI_COLOR_ON_ACCENT = 6,
  LATTICE_UI_COLOR_FOCUS = 7,
  LATTICE_UI_COLOR_DANGER = 8,
} lattice_ui_color_role_v1;

typedef enum lattice_ui_axis_v1 {
  LATTICE_UI_AXIS_HORIZONTAL = 1,
  LATTICE_UI_AXIS_VERTICAL = 2,
} lattice_ui_axis_v1;

/* Color channels are passed through as normalized RGBA values. Distances are
 * logical UI units; line_height is a multiplier of font_size. */
typedef struct lattice_ui_theme_v1 {
  uint32_t struct_size;
  float colors[LATTICE_UI_COLOR_ROLE_COUNT][4];
  float font_size;
  float line_height;
  float spacing;
  float control_radius;
  float focus_width;
  float motion_scale;
  uint32_t reduced_motion;
} lattice_ui_theme_v1;

typedef struct lattice_ui_rect_v1 {
  uint32_t struct_size;
  float x;
  float y;
  float width;
  float height;
} lattice_ui_rect_v1;

/* Linear layout items use main-axis sizes. Flexible items share extra space
 * by flex_weight and shrink toward minimum_size when space is tight. Items
 * with zero flex_weight remain at preferred_size. Cross-axis geometry fills
 * the supplied bounds. */
typedef struct lattice_ui_linear_item_v1 {
  uint32_t struct_size;
  float minimum_size;
  float preferred_size;
  float flex_weight;
} lattice_ui_linear_item_v1;

LATTICE_UI_API uint32_t lattice_ui_abi_version(void);
/* Initialize output structs with struct_size = sizeof(struct) before use. */
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_theme_default_v1(
    uint32_t preset, lattice_ui_theme_v1 *theme);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_theme_validate_v1(
    const lattice_ui_theme_v1 *theme);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_theme_color_v1(
    const lattice_ui_theme_v1 *theme, uint32_t role, float rgba[4]);

/* On failure, output rectangles are left unchanged. Callers initialize each
 * output struct's struct_size before calling. */
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_layout_linear_v1(
    uint32_t axis, float spacing, const lattice_ui_rect_v1 *bounds,
    const lattice_ui_linear_item_v1 *items, size_t item_count,
    lattice_ui_rect_v1 *outputs);

LATTICE_UI_API lattice_ui_result_v1 lattice_ui_emit_surface_v1(
    const lattice_ui_theme_v1 *theme, uint32_t color_role,
    const lattice_ui_rect_v1 *bounds, float corner_radius,
    lattice_render_command_list *commands);

#ifdef __cplusplus
}
#endif

#endif
