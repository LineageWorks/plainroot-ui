#ifndef LATTICE_UI_THEME_H
#define LATTICE_UI_THEME_H

#include <lattice/ui/ui.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LATTICE_UI_SPACING_COUNT_V2 8u
#define LATTICE_UI_MATERIAL_COLOR_ROLE_COUNT_V3 47u
#define LATTICE_UI_COLOR_ROLE_COUNT_V3 \
  (LATTICE_UI_COLOR_ROLE_COUNT + LATTICE_UI_MATERIAL_COLOR_ROLE_COUNT_V3)

/* Spacing values are logical UI units. The number in each name is its
 * multiple of the four-unit base step, not its array index. */
typedef enum lattice_ui_spacing_token_v2 {
  LATTICE_UI_SPACE_0 = 0,
  LATTICE_UI_SPACE_1 = 1,
  LATTICE_UI_SPACE_2 = 2,
  LATTICE_UI_SPACE_3 = 3,
  LATTICE_UI_SPACE_4 = 4,
  LATTICE_UI_SPACE_6 = 5,
  LATTICE_UI_SPACE_8 = 6,
  LATTICE_UI_SPACE_12 = 7,
} lattice_ui_spacing_token_v2;

/* V2 keeps the V1 theme intact and adds a customizable spacing scale. Values
 * are logical UI units and must be nondecreasing; SPACE_0 is always zero.
 * SPACE_2 is also the compatibility spacing value used by existing widgets.
 * V1 callers remain supported; their scale is derived from base.spacing. */
typedef struct lattice_ui_theme_v2 {
  uint32_t struct_size;
  lattice_ui_theme_v1 base;
  float spacing[LATTICE_UI_SPACING_COUNT_V2];
} lattice_ui_theme_v2;

/* V3 stores the V1 colors in slots 0..8 as compatibility projections and
 * Material 3 semantic roles in slots 9 onward. `base` carries V2 metrics and
 * spacing; V3 consumers derive the compatibility colors from semantic roles. */
typedef enum lattice_ui_color_role_v3 {
  LATTICE_UI_COLOR_PRIMARY_V3 = LATTICE_UI_COLOR_ROLE_COUNT,
  LATTICE_UI_COLOR_ON_PRIMARY_V3,
  LATTICE_UI_COLOR_PRIMARY_CONTAINER_V3,
  LATTICE_UI_COLOR_ON_PRIMARY_CONTAINER_V3,
  LATTICE_UI_COLOR_SECONDARY_V3,
  LATTICE_UI_COLOR_ON_SECONDARY_V3,
  LATTICE_UI_COLOR_SECONDARY_CONTAINER_V3,
  LATTICE_UI_COLOR_ON_SECONDARY_CONTAINER_V3,
  LATTICE_UI_COLOR_TERTIARY_V3,
  LATTICE_UI_COLOR_ON_TERTIARY_V3,
  LATTICE_UI_COLOR_TERTIARY_CONTAINER_V3,
  LATTICE_UI_COLOR_ON_TERTIARY_CONTAINER_V3,
  LATTICE_UI_COLOR_ERROR_V3,
  LATTICE_UI_COLOR_ON_ERROR_V3,
  LATTICE_UI_COLOR_ERROR_CONTAINER_V3,
  LATTICE_UI_COLOR_ON_ERROR_CONTAINER_V3,
  LATTICE_UI_COLOR_SURFACE_V3,
  LATTICE_UI_COLOR_ON_SURFACE_V3,
  LATTICE_UI_COLOR_SURFACE_VARIANT_V3,
  LATTICE_UI_COLOR_ON_SURFACE_VARIANT_V3,
  LATTICE_UI_COLOR_SURFACE_DIM_V3,
  LATTICE_UI_COLOR_SURFACE_BRIGHT_V3,
  LATTICE_UI_COLOR_SURFACE_CONTAINER_LOWEST_V3,
  LATTICE_UI_COLOR_SURFACE_CONTAINER_LOW_V3,
  LATTICE_UI_COLOR_SURFACE_CONTAINER_V3,
  LATTICE_UI_COLOR_SURFACE_CONTAINER_HIGH_V3,
  LATTICE_UI_COLOR_SURFACE_CONTAINER_HIGHEST_V3,
  LATTICE_UI_COLOR_OUTLINE_V3,
  LATTICE_UI_COLOR_OUTLINE_VARIANT_V3,
  LATTICE_UI_COLOR_INVERSE_SURFACE_V3,
  LATTICE_UI_COLOR_INVERSE_ON_SURFACE_V3,
  LATTICE_UI_COLOR_INVERSE_PRIMARY_V3,
  LATTICE_UI_COLOR_SHADOW_V3,
  LATTICE_UI_COLOR_SCRIM_V3,
  LATTICE_UI_COLOR_SURFACE_TINT_V3,
  LATTICE_UI_COLOR_PRIMARY_FIXED_V3,
  LATTICE_UI_COLOR_PRIMARY_FIXED_DIM_V3,
  LATTICE_UI_COLOR_ON_PRIMARY_FIXED_V3,
  LATTICE_UI_COLOR_ON_PRIMARY_FIXED_VARIANT_V3,
  LATTICE_UI_COLOR_SECONDARY_FIXED_V3,
  LATTICE_UI_COLOR_SECONDARY_FIXED_DIM_V3,
  LATTICE_UI_COLOR_ON_SECONDARY_FIXED_V3,
  LATTICE_UI_COLOR_ON_SECONDARY_FIXED_VARIANT_V3,
  LATTICE_UI_COLOR_TERTIARY_FIXED_V3,
  LATTICE_UI_COLOR_TERTIARY_FIXED_DIM_V3,
  LATTICE_UI_COLOR_ON_TERTIARY_FIXED_V3,
  LATTICE_UI_COLOR_ON_TERTIARY_FIXED_VARIANT_V3,
} lattice_ui_color_role_v3;

typedef struct lattice_ui_theme_v3 {
  uint32_t struct_size;
  lattice_ui_theme_v2 base;
  float colors[LATTICE_UI_COLOR_ROLE_COUNT_V3][4];
} lattice_ui_theme_v3;

LATTICE_UI_API lattice_ui_result_v1 lattice_ui_theme_default_v2(
    uint32_t preset, lattice_ui_theme_v2 *theme);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_theme_validate_v2(
    const lattice_ui_theme_v2 *theme);
/* Returns the requested logical-unit value. */
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_theme_spacing_v2(
    const lattice_ui_theme_v2 *theme, uint32_t token, float *value);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_theme_default_v3(
    uint32_t preset, lattice_ui_theme_v3 *theme);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_theme_validate_v3(
    const lattice_ui_theme_v3 *theme);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_theme_color_v3(
    const lattice_ui_theme_v3 *theme, uint32_t role, float rgba[4]);

#ifdef __cplusplus
}
#endif

#endif
