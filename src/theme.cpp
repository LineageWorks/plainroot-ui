#include <plainroot/ui/ui.h>

#include "geometry.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace {

using Palette = std::array<std::array<float, 4>, PLAINROOT_UI_COLOR_ROLE_COUNT>;

constexpr Palette kLightColors{{
    {{0.96F, 0.97F, 0.99F, 1.0F}},  // canvas
    {{1.0F, 1.0F, 1.0F, 1.0F}},     // surface
    {{0.91F, 0.93F, 0.96F, 1.0F}},  // surface variant
    {{0.08F, 0.10F, 0.14F, 1.0F}},  // primary text
    {{0.30F, 0.33F, 0.39F, 1.0F}},  // secondary text
    {{0.12F, 0.30F, 0.72F, 1.0F}},  // accent
    {{1.0F, 1.0F, 1.0F, 1.0F}},     // text on accent
    {{0.78F, 0.35F, 0.02F, 1.0F}},  // focus
    {{0.70F, 0.08F, 0.12F, 1.0F}}, // danger
}};

constexpr Palette kDarkColors{{
    {{0.035F, 0.045F, 0.070F, 1.0F}}, // canvas
    {{0.075F, 0.090F, 0.130F, 1.0F}}, // surface
    {{0.12F, 0.15F, 0.21F, 1.0F}},    // surface variant
    {{0.94F, 0.95F, 0.98F, 1.0F}},    // primary text
    {{0.69F, 0.73F, 0.81F, 1.0F}},    // secondary text
    {{0.43F, 0.63F, 1.0F, 1.0F}},     // accent
    {{0.035F, 0.055F, 0.10F, 1.0F}},  // text on accent
    {{1.0F, 0.78F, 0.32F, 1.0F}},     // focus
    {{1.0F, 0.40F, 0.44F, 1.0F}},     // danger
}};

constexpr Palette kHighContrastColors{{
    {{0.0F, 0.0F, 0.0F, 1.0F}},       // canvas
    {{0.0F, 0.0F, 0.0F, 1.0F}},       // surface
    {{0.12F, 0.12F, 0.12F, 1.0F}},    // surface variant
    {{1.0F, 1.0F, 1.0F, 1.0F}},       // primary text
    {{0.88F, 0.88F, 0.88F, 1.0F}},    // secondary text
    {{0.20F, 0.28F, 0.82F, 1.0F}},    // accent
    {{1.0F, 1.0F, 1.0F, 1.0F}},       // text on accent
    {{1.0F, 0.95F, 0.0F, 1.0F}},      // focus
    {{1.0F, 0.25F, 0.25F, 1.0F}},    // danger
}};

const Palette* palette_for(uint32_t preset) {
  switch (preset) {
    case PLAINROOT_UI_THEME_LIGHT:
      return &kLightColors;
    case PLAINROOT_UI_THEME_DARK:
      return &kDarkColors;
    case PLAINROOT_UI_THEME_HIGH_CONTRAST:
      return &kHighContrastColors;
    default:
      return nullptr;
  }
}

}  // namespace

extern "C" {

plainroot_ui_result_v1 plainroot_ui_theme_default_v1(
    uint32_t preset, plainroot_ui_theme_v1* theme) {
  if (theme == nullptr || theme->struct_size < sizeof(*theme))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const Palette* palette = palette_for(preset);
  if (palette == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  plainroot_ui_theme_v1 value{};
  value.struct_size = sizeof(value);
  for (size_t role = 0; role < PLAINROOT_UI_COLOR_ROLE_COUNT; ++role)
    std::copy((*palette)[role].begin(), (*palette)[role].end(),
              value.colors[role]);
  value.font_size = 16.0F;
  value.line_height = 1.4F;
  value.spacing = 8.0F;
  value.control_radius = 8.0F;
  value.focus_width = preset == PLAINROOT_UI_THEME_HIGH_CONTRAST ? 3.0F : 2.0F;
  value.motion_scale = 1.0F;
  value.reduced_motion = 0;
  *theme = value;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_theme_validate_v1(
    const plainroot_ui_theme_v1* theme) {
  if (theme == nullptr || theme->struct_size < sizeof(*theme))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  for (const auto& color : theme->colors) {
    for (const float component : color) {
      if (!std::isfinite(component) || component < 0.0F || component > 1.0F)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
  }
  if (!std::isfinite(theme->font_size) || theme->font_size <= 0.0F ||
      theme->font_size > 4096.0F || !std::isfinite(theme->line_height) ||
      theme->line_height < 1.0F || theme->line_height > 4.0F ||
      !plainroot::ui::internal::finite_nonnegative(theme->spacing) ||
      theme->spacing > 256.0F ||
      !plainroot::ui::internal::finite_nonnegative(theme->control_radius) ||
      theme->control_radius > 256.0F ||
      !plainroot::ui::internal::finite_nonnegative(theme->focus_width) ||
      theme->focus_width > 64.0F ||
      !std::isfinite(theme->motion_scale) || theme->motion_scale < 0.0F ||
      theme->motion_scale > 2.0F || theme->reduced_motion > 1U)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_theme_color_v1(
    const plainroot_ui_theme_v1* theme, uint32_t role, float rgba[4]) {
  if (plainroot_ui_theme_validate_v1(theme) != PLAINROOT_UI_RESULT_OK ||
      role >= PLAINROOT_UI_COLOR_ROLE_COUNT || rgba == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  std::copy(theme->colors[role], theme->colors[role] + 4, rgba);
  return PLAINROOT_UI_RESULT_OK;
}

}  // extern "C"
