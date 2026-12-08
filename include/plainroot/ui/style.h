/**
 * @file
 * @brief Style declarations and rule sets applied to widget trees.
 *
 * Rule sets and the supported stylesheet subset supply semantic styling to a
 * UI context. A rejected stylesheet leaves the current rules in use.
 */

#ifndef PLAINROOT_UI_STYLE_H
#define PLAINROOT_UI_STYLE_H

#include <plainroot/ui/widgets.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum plainroot_ui_style_property_v1 {
  PLAINROOT_UI_STYLE_TEXT_COLOR_ROLE = 1u << 0,
  PLAINROOT_UI_STYLE_CORNER_RADIUS = 1u << 1,
} plainroot_ui_style_property_v1;

/** Properties omitted from property_mask keep their theme or widget default.
 * Color values refer to semantic roles so appearance changes remain live. */
typedef struct plainroot_ui_style_declarations_v1 {
  uint32_t struct_size;
  uint32_t property_mask;
  uint32_t text_color_role;
  float corner_radius;
} plainroot_ui_style_declarations_v1;

/** Rules match a widget role, every whitespace-separated ASCII class name, and
 * the specified state values. widget_role == 0 and an empty class list are
 * wildcards. At equal selector specificity, later rules win per property. */
typedef struct plainroot_ui_style_rule_v1 {
  uint32_t struct_size;
  uint32_t widget_role;
  const char *classes_utf8;
  uint32_t classes_length;
  uint32_t state_mask;
  uint32_t state_values;
  plainroot_ui_style_declarations_v1 declarations;
} plainroot_ui_style_rule_v1;

enum {
  PLAINROOT_UI_STYLE_SURFACE_COLOR_ROLE_V2 = 1u << 2,
  PLAINROOT_UI_STYLE_BORDER_COLOR_ROLE_V2 = 1u << 3,
  PLAINROOT_UI_STYLE_BORDER_WIDTH_V2 = 1u << 4,
  PLAINROOT_UI_STYLE_PADDING_V2 = 1u << 5,
  PLAINROOT_UI_STYLE_GAP_V2 = 1u << 6,
};

/** V2 adds semantic surfaces and borders plus logical-unit layout spacing.
 * The V1 declarations remain available unchanged in base. */
typedef struct plainroot_ui_style_declarations_v2 {
  uint32_t struct_size;
  plainroot_ui_style_declarations_v1 base;
  uint32_t property_mask;
  uint32_t surface_color_role;
  uint32_t border_color_role;
  float border_width;
  float padding_left;
  float padding_top;
  float padding_right;
  float padding_bottom;
  float gap;
} plainroot_ui_style_declarations_v2;

typedef struct plainroot_ui_style_rule_v2 {
  uint32_t struct_size;
  uint32_t widget_role;
  const char *classes_utf8;
  uint32_t classes_length;
  uint32_t state_mask;
  uint32_t state_values;
  plainroot_ui_style_declarations_v2 declarations;
} plainroot_ui_style_rule_v2;

enum {
  PLAINROOT_UI_STYLE_MARGIN_V3 = 1u << 7,
};

/** V3 adds per-edge outer spacing, measured and laid out around each widget.
 * Margin values use logical UI units from the active theme spacing scale. */
typedef struct plainroot_ui_style_declarations_v3 {
  uint32_t struct_size;
  plainroot_ui_style_declarations_v2 base;
  uint32_t property_mask;
  float margin_left;
  float margin_top;
  float margin_right;
  float margin_bottom;
} plainroot_ui_style_declarations_v3;

typedef struct plainroot_ui_style_rule_v3 {
  uint32_t struct_size;
  uint32_t widget_role;
  const char *classes_utf8;
  uint32_t classes_length;
  uint32_t state_mask;
  uint32_t state_values;
  plainroot_ui_style_declarations_v3 declarations;
} plainroot_ui_style_rule_v3;

/** Replaces the context stylesheet. Rules and strings are copied. An empty
 * class string clears widget classes; a zero rule count clears all rules. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_set_style_rules_v1(
    plainroot_ui_context *context, const plainroot_ui_style_rule_v1 *rules,
    size_t rule_count);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_set_style_rules_v2(
    plainroot_ui_context *context, const plainroot_ui_style_rule_v2 *rules,
    size_t rule_count);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_set_style_rules_v3(
    plainroot_ui_context *context, const plainroot_ui_style_rule_v3 *rules,
    size_t rule_count);
/** Parses the supported CSS subset, including bounded nested width/height
 * `@media` conditions, semantic label font roles, and opacity transitions, then
 * replaces the context stylesheet. The UTF-8 source is copied. Theme variables
 * resolve against this context. Unsupported syntax or failed parsing leaves
 * the active stylesheet unchanged. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_set_stylesheet_v1(
    plainroot_ui_context *context, const char *css_utf8, size_t css_length);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_style_classes_v1(
    plainroot_ui_widget *widget, const char *classes_utf8,
    uint32_t classes_length);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_widget_set_enabled_v1(
    plainroot_ui_widget *widget, uint32_t enabled);

/** Canonical CSS custom properties map to semantic theme roles, including
 * --plainroot-color-primary and --plainroot-color-on-primary. Accent variable
 * names remain aliases for the corresponding primary roles. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_color_variable_v1(
    const plainroot_ui_context *context, const char *variable_utf8,
    uint32_t variable_length, float rgba[4]);
/** Spacing variables --plainroot-space-0, --plainroot-space-1,
 * --plainroot-space-2, --plainroot-space-3, --plainroot-space-4,
 * --plainroot-space-6, --plainroot-space-8, and --plainroot-space-12 resolve
 * against the context's current spacing scale. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_context_spacing_variable_v2(
    const plainroot_ui_context *context, const char *variable_utf8,
    uint32_t variable_length, float *value);

#ifdef __cplusplus
}
#endif

#endif
