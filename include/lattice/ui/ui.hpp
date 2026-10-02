#pragma once

#include <lattice/ui/ui.h>

#include <span>

namespace lattice::ui {

using Result = ::lattice_ui_result_v1;
using Theme = ::lattice_ui_theme_v1;
using Rect = ::lattice_ui_rect_v1;
using LinearItem = ::lattice_ui_linear_item_v1;

enum class ThemePreset : uint32_t {
  light = LATTICE_UI_THEME_LIGHT,
  dark = LATTICE_UI_THEME_DARK,
  high_contrast = LATTICE_UI_THEME_HIGH_CONTRAST,
};

enum class ColorRole : uint32_t {
  canvas = LATTICE_UI_COLOR_CANVAS,
  surface = LATTICE_UI_COLOR_SURFACE,
  surface_variant = LATTICE_UI_COLOR_SURFACE_VARIANT,
  text_primary = LATTICE_UI_COLOR_TEXT_PRIMARY,
  text_secondary = LATTICE_UI_COLOR_TEXT_SECONDARY,
  accent = LATTICE_UI_COLOR_ACCENT,
  on_accent = LATTICE_UI_COLOR_ON_ACCENT,
  focus = LATTICE_UI_COLOR_FOCUS,
  danger = LATTICE_UI_COLOR_DANGER,
};

enum class Axis : uint32_t {
  horizontal = LATTICE_UI_AXIS_HORIZONTAL,
  vertical = LATTICE_UI_AXIS_VERTICAL,
};

inline Result default_theme(ThemePreset preset, Theme* theme) noexcept {
  if (theme == nullptr) return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  theme->struct_size = sizeof(*theme);
  return ::lattice_ui_theme_default_v1(static_cast<uint32_t>(preset), theme);
}

inline Rect make_rect(float x, float y, float width, float height) noexcept {
  return {sizeof(Rect), x, y, width, height};
}

inline LinearItem make_linear_item(float minimum_size, float preferred_size,
                                   float flex_weight = 0.0F) noexcept {
  return {sizeof(LinearItem), minimum_size, preferred_size, flex_weight};
}

inline Result layout_linear(Axis axis, float spacing, const Rect& bounds,
                            std::span<const LinearItem> items,
                            std::span<Rect> outputs) noexcept {
  if (items.size() != outputs.size())
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  return ::lattice_ui_layout_linear_v1(
      static_cast<uint32_t>(axis), spacing, &bounds, items.data(), items.size(),
      outputs.data());
}

inline Result emit_surface(const Theme& theme, ColorRole role,
                           const Rect& bounds, float corner_radius,
                           lattice_render_command_list* commands) noexcept {
  return ::lattice_ui_emit_surface_v1(
      &theme, static_cast<uint32_t>(role), &bounds, corner_radius, commands);
}

}  // namespace lattice::ui
