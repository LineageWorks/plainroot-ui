#pragma once

#include <lattice/ui/ui.h>
#include <lattice/ui/theme.h>
#include <lattice/ui/content.h>

#include <span>
#include <string_view>

namespace lattice::ui {

using Result = ::lattice_ui_result_v1;
using Theme = ::lattice_ui_theme_v1;
using ThemeV2 = ::lattice_ui_theme_v2;
using ThemeV3 = ::lattice_ui_theme_v3;
using MaterialColorRole = ::lattice_ui_color_role_v3;
using Rect = ::lattice_ui_rect_v1;
using LinearItem = ::lattice_ui_linear_item_v1;
using LinkActivated = ::lattice_ui_link_activated_fn;

enum class ThemePreset : uint32_t {
  light = LATTICE_UI_THEME_LIGHT,
  dark = LATTICE_UI_THEME_DARK,
  high_contrast = LATTICE_UI_THEME_HIGH_CONTRAST,
};

enum class SpacingToken : uint32_t {
  space_0 = LATTICE_UI_SPACE_0,
  space_1 = LATTICE_UI_SPACE_1,
  space_2 = LATTICE_UI_SPACE_2,
  space_3 = LATTICE_UI_SPACE_3,
  space_4 = LATTICE_UI_SPACE_4,
  space_6 = LATTICE_UI_SPACE_6,
  space_8 = LATTICE_UI_SPACE_8,
  space_12 = LATTICE_UI_SPACE_12,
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

inline Result default_theme_v2(ThemePreset preset, ThemeV2* theme) noexcept {
  if (theme == nullptr) return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  theme->struct_size = sizeof(*theme);
  return ::lattice_ui_theme_default_v2(static_cast<uint32_t>(preset), theme);
}

inline Result default_theme_v3(ThemePreset preset, ThemeV3* theme) noexcept {
  if (theme == nullptr) return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  theme->struct_size = sizeof(*theme);
  return ::lattice_ui_theme_default_v3(static_cast<uint32_t>(preset), theme);
}

inline Result theme_spacing(const ThemeV2& theme, SpacingToken token,
                            float* value) noexcept {
  return ::lattice_ui_theme_spacing_v2(
      &theme, static_cast<uint32_t>(token), value);
}

inline Result context_spacing(::lattice_ui_context* context,
                              SpacingToken token, float* value) noexcept {
  return ::lattice_ui_context_spacing_v2(
      context, static_cast<uint32_t>(token), value);
}

inline Rect make_rect(float x, float y, float width, float height) noexcept {
  return {sizeof(Rect), x, y, width, height};
}

inline Result set_corner_radius(::lattice_ui_widget* widget,
                               float corner_radius) noexcept {
  return ::lattice_ui_widget_set_corner_radius_v1(widget, corner_radius);
}

inline Result reset_corner_radius(::lattice_ui_widget* widget) noexcept {
  return ::lattice_ui_widget_reset_corner_radius_v1(widget);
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

inline ::lattice_ui_widget* rich_text(::lattice_ui_context* context,
                                      float preferred_width = 0.0F,
                                      float flex_weight = 0.0F) noexcept {
  return ::lattice_ui_rich_text_create_v1(context, preferred_width,
                                          flex_weight);
}

inline Result append_rich_text(
    ::lattice_ui_widget* widget, std::string_view text,
    ColorRole color = ColorRole::text_primary, uint32_t decorations = 0,
    std::string_view uri = {}, LinkActivated activated = nullptr,
    void* user_data = nullptr) noexcept {
  return ::lattice_ui_rich_text_append_v1(
      widget, text.data(), static_cast<uint32_t>(text.size()),
      static_cast<uint32_t>(color), decorations,
      uri.empty() ? nullptr : uri.data(), static_cast<uint32_t>(uri.size()),
      activated, user_data);
}

}  // namespace lattice::ui
