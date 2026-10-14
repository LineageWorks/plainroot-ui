#ifndef PLAINROOT_UI_THEME_H
#define PLAINROOT_UI_THEME_H

#include <plainroot/ui/ui.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PLAINROOT_UI_SPACING_COUNT_V2 8u
#define PLAINROOT_UI_MATERIAL_COLOR_ROLE_COUNT_V3 47u
#define PLAINROOT_UI_COLOR_ROLE_COUNT_V3 \
  (PLAINROOT_UI_COLOR_ROLE_COUNT + PLAINROOT_UI_MATERIAL_COLOR_ROLE_COUNT_V3)

/* Spacing values are logical UI units. The number in each name is its
 * multiple of the four-unit base step, not its array index. */
typedef enum plainroot_ui_spacing_token_v2 {
  PLAINROOT_UI_SPACE_0 = 0,
  PLAINROOT_UI_SPACE_1 = 1,
  PLAINROOT_UI_SPACE_2 = 2,
  PLAINROOT_UI_SPACE_3 = 3,
  PLAINROOT_UI_SPACE_4 = 4,
  PLAINROOT_UI_SPACE_6 = 5,
  PLAINROOT_UI_SPACE_8 = 6,
  PLAINROOT_UI_SPACE_12 = 7,
} plainroot_ui_spacing_token_v2;

/* V2 keeps the V1 theme intact and adds a customizable spacing scale. Values
 * are logical UI units and must be nondecreasing; SPACE_0 is always zero.
 * SPACE_2 is also the compatibility spacing value used by existing widgets.
 * V1 callers remain supported; their scale is derived from base.spacing. */
typedef struct plainroot_ui_theme_v2 {
  uint32_t struct_size;
  plainroot_ui_theme_v1 base;
  float spacing[PLAINROOT_UI_SPACING_COUNT_V2];
} plainroot_ui_theme_v2;

/* V3 stores the V1 colors in slots 0..8 as compatibility projections and
 * Material 3 semantic roles in slots 9 onward. `base` carries V2 metrics and
 * spacing; V3 consumers derive the compatibility colors from semantic roles. */
typedef enum plainroot_ui_color_role_v3 {
  PLAINROOT_UI_COLOR_PRIMARY_V3 = PLAINROOT_UI_COLOR_ROLE_COUNT,
  PLAINROOT_UI_COLOR_ON_PRIMARY_V3,
  PLAINROOT_UI_COLOR_PRIMARY_CONTAINER_V3,
  PLAINROOT_UI_COLOR_ON_PRIMARY_CONTAINER_V3,
  PLAINROOT_UI_COLOR_SECONDARY_V3,
  PLAINROOT_UI_COLOR_ON_SECONDARY_V3,
  PLAINROOT_UI_COLOR_SECONDARY_CONTAINER_V3,
  PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3,
  PLAINROOT_UI_COLOR_TERTIARY_V3,
  PLAINROOT_UI_COLOR_ON_TERTIARY_V3,
  PLAINROOT_UI_COLOR_TERTIARY_CONTAINER_V3,
  PLAINROOT_UI_COLOR_ON_TERTIARY_CONTAINER_V3,
  PLAINROOT_UI_COLOR_ERROR_V3,
  PLAINROOT_UI_COLOR_ON_ERROR_V3,
  PLAINROOT_UI_COLOR_ERROR_CONTAINER_V3,
  PLAINROOT_UI_COLOR_ON_ERROR_CONTAINER_V3,
  PLAINROOT_UI_COLOR_SURFACE_V3,
  PLAINROOT_UI_COLOR_ON_SURFACE_V3,
  PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3,
  PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
  PLAINROOT_UI_COLOR_SURFACE_DIM_V3,
  PLAINROOT_UI_COLOR_SURFACE_BRIGHT_V3,
  PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOWEST_V3,
  PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3,
  PLAINROOT_UI_COLOR_SURFACE_CONTAINER_V3,
  PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGH_V3,
  PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGHEST_V3,
  PLAINROOT_UI_COLOR_OUTLINE_V3,
  PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3,
  PLAINROOT_UI_COLOR_INVERSE_SURFACE_V3,
  PLAINROOT_UI_COLOR_INVERSE_ON_SURFACE_V3,
  PLAINROOT_UI_COLOR_INVERSE_PRIMARY_V3,
  PLAINROOT_UI_COLOR_SHADOW_V3,
  PLAINROOT_UI_COLOR_SCRIM_V3,
  PLAINROOT_UI_COLOR_SURFACE_TINT_V3,
  PLAINROOT_UI_COLOR_PRIMARY_FIXED_V3,
  PLAINROOT_UI_COLOR_PRIMARY_FIXED_DIM_V3,
  PLAINROOT_UI_COLOR_ON_PRIMARY_FIXED_V3,
  PLAINROOT_UI_COLOR_ON_PRIMARY_FIXED_VARIANT_V3,
  PLAINROOT_UI_COLOR_SECONDARY_FIXED_V3,
  PLAINROOT_UI_COLOR_SECONDARY_FIXED_DIM_V3,
  PLAINROOT_UI_COLOR_ON_SECONDARY_FIXED_V3,
  PLAINROOT_UI_COLOR_ON_SECONDARY_FIXED_VARIANT_V3,
  PLAINROOT_UI_COLOR_TERTIARY_FIXED_V3,
  PLAINROOT_UI_COLOR_TERTIARY_FIXED_DIM_V3,
  PLAINROOT_UI_COLOR_ON_TERTIARY_FIXED_V3,
  PLAINROOT_UI_COLOR_ON_TERTIARY_FIXED_VARIANT_V3,
} plainroot_ui_color_role_v3;

