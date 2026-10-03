#ifndef LATTICE_UI_THEME_H
#define LATTICE_UI_THEME_H

#include <lattice/ui/ui.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LATTICE_UI_SPACING_COUNT_V2 8u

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

LATTICE_UI_API lattice_ui_result_v1 lattice_ui_theme_default_v2(
    uint32_t preset, lattice_ui_theme_v2 *theme);
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_theme_validate_v2(
    const lattice_ui_theme_v2 *theme);
/* Returns the requested logical-unit value. */
LATTICE_UI_API lattice_ui_result_v1 lattice_ui_theme_spacing_v2(
    const lattice_ui_theme_v2 *theme, uint32_t token, float *value);

#ifdef __cplusplus
}
#endif

#endif
