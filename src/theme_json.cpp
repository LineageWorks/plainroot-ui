#include <plainroot/ui/theme.h>

#include "theme_json_internal.hpp"

#include <cmath>
#include <cstring>

namespace {

bool number_member(const json_t* object, const char* name, double* value) {
  if (!json_is_object(object) || value == nullptr)
    return false;
  const auto* node = json_object_get(object, name);
  if (!plainroot::ui::theme_json::is_number(node)) return false;
  *value = plainroot::ui::theme_json::number_value(node);
  return std::isfinite(*value);
}

bool number_array(const json_t* object, const char* name, double* values,
                  size_t expected_count) {
  if (!json_is_object(object) || values == nullptr)
    return false;
  const auto* array = json_object_get(object, name);
  if (!json_is_array(array) || json_array_size(array) != expected_count)
    return false;
  for (size_t index = 0; index < expected_count; ++index) {
    const auto* component = json_array_get(array, index);
    if (!plainroot::ui::theme_json::is_number(component)) return false;
    values[index] = plainroot::ui::theme_json::number_value(component);
    if (!std::isfinite(values[index])) return false;
  }
  return true;
}

}  // namespace

extern "C" plainroot_ui_result_v1 plainroot_ui_theme_parse_json_v1(
    const char* json_utf8, size_t json_length,
    plainroot_ui_theme_v3* output_theme) {
  if (json_utf8 == nullptr || json_length == 0 || output_theme == nullptr ||
      output_theme->struct_size < sizeof(*output_theme))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  json_error_t error{};
  auto document = plainroot::ui::theme_json::parse(json_utf8, json_length,
                                                   &error);
  if (!document)
    return plainroot::ui::theme_json::out_of_memory(error)
        ? PLAINROOT_UI_RESULT_OUT_OF_MEMORY
        : PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  json_t* object = plainroot::ui::theme_json::theme_object(document.get());
  if (object == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  double schema_version = 0.0;
  double font_size = 0.0;
  double line_height = 0.0;
  double spacing = 0.0;
  double control_radius = 0.0;
  double focus_width = 0.0;
  double motion_scale = 0.0;
  uint32_t reduced_motion = 0;
  double spacing_values[PLAINROOT_UI_SPACING_COUNT_V2]{};
  const bool valid =
      number_member(object, "schema_version", &schema_version) &&
      schema_version == 1.0 &&
      number_member(object, "font_size", &font_size) &&
      number_member(object, "line_height", &line_height) &&
      number_member(object, "spacing", &spacing) &&
      number_member(object, "control_radius", &control_radius) &&
      number_member(object, "focus_width", &focus_width) &&
      number_member(object, "motion_scale", &motion_scale) &&
      number_array(object, "spacing_scale", spacing_values,
                   PLAINROOT_UI_SPACING_COUNT_V2);
  if (const auto* reduced_motion_node =
          json_object_get(object, "reduced_motion");
      reduced_motion_node != nullptr) {
    if (!json_is_boolean(reduced_motion_node))
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    reduced_motion = json_is_true(reduced_motion_node) ? 1u : 0u;
  }
  if (!valid || json_object_get(object, "colors") == nullptr) {
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }

  const auto* colors = json_object_get(object, "colors");
  if (!json_is_array(colors) ||
      json_array_size(colors) != PLAINROOT_UI_COLOR_ROLE_COUNT_V3) {
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }

  plainroot_ui_theme_v3 theme{};
  theme.struct_size = sizeof(theme);
  if (plainroot_ui_theme_default_v3(PLAINROOT_UI_THEME_DARK, &theme) !=
      PLAINROOT_UI_RESULT_OK) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
  theme.base.base.font_size = static_cast<float>(font_size);
  theme.base.base.line_height = static_cast<float>(line_height);
  theme.base.base.spacing = static_cast<float>(spacing);
  theme.base.base.control_radius = static_cast<float>(control_radius);
  theme.base.base.focus_width = static_cast<float>(focus_width);
  theme.base.base.motion_scale = static_cast<float>(motion_scale);
  theme.base.base.reduced_motion = reduced_motion;
  for (size_t index = 0; index < PLAINROOT_UI_SPACING_COUNT_V2; ++index)
    theme.base.spacing[index] = static_cast<float>(spacing_values[index]);

  for (size_t role = 0; role < PLAINROOT_UI_COLOR_ROLE_COUNT_V3; ++role) {
    const auto* color = json_array_get(colors, role);
    if (!json_is_array(color) || json_array_size(color) != 4) {
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
    for (size_t component = 0; component < 4; ++component) {
      const auto* component_node = json_array_get(color, component);
      if (!plainroot::ui::theme_json::is_number(component_node))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      const double channel =
          plainroot::ui::theme_json::number_value(component_node);
      if (!std::isfinite(channel) || channel < 0.0 || channel > 1.0) {
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      }
      theme.colors[role][component] = static_cast<float>(channel);
      if (role < PLAINROOT_UI_COLOR_ROLE_COUNT)
        theme.base.base.colors[role][component] =
            static_cast<float>(channel);
    }
  }
  if (plainroot_ui_theme_validate_v3(&theme) != PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *output_theme = theme;
  return PLAINROOT_UI_RESULT_OK;
}
