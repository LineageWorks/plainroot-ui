#include <plainroot/ui/theme.h>

#include <algorithm>
#include <array>
#include <cmath>

namespace {

using Rgba = std::array<float, 4>;

void set_color(plainroot_ui_theme_v3* theme, uint32_t role, float red,
               float green, float blue, float alpha = 1.0F) {
  const float value[4]{red, green, blue, alpha};
  std::copy(value, value + 4, theme->colors[role]);
}

void set_color(plainroot_ui_theme_v3* theme, uint32_t role,
               const Rgba& color) {
  std::copy(color.begin(), color.end(), theme->colors[role]);
}

void set_color(plainroot_ui_theme_v3* theme, uint32_t role,
               const float color[4]) {
  std::copy_n(color, 4, theme->colors[role]);
}

}  // namespace

extern "C" {

plainroot_ui_result_v1 plainroot_ui_theme_default_v3(
    uint32_t preset, plainroot_ui_theme_v3* theme) {
  if (theme == nullptr || theme->struct_size < sizeof(*theme))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  plainroot_ui_theme_v3 value{};
  value.struct_size = sizeof(value);
  value.base.struct_size = sizeof(value.base);
  value.base.base.struct_size = sizeof(value.base.base);
  const auto result = plainroot_ui_theme_default_v2(preset, &value.base);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  for (uint32_t role = 0; role < PLAINROOT_UI_COLOR_ROLE_COUNT; ++role)
    std::copy(value.base.base.colors[role], value.base.base.colors[role] + 4,
              value.colors[role]);

  const bool high_contrast = preset == PLAINROOT_UI_THEME_HIGH_CONTRAST;
  const bool dark = preset == PLAINROOT_UI_THEME_DARK || high_contrast;
  const Rgba primary_container = high_contrast
      ? Rgba{0.04F, 0.06F, 0.34F, 1.0F}
      : dark ? Rgba{0.22F, 0.29F, 0.48F, 1.0F}
             : Rgba{0.85F, 0.89F, 0.99F, 1.0F};
  const Rgba on_primary_container = high_contrast
      ? Rgba{1.0F, 1.0F, 1.0F, 1.0F}
      : dark ? Rgba{0.88F, 0.90F, 1.0F, 1.0F}
             : Rgba{0.08F, 0.15F, 0.34F, 1.0F};
  const Rgba secondary = dark ? Rgba{0.70F, 0.78F, 0.93F, 1.0F}
                              : Rgba{0.29F, 0.37F, 0.55F, 1.0F};
  const Rgba on_secondary = dark ? Rgba{0.09F, 0.13F, 0.22F, 1.0F}
                                 : Rgba{1.0F, 1.0F, 1.0F, 1.0F};
  const Rgba secondary_container = high_contrast
      ? Rgba{0.12F, 0.12F, 0.12F, 1.0F}
      : dark ? Rgba{0.25F, 0.32F, 0.45F, 1.0F}
             : Rgba{0.88F, 0.91F, 0.97F, 1.0F};
  const Rgba on_secondary_container = high_contrast
      ? Rgba{1.0F, 1.0F, 1.0F, 1.0F}
      : dark ? Rgba{0.87F, 0.90F, 0.98F, 1.0F}
             : Rgba{0.10F, 0.15F, 0.25F, 1.0F};
  const Rgba tertiary = dark ? Rgba{0.84F, 0.67F, 0.84F, 1.0F}
                             : Rgba{0.45F, 0.27F, 0.46F, 1.0F};
  const Rgba on_tertiary = dark ? Rgba{0.20F, 0.10F, 0.21F, 1.0F}
                                : Rgba{1.0F, 1.0F, 1.0F, 1.0F};
  const Rgba tertiary_container = dark ? Rgba{0.40F, 0.26F, 0.42F, 1.0F}
                                       : Rgba{0.95F, 0.86F, 0.96F, 1.0F};
  const Rgba on_tertiary_container = dark ? Rgba{0.96F, 0.87F, 0.97F, 1.0F}
                                          : Rgba{0.20F, 0.10F, 0.22F, 1.0F};
  const Rgba error_container = high_contrast
      ? Rgba{0.42F, 0.04F, 0.06F, 1.0F}
      : dark ? Rgba{0.55F, 0.15F, 0.18F, 1.0F}
             : Rgba{1.0F, 0.85F, 0.84F, 1.0F};
  const Rgba on_error = high_contrast
      ? Rgba{1.0F, 1.0F, 1.0F, 1.0F}
      : dark ? Rgba{0.25F, 0.0F, 0.04F, 1.0F}
             : Rgba{1.0F, 1.0F, 1.0F, 1.0F};
  const Rgba on_error_container = high_contrast
      ? Rgba{1.0F, 1.0F, 1.0F, 1.0F}
      : dark ? Rgba{1.0F, 0.87F, 0.87F, 1.0F}
             : Rgba{0.36F, 0.04F, 0.07F, 1.0F};

  set_color(&value, PLAINROOT_UI_COLOR_PRIMARY_V3,
            value.base.base.colors[PLAINROOT_UI_COLOR_ACCENT]);
  set_color(&value, PLAINROOT_UI_COLOR_ON_PRIMARY_V3,
            value.base.base.colors[PLAINROOT_UI_COLOR_ON_ACCENT]);
  set_color(&value, PLAINROOT_UI_COLOR_PRIMARY_CONTAINER_V3,
            primary_container);
  set_color(&value, PLAINROOT_UI_COLOR_ON_PRIMARY_CONTAINER_V3,
            on_primary_container);
  set_color(&value, PLAINROOT_UI_COLOR_SECONDARY_V3, secondary);
  set_color(&value, PLAINROOT_UI_COLOR_ON_SECONDARY_V3, on_secondary);
  set_color(&value, PLAINROOT_UI_COLOR_SECONDARY_CONTAINER_V3,
            secondary_container);
  set_color(&value, PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3,
            on_secondary_container);
  set_color(&value, PLAINROOT_UI_COLOR_TERTIARY_V3, tertiary);
  set_color(&value, PLAINROOT_UI_COLOR_ON_TERTIARY_V3, on_tertiary);
  set_color(&value, PLAINROOT_UI_COLOR_TERTIARY_CONTAINER_V3,
            tertiary_container);
  set_color(&value, PLAINROOT_UI_COLOR_ON_TERTIARY_CONTAINER_V3,
            on_tertiary_container);
  set_color(&value, PLAINROOT_UI_COLOR_ERROR_V3,
            value.base.base.colors[PLAINROOT_UI_COLOR_DANGER]);
  set_color(&value, PLAINROOT_UI_COLOR_ON_ERROR_V3, on_error);
  set_color(&value, PLAINROOT_UI_COLOR_ERROR_CONTAINER_V3, error_container);
  set_color(&value, PLAINROOT_UI_COLOR_ON_ERROR_CONTAINER_V3,
            on_error_container);
  set_color(&value, PLAINROOT_UI_COLOR_SURFACE_V3,
            value.base.base.colors[PLAINROOT_UI_COLOR_CANVAS]);
  set_color(&value, PLAINROOT_UI_COLOR_ON_SURFACE_V3,
            value.base.base.colors[PLAINROOT_UI_COLOR_TEXT_PRIMARY]);
  set_color(&value, PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3,
            value.base.base.colors[PLAINROOT_UI_COLOR_SURFACE_VARIANT]);
  set_color(&value, PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
            value.base.base.colors[PLAINROOT_UI_COLOR_TEXT_SECONDARY]);
  set_color(&value, PLAINROOT_UI_COLOR_SURFACE_DIM_V3,
            high_contrast ? 0.0F : dark ? 0.035F : 0.84F,
            high_contrast ? 0.0F : dark ? 0.045F : 0.85F,
            high_contrast ? 0.0F : dark ? 0.070F : 0.88F);
  set_color(&value, PLAINROOT_UI_COLOR_SURFACE_BRIGHT_V3,
            high_contrast ? 0.12F : dark ? 0.24F : 1.0F,
            high_contrast ? 0.12F : dark ? 0.27F : 1.0F,
            high_contrast ? 0.12F : dark ? 0.34F : 1.0F);
  set_color(&value, PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOWEST_V3,
            high_contrast ? 0.0F : dark ? 0.02F : 1.0F,
            high_contrast ? 0.0F : dark ? 0.03F : 1.0F,
            high_contrast ? 0.0F : dark ? 0.05F : 1.0F);
  set_color(&value, PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3,
            value.base.base.colors[PLAINROOT_UI_COLOR_SURFACE]);
  set_color(&value, PLAINROOT_UI_COLOR_SURFACE_CONTAINER_V3,
            value.base.base.colors[PLAINROOT_UI_COLOR_SURFACE_VARIANT]);
  set_color(&value, PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGH_V3,
            high_contrast ? 0.22F : dark ? 0.16F : 0.94F,
            high_contrast ? 0.22F : dark ? 0.19F : 0.95F,
            high_contrast ? 0.22F : dark ? 0.26F : 0.97F);
  set_color(&value, PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGHEST_V3,
            high_contrast ? 0.30F : dark ? 0.20F : 0.91F,
            high_contrast ? 0.30F : dark ? 0.23F : 0.93F,
            high_contrast ? 0.30F : dark ? 0.30F : 0.95F);
  if (high_contrast) {
    set_color(&value, PLAINROOT_UI_COLOR_OUTLINE_V3,
              0.88F, 0.88F, 0.88F);
    set_color(&value, PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3,
              0.60F, 0.60F, 0.60F);
  } else {
    set_color(&value, PLAINROOT_UI_COLOR_OUTLINE_V3,
              value.base.base.colors[PLAINROOT_UI_COLOR_TEXT_SECONDARY]);
    set_color(&value, PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3,
              value.base.base.colors[PLAINROOT_UI_COLOR_SURFACE_VARIANT]);
  }
  set_color(&value, PLAINROOT_UI_COLOR_INVERSE_SURFACE_V3,
            dark ? 0.90F : 0.18F, dark ? 0.91F : 0.19F,
            dark ? 0.96F : 0.25F);
  set_color(&value, PLAINROOT_UI_COLOR_INVERSE_ON_SURFACE_V3,
            dark ? 0.10F : 0.96F, dark ? 0.11F : 0.96F,
            dark ? 0.16F : 0.98F);
  set_color(&value, PLAINROOT_UI_COLOR_INVERSE_PRIMARY_V3,
            dark ? 0.20F : 0.67F, dark ? 0.37F : 0.76F,
            dark ? 0.74F : 1.0F);
  set_color(&value, PLAINROOT_UI_COLOR_SHADOW_V3, 0.0F, 0.0F, 0.0F);
  set_color(&value, PLAINROOT_UI_COLOR_SCRIM_V3, 0.0F, 0.0F, 0.0F);
  set_color(&value, PLAINROOT_UI_COLOR_SURFACE_TINT_V3,
            value.colors[PLAINROOT_UI_COLOR_PRIMARY_V3]);
  // Fixed accent roles intentionally stay the same in light and dark themes.
  set_color(&value, PLAINROOT_UI_COLOR_PRIMARY_FIXED_V3,
            0.918F, 0.867F, 1.0F);
  set_color(&value, PLAINROOT_UI_COLOR_PRIMARY_FIXED_DIM_V3,
            0.816F, 0.737F, 1.0F);
  set_color(&value, PLAINROOT_UI_COLOR_ON_PRIMARY_FIXED_V3,
            0.129F, 0.0F, 0.365F);
  set_color(&value, PLAINROOT_UI_COLOR_ON_PRIMARY_FIXED_VARIANT_V3,
            0.310F, 0.216F, 0.545F);
  set_color(&value, PLAINROOT_UI_COLOR_SECONDARY_FIXED_V3,
            0.910F, 0.871F, 0.973F);
  set_color(&value, PLAINROOT_UI_COLOR_SECONDARY_FIXED_DIM_V3,
            0.800F, 0.761F, 0.863F);
  set_color(&value, PLAINROOT_UI_COLOR_ON_SECONDARY_FIXED_V3,
            0.114F, 0.098F, 0.169F);
  set_color(&value, PLAINROOT_UI_COLOR_ON_SECONDARY_FIXED_VARIANT_V3,
            0.286F, 0.270F, 0.310F);
  set_color(&value, PLAINROOT_UI_COLOR_TERTIARY_FIXED_V3,
            1.0F, 0.847F, 0.894F);
  set_color(&value, PLAINROOT_UI_COLOR_TERTIARY_FIXED_DIM_V3,
            0.937F, 0.722F, 0.784F);
  set_color(&value, PLAINROOT_UI_COLOR_ON_TERTIARY_FIXED_V3,
            0.192F, 0.067F, 0.114F);
  set_color(&value, PLAINROOT_UI_COLOR_ON_TERTIARY_FIXED_VARIANT_V3,
            0.388F, 0.231F, 0.282F);

  const auto project = [&value](uint32_t legacy, uint32_t semantic) {
    std::copy(value.colors[semantic], value.colors[semantic] + 4,
              value.base.base.colors[legacy]);
    std::copy(value.colors[semantic], value.colors[semantic] + 4,
              value.colors[legacy]);
  };
  project(PLAINROOT_UI_COLOR_CANVAS, PLAINROOT_UI_COLOR_SURFACE_V3);
  project(PLAINROOT_UI_COLOR_SURFACE,
          PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3);
  project(PLAINROOT_UI_COLOR_SURFACE_VARIANT,
          PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3);
  project(PLAINROOT_UI_COLOR_TEXT_PRIMARY, PLAINROOT_UI_COLOR_ON_SURFACE_V3);
  project(PLAINROOT_UI_COLOR_TEXT_SECONDARY,
          PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3);
  project(PLAINROOT_UI_COLOR_ACCENT, PLAINROOT_UI_COLOR_PRIMARY_V3);
  project(PLAINROOT_UI_COLOR_ON_ACCENT, PLAINROOT_UI_COLOR_ON_PRIMARY_V3);
  if (!high_contrast)
    project(PLAINROOT_UI_COLOR_FOCUS, PLAINROOT_UI_COLOR_PRIMARY_V3);
  project(PLAINROOT_UI_COLOR_DANGER, PLAINROOT_UI_COLOR_ERROR_V3);

  *theme = value;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_theme_validate_v3(
    const plainroot_ui_theme_v3* theme) {
  if (theme == nullptr || theme->struct_size < sizeof(*theme) ||
      plainroot_ui_theme_validate_v2(&theme->base) != PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  for (const auto& color : theme->colors)
    for (const float component : color)
      if (!std::isfinite(component) || component < 0.0F || component > 1.0F)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_theme_color_v3(
    const plainroot_ui_theme_v3* theme, uint32_t role, float rgba[4]) {
  if (plainroot_ui_theme_validate_v3(theme) != PLAINROOT_UI_RESULT_OK ||
      role >= PLAINROOT_UI_COLOR_ROLE_COUNT_V3 || rgba == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (role < PLAINROOT_UI_COLOR_ROLE_COUNT) {
    switch (role) {
      case PLAINROOT_UI_COLOR_CANVAS: role = PLAINROOT_UI_COLOR_SURFACE_V3; break;
      case PLAINROOT_UI_COLOR_SURFACE:
        role = PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3;
        break;
      case PLAINROOT_UI_COLOR_SURFACE_VARIANT:
        role = PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3;
        break;
      case PLAINROOT_UI_COLOR_TEXT_PRIMARY:
        role = PLAINROOT_UI_COLOR_ON_SURFACE_V3;
        break;
      case PLAINROOT_UI_COLOR_TEXT_SECONDARY:
        role = PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3;
        break;
      case PLAINROOT_UI_COLOR_ACCENT: role = PLAINROOT_UI_COLOR_PRIMARY_V3; break;
      case PLAINROOT_UI_COLOR_ON_ACCENT:
        role = PLAINROOT_UI_COLOR_ON_PRIMARY_V3;
        break;
      case PLAINROOT_UI_COLOR_FOCUS: role = PLAINROOT_UI_COLOR_PRIMARY_V3; break;
      case PLAINROOT_UI_COLOR_DANGER: role = PLAINROOT_UI_COLOR_ERROR_V3; break;
      default: return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
  }
  std::copy(theme->colors[role], theme->colors[role] + 4, rgba);
  return PLAINROOT_UI_RESULT_OK;
}

}  // extern "C"
