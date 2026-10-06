#ifndef LATTICE_UI_STYLE_H
#define LATTICE_UI_STYLE_H

#include <lattice/ui/widgets.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Style rules are evaluated in array order; later matching rules override
 * properties set by earlier rules. A role of zero matches every widget.
 * State bits use lattice_ui_widget_state_v1. */
enum {
  LATTICE_UI_STYLE_TEXT_COLOR = 1u << 0,
  LATTICE_UI_STYLE_SURFACE_COLOR = 1u << 1,
  LATTICE_UI_STYLE_BORDER_COLOR = 1u << 2,
  LATTICE_UI_STYLE_BORDER_WIDTH = 1u << 3,
  LATTICE_UI_STYLE_CORNER_RADIUS = 1u << 4,
  LATTICE_UI_STYLE_PADDING = 1u << 5,
  LATTICE_UI_STYLE_GAP = 1u << 6,
};

typedef struct lattice_ui_style_rule_v1 {
  uint32_t struct_size;
  uint32_t widget_role;
  uint32_t required_state;
  uint32_t forbidden_state;
  uint32_t properties;
  uint32_t text_color_role;
  uint32_t surface_color_role;
  uint32_t border_color_role;
  float border_width;
  float corner_radius;
  float padding_left;
  float padding_top;
  float padding_right;
  float padding_bottom;
  float gap;
  const char *style_class_utf8;
  uint32_t style_class_length;
} lattice_ui_style_rule_v1;

/* The context copies rules. Padding and gap are logical UI units. Color
 * properties reference semantic theme roles, so palette changes are reflected
 * without rebuilding the rules. */
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_context_set_style_rules_v1(
    lattice_ui_context *context, const lattice_ui_style_rule_v1 *rules,
    size_t rule_count);

/* Disabling a widget removes it from pointer and keyboard interaction and
 * exposes the disabled accessibility/style state. */
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_widget_set_enabled_v1(
    lattice_ui_widget *widget, uint32_t enabled);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_widget_set_style_class_v1(
    lattice_ui_widget *widget, const char *style_class_utf8,
    uint32_t style_class_length);

#ifdef __cplusplus
}
#endif

#endif
