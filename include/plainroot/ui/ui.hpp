/**
 * @file
 * @brief C++ composition and lifetime helpers for Plainroot UI contexts and widgets.
 */

#pragma once

#include <plainroot/ui/ui.h>
#include <plainroot/ui/theme.h>
#include <plainroot/ui/content.h>

#include <span>
#include <string_view>

namespace plainroot::ui {

using Result = ::plainroot_ui_result_v1;
using Theme = ::plainroot_ui_theme_v1;
using ThemeV2 = ::plainroot_ui_theme_v2;
using ThemeV3 = ::plainroot_ui_theme_v3;
using ThemeV4 = ::plainroot_ui_theme_v4;
using ThemeV5 = ::plainroot_ui_theme_v5;
using MotionSpring = ::plainroot_ui_motion_spring_v1;
using MaterialColorRole = ::plainroot_ui_color_role_v3;
using StatusColorRole = ::plainroot_ui_status_color_role_v5;
using Rect = ::plainroot_ui_rect_v1;
using LinearItem = ::plainroot_ui_linear_item_v1;
using LinkActivated = ::plainroot_ui_link_activated_fn;

enum class ThemePreset : uint32_t {
  light = PLAINROOT_UI_THEME_LIGHT,
  dark = PLAINROOT_UI_THEME_DARK,
  high_contrast = PLAINROOT_UI_THEME_HIGH_CONTRAST,
};

enum class SpacingToken : uint32_t {
  space_0 = PLAINROOT_UI_SPACE_0,
  space_1 = PLAINROOT_UI_SPACE_1,
  space_2 = PLAINROOT_UI_SPACE_2,
  space_3 = PLAINROOT_UI_SPACE_3,
  space_4 = PLAINROOT_UI_SPACE_4,
  space_6 = PLAINROOT_UI_SPACE_6,
  space_8 = PLAINROOT_UI_SPACE_8,
  space_12 = PLAINROOT_UI_SPACE_12,
};

enum class ColorRole : uint32_t {
  canvas = PLAINROOT_UI_COLOR_CANVAS,
  surface = PLAINROOT_UI_COLOR_SURFACE,
  surface_variant = PLAINROOT_UI_COLOR_SURFACE_VARIANT,
  text_primary = PLAINROOT_UI_COLOR_TEXT_PRIMARY,
  text_secondary = PLAINROOT_UI_COLOR_TEXT_SECONDARY,
  accent = PLAINROOT_UI_COLOR_ACCENT,
  on_accent = PLAINROOT_UI_COLOR_ON_ACCENT,
  focus = PLAINROOT_UI_COLOR_FOCUS,
  danger = PLAINROOT_UI_COLOR_DANGER,
  on_danger = PLAINROOT_UI_COLOR_ON_ERROR_V3,
  danger_container = PLAINROOT_UI_COLOR_ERROR_CONTAINER_V3,
  on_danger_container = PLAINROOT_UI_COLOR_ON_ERROR_CONTAINER_V3,
  success = PLAINROOT_UI_COLOR_SUCCESS_V5,
  on_success = PLAINROOT_UI_COLOR_ON_SUCCESS_V5,
  success_container = PLAINROOT_UI_COLOR_SUCCESS_CONTAINER_V5,
  on_success_container = PLAINROOT_UI_COLOR_ON_SUCCESS_CONTAINER_V5,
  warning = PLAINROOT_UI_COLOR_WARNING_V5,
  on_warning = PLAINROOT_UI_COLOR_ON_WARNING_V5,
  warning_container = PLAINROOT_UI_COLOR_WARNING_CONTAINER_V5,
  on_warning_container = PLAINROOT_UI_COLOR_ON_WARNING_CONTAINER_V5,
  info = PLAINROOT_UI_COLOR_INFO_V5,
  on_info = PLAINROOT_UI_COLOR_ON_INFO_V5,
  info_container = PLAINROOT_UI_COLOR_INFO_CONTAINER_V5,
  on_info_container = PLAINROOT_UI_COLOR_ON_INFO_CONTAINER_V5,
};

enum class Axis : uint32_t {
  horizontal = PLAINROOT_UI_AXIS_HORIZONTAL,
  vertical = PLAINROOT_UI_AXIS_VERTICAL,
};

inline Result default_theme(ThemePreset preset, Theme* theme) noexcept {
  if (theme == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  theme->struct_size = sizeof(*theme);
  return ::plainroot_ui_theme_default_v1(static_cast<uint32_t>(preset), theme);
}

inline Result default_theme_v2(ThemePreset preset, ThemeV2* theme) noexcept {
  if (theme == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  theme->struct_size = sizeof(*theme);
  return ::plainroot_ui_theme_default_v2(static_cast<uint32_t>(preset), theme);
}

inline Result default_theme_v3(ThemePreset preset, ThemeV3* theme) noexcept {
  if (theme == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  theme->struct_size = sizeof(*theme);
  return ::plainroot_ui_theme_default_v3(static_cast<uint32_t>(preset), theme);
}

inline Result default_theme_v4(ThemePreset preset, ThemeV4* theme) noexcept {
  if (theme == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  theme->struct_size = sizeof(*theme);
  return ::plainroot_ui_theme_default_v4(static_cast<uint32_t>(preset), theme);
}

inline Result default_theme_v5(ThemePreset preset, ThemeV5* theme) noexcept {
  if (theme == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  theme->struct_size = sizeof(*theme);
  return ::plainroot_ui_theme_default_v5(static_cast<uint32_t>(preset), theme);
}

inline Result theme_spacing(const ThemeV2& theme, SpacingToken token,
                            float* value) noexcept {
  return ::plainroot_ui_theme_spacing_v2(
      &theme, static_cast<uint32_t>(token), value);
}

inline Result context_spacing(::plainroot_ui_context* context,
                              SpacingToken token, float* value) noexcept {
  return ::plainroot_ui_context_spacing_v2(
      context, static_cast<uint32_t>(token), value);
}

inline Rect make_rect(float x, float y, float width, float height) noexcept {
  return {sizeof(Rect), x, y, width, height};
}

inline Result set_corner_radius(::plainroot_ui_widget* widget,
                               float corner_radius) noexcept {
  return ::plainroot_ui_widget_set_corner_radius_v1(widget, corner_radius);
}

inline Result reset_corner_radius(::plainroot_ui_widget* widget) noexcept {
  return ::plainroot_ui_widget_reset_corner_radius_v1(widget);
}

inline LinearItem make_linear_item(float minimum_size, float preferred_size,
                                   float flex_weight = 0.0F) noexcept {
  return {sizeof(LinearItem), minimum_size, preferred_size, flex_weight};
}

inline Result layout_linear(Axis axis, float spacing, const Rect& bounds,
                            std::span<const LinearItem> items,
                            std::span<Rect> outputs) noexcept {
  if (items.size() != outputs.size())
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return ::plainroot_ui_layout_linear_v1(
      static_cast<uint32_t>(axis), spacing, &bounds, items.data(), items.size(),
      outputs.data());
}

inline Result emit_surface(const Theme& theme, ColorRole role,
                           const Rect& bounds, float corner_radius,
                           plainroot_render_command_list* commands) noexcept {
  return ::plainroot_ui_emit_surface_v1(
      &theme, static_cast<uint32_t>(role), &bounds, corner_radius, commands);
}

inline ::plainroot_ui_widget* rich_text(::plainroot_ui_context* context,
                                      float preferred_width = 0.0F,
                                      float flex_weight = 0.0F) noexcept {
  return ::plainroot_ui_rich_text_create_v1(context, preferred_width,
                                          flex_weight);
}

inline Result append_rich_text(
    ::plainroot_ui_widget* widget, std::string_view text,
    ColorRole color = ColorRole::text_primary, uint32_t decorations = 0,
    std::string_view uri = {}, LinkActivated activated = nullptr,
    void* user_data = nullptr) noexcept {
  return ::plainroot_ui_rich_text_append_v1(
      widget, text.data(), static_cast<uint32_t>(text.size()),
      static_cast<uint32_t>(color), decorations,
      uri.empty() ? nullptr : uri.data(), static_cast<uint32_t>(uri.size()),
      activated, user_data);
}

}  // namespace plainroot::ui