typedef struct plainroot_ui_theme_v3 {
  uint32_t struct_size;
  plainroot_ui_theme_v2 base;
  float colors[PLAINROOT_UI_COLOR_ROLE_COUNT_V3][4];
} plainroot_ui_theme_v3;

typedef enum plainroot_ui_motion_scheme_v1 {
  PLAINROOT_UI_MOTION_SCHEME_STANDARD = 1,
  PLAINROOT_UI_MOTION_SCHEME_EXPRESSIVE = 2,
} plainroot_ui_motion_scheme_v1;

typedef enum plainroot_ui_motion_token_v1 {
  PLAINROOT_UI_MOTION_FAST_SPATIAL = 1,
  PLAINROOT_UI_MOTION_DEFAULT_SPATIAL = 2,
  PLAINROOT_UI_MOTION_SLOW_SPATIAL = 3,
  PLAINROOT_UI_MOTION_FAST_EFFECTS = 4,
  PLAINROOT_UI_MOTION_DEFAULT_EFFECTS = 5,
  PLAINROOT_UI_MOTION_SLOW_EFFECTS = 6,
} plainroot_ui_motion_token_v1;

/* Spring stiffness uses the same abstract units as Material 3's spring
 * tokens. Damping ratio 1.0 is critically damped. These values describe
 * motion only; theme motion_scale and reduced_motion remain policy inputs. */
typedef struct plainroot_ui_motion_spring_v1 {
  uint32_t struct_size;
  float stiffness;
  float damping_ratio;
} plainroot_ui_motion_spring_v1;

/* V4 adds a named motion scheme while keeping all V3 color and spacing data
 * intact. The built-in schemes expose six spatial/effects spring tokens. */
typedef struct plainroot_ui_theme_v4 {
  uint32_t struct_size;
  plainroot_ui_theme_v3 base;
  uint32_t motion_scheme;
} plainroot_ui_theme_v4;

/* Motion policy semantics for animation implementations using this theme:
 * motion_scale is a duration multiplier (1 is normal speed, values above 1
 * are slower, values between 0 and 1 are faster, and 0 snaps to the target).
 * reduced_motion suppresses nonessential spatial and repeating motion;
 * essential state feedback remains visible without requiring movement. */

PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_theme_default_v2(
    uint32_t preset, plainroot_ui_theme_v2 *theme);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_theme_validate_v2(
    const plainroot_ui_theme_v2 *theme);
/* Returns the requested logical-unit value. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_theme_spacing_v2(
    const plainroot_ui_theme_v2 *theme, uint32_t token, float *value);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_theme_default_v3(
    uint32_t preset, plainroot_ui_theme_v3 *theme);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_theme_validate_v3(
    const plainroot_ui_theme_v3 *theme);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_theme_color_v3(
    const plainroot_ui_theme_v3 *theme, uint32_t role, float rgba[4]);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_theme_default_v4(
    uint32_t preset, plainroot_ui_theme_v4 *theme);
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_theme_validate_v4(
    const plainroot_ui_theme_v4 *theme);
/* Returns a copy of one immutable built-in spring token. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_theme_motion_token_v1(
    uint32_t scheme, uint32_t token,
    plainroot_ui_motion_spring_v1 *spring);
/* Reads a versioned, data-only semantic theme snapshot. The input may be the
 * snapshot object or a generated theme bundle containing a `ui_theme` member.
 * Unknown members are ignored; missing or invalid required values reject the
 * whole snapshot. `theme->struct_size` must be initialized by the caller. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_theme_parse_json_v1(
    const char *json_utf8, size_t json_length, plainroot_ui_theme_v3 *theme);
/* V2 reads the same generated bundle shape as parser V1 plus an optional
 * `motion_scheme` string (`standard` or `expressive`). Missing scheme defaults
 * to standard. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_theme_parse_json_v2(
    const char *json_utf8, size_t json_length, plainroot_ui_theme_v4 *theme);

#ifdef __cplusplus
}
#endif

#endif
