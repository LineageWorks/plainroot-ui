#include <plainroot/ui/theme.h>

#include "theme_json_internal.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace {

using Rgba = std::array<float, 4>;
using StatusPalette =
    std::array<Rgba, PLAINROOT_UI_STATUS_COLOR_ROLE_COUNT_V5>;

constexpr StatusPalette kLightStatusColors{{
    {0.08F, 0.40F, 0.18F, 1.0F},  // success
    {1.0F, 1.0F, 1.0F, 1.0F},     // on success
    {0.80F, 0.94F, 0.83F, 1.0F},  // success container
    {0.02F, 0.14F, 0.06F, 1.0F},  // on success container
    {0.43F, 0.29F, 0.02F, 1.0F},  // warning
    {1.0F, 1.0F, 1.0F, 1.0F},     // on warning
    {0.97F, 0.89F, 0.66F, 1.0F},  // warning container
    {0.18F, 0.12F, 0.0F, 1.0F},   // on warning container
    {0.0F, 0.32F, 0.55F, 1.0F},   // info
    {1.0F, 1.0F, 1.0F, 1.0F},     // on info
    {0.79F, 0.90F, 1.0F, 1.0F},   // info container
    {0.0F, 0.10F, 0.19F, 1.0F},   // on info container
}};

constexpr StatusPalette kDarkStatusColors{{
    {0.51F, 0.85F, 0.60F, 1.0F},  // success
    {0.02F, 0.15F, 0.07F, 1.0F},  // on success
    {0.02F, 0.32F, 0.16F, 1.0F},  // success container
    {0.76F, 0.96F, 0.78F, 1.0F},  // on success container
    {0.96F, 0.77F, 0.37F, 1.0F},  // warning
    {0.24F, 0.16F, 0.0F, 1.0F},   // on warning
    {0.36F, 0.25F, 0.0F, 1.0F},   // warning container
    {1.0F, 0.89F, 0.62F, 1.0F},   // on warning container
    {0.57F, 0.79F, 1.0F, 1.0F},   // info
    {0.0F, 0.16F, 0.29F, 1.0F},   // on info
    {0.0F, 0.29F, 0.47F, 1.0F},   // info container
    {0.82F, 0.91F, 1.0F, 1.0F},   // on info container
}};

constexpr StatusPalette kHighContrastStatusColors{{
    {0.72F, 1.0F, 0.78F, 1.0F},   // success
    {0.0F, 0.08F, 0.0F, 1.0F},    // on success
    {0.0F, 0.22F, 0.04F, 1.0F},   // success container
    {0.88F, 1.0F, 0.90F, 1.0F},   // on success container
    {1.0F, 0.91F, 0.24F, 1.0F},   // warning
    {0.10F, 0.06F, 0.0F, 1.0F},   // on warning
    {0.25F, 0.16F, 0.0F, 1.0F},   // warning container
    {1.0F, 0.96F, 0.72F, 1.0F},   // on warning container
    {0.66F, 0.87F, 1.0F, 1.0F},   // info
    {0.0F, 0.06F, 0.12F, 1.0F},   // on info
    {0.0F, 0.18F, 0.32F, 1.0F},   // info container
    {0.86F, 0.94F, 1.0F, 1.0F},   // on info container
}};

bool parse_status_colors(json_t* object,
                         float colors[PLAINROOT_UI_STATUS_COLOR_ROLE_COUNT_V5][4]) {
  if (!json_is_object(object) || colors == nullptr)
    return true;
  auto* array = json_object_get(object, "status_colors");
  if (array == nullptr) return true;
  if (!json_is_array(array) || json_array_size(array) !=
      PLAINROOT_UI_STATUS_COLOR_ROLE_COUNT_V5)
    return false;
  for (size_t role = 0; role < PLAINROOT_UI_STATUS_COLOR_ROLE_COUNT_V5; ++role) {
    auto* color = json_array_get(array, role);
    if (!json_is_array(color) || json_array_size(color) != 4) return false;
    for (size_t channel = 0; channel < 4; ++channel) {
      auto* component = json_array_get(color, channel);
      if (!plainroot::ui::theme_json::is_number(component)) return false;
      const double value =
          plainroot::ui::theme_json::number_value(component);
      if (!std::isfinite(value) || value < 0.0 || value > 1.0) return false;
      colors[role][channel] = static_cast<float>(value);
    }
  }
  return true;
}

}  // namespace

extern "C" {

plainroot_ui_result_v1 plainroot_ui_theme_default_v5(
    uint32_t preset, plainroot_ui_theme_v5* theme) {
  if (theme == nullptr || theme->struct_size < sizeof(*theme))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot_ui_theme_v5 value{};
  value.struct_size = sizeof(value);
  value.base.struct_size = sizeof(value.base);
  const auto result = plainroot_ui_theme_default_v4(preset, &value.base);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  const auto& status_colors = preset == PLAINROOT_UI_THEME_LIGHT
      ? kLightStatusColors
      : preset == PLAINROOT_UI_THEME_HIGH_CONTRAST
          ? kHighContrastStatusColors : kDarkStatusColors;
  for (std::size_t role = 0; role < status_colors.size(); ++role)
    std::copy(status_colors[role].begin(), status_colors[role].end(),
              value.status_colors[role]);
  *theme = value;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_theme_validate_v5(
    const plainroot_ui_theme_v5* theme) {
  if (theme == nullptr || theme->struct_size < sizeof(*theme) ||
      plainroot_ui_theme_validate_v4(&theme->base) !=
          PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  for (const auto& color : theme->status_colors) {
    for (const float component : color) {
      if (!std::isfinite(component) || component < 0.0F || component > 1.0F)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
  }
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_theme_color_v5(
    const plainroot_ui_theme_v5* theme, uint32_t role, float rgba[4]) {
  if (plainroot_ui_theme_validate_v5(theme) != PLAINROOT_UI_RESULT_OK ||
      role >= PLAINROOT_UI_COLOR_ROLE_COUNT_V5 || rgba == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (role < PLAINROOT_UI_COLOR_ROLE_COUNT_V3) {
    return plainroot_ui_theme_color_v3(&theme->base.base, role, rgba);
  }
  const auto& color = theme->status_colors[role -
                                            PLAINROOT_UI_COLOR_ROLE_COUNT_V3];
  std::copy_n(color, 4, rgba);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_theme_parse_json_v3(
    const char* json_utf8, size_t json_length, plainroot_ui_theme_v5* theme) {
  if (json_utf8 == nullptr || json_length == 0 || theme == nullptr ||
      theme->struct_size < sizeof(*theme))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  plainroot_ui_theme_v4 base{};
  base.struct_size = sizeof(base);
  if (plainroot_ui_theme_parse_json_v2(json_utf8, json_length, &base) !=
      PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  const auto& surface =
      base.base.colors[PLAINROOT_UI_COLOR_SURFACE_V3];
  const float brightness = (surface[0] + surface[1] + surface[2]) / 3.0F;
  plainroot_ui_theme_v5 value{};
  value.struct_size = sizeof(value);
  const uint32_t preset = brightness < 0.5F ? PLAINROOT_UI_THEME_DARK
                                             : PLAINROOT_UI_THEME_LIGHT;
  if (plainroot_ui_theme_default_v5(preset, &value) !=
      PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  value.base = base;

  json_error_t error{};
  auto document = plainroot::ui::theme_json::parse(json_utf8, json_length,
                                                   &error);
  if (!document)
    return plainroot::ui::theme_json::out_of_memory(error)
        ? PLAINROOT_UI_RESULT_OUT_OF_MEMORY
        : PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool valid = parse_status_colors(
      plainroot::ui::theme_json::theme_object(document.get()),
      value.status_colors);
  if (!valid || plainroot_ui_theme_validate_v5(&value) !=
                    PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *theme = value;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_theme_parse_bundle_json_v1(
    const char* json_utf8, size_t json_length, uint32_t variant,
    plainroot_ui_theme_v5* theme) {
  if (json_utf8 == nullptr || json_length == 0 || theme == nullptr ||
      theme->struct_size < sizeof(*theme) ||
      variant > PLAINROOT_UI_THEME_VARIANT_DARK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (variant == PLAINROOT_UI_THEME_VARIANT_FOLLOW_ACTIVE)
    return plainroot_ui_theme_parse_json_v3(json_utf8, json_length, theme);

  json_error_t error{};
  auto document = plainroot::ui::theme_json::parse(json_utf8, json_length,
                                                   &error);
  if (!document)
    return plainroot::ui::theme_json::out_of_memory(error)
        ? PLAINROOT_UI_RESULT_OUT_OF_MEMORY
        : PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (!json_is_object(document.get()))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const char* member = variant == PLAINROOT_UI_THEME_VARIANT_LIGHT
                           ? "ui_theme_light"
                           : "ui_theme_dark";
  const auto* selected = json_object_get(document.get(), member);
  if (!json_is_object(selected))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  char* serialized = json_dumps(selected, JSON_COMPACT);
  if (serialized == nullptr)
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  const auto result = plainroot_ui_theme_parse_json_v3(
      serialized, std::strlen(serialized), theme);
  std::free(serialized);
  return result;
}

plainroot_ui_result_v1 plainroot_ui_theme_parse_target_bundle_json_v1(
    const char* json_utf8, size_t json_length, const char* target_id,
    uint32_t variant, plainroot_ui_theme_v5* theme) {
  if (json_utf8 == nullptr || json_length == 0 || target_id == nullptr ||
      *target_id == '\0' || theme == nullptr || theme->struct_size < sizeof(*theme) ||
      variant > PLAINROOT_UI_THEME_VARIANT_DARK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  json_error_t error{};
  auto document = plainroot::ui::theme_json::parse(json_utf8, json_length, &error);
  if (!document)
    return plainroot::ui::theme_json::out_of_memory(error)
        ? PLAINROOT_UI_RESULT_OUT_OF_MEMORY
        : PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const auto* targets = json_object_get(document.get(), "ui_targets");
  const auto* target = json_object_get(targets, target_id);
  if (!json_is_object(target)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  char* serialized = json_dumps(target, JSON_COMPACT);
  if (serialized == nullptr) return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  const auto result = plainroot_ui_theme_parse_bundle_json_v1(
      serialized, std::strlen(serialized), variant, theme);
  std::free(serialized);
  return result;
}

}  // extern "C"
