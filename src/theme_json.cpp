#include <plainroot/ui/theme.h>

#include <json-glib/json-glib.h>

#include <cmath>
#include <cstring>
#include <limits>

namespace {

bool numeric_node(JsonNode* node) {
  if (node == nullptr || !JSON_NODE_HOLDS_VALUE(node)) return false;
  const auto type = json_node_get_value_type(node);
  return g_type_is_a(type, G_TYPE_DOUBLE) ||
         g_type_is_a(type, G_TYPE_INT64) ||
         g_type_is_a(type, G_TYPE_INT);
}

double numeric_value(JsonNode* node) {
  const auto type = json_node_get_value_type(node);
  if (g_type_is_a(type, G_TYPE_DOUBLE)) return json_node_get_double(node);
  return static_cast<double>(json_node_get_int(node));
}

bool number_member(JsonObject* object, const char* name, double* value) {
  if (object == nullptr || value == nullptr ||
      !json_object_has_member(object, name))
    return false;
  auto* node = json_object_get_member(object, name);
  if (!numeric_node(node)) return false;
  *value = numeric_value(node);
  return std::isfinite(*value);
}

bool number_array(JsonObject* object, const char* name, double* values,
                  guint expected_count) {
  if (object == nullptr || values == nullptr ||
      !json_object_has_member(object, name))
    return false;
  auto* node = json_object_get_member(object, name);
  if (!JSON_NODE_HOLDS_ARRAY(node)) return false;
  JsonArray* array = json_node_get_array(node);
  if (json_array_get_length(array) != expected_count) return false;
  for (guint index = 0; index < expected_count; ++index) {
    auto* component = json_array_get_element(array, index);
    if (!numeric_node(component)) return false;
    values[index] = numeric_value(component);
    if (!std::isfinite(values[index])) return false;
  }
  return true;
}

}  // namespace

extern "C" plainroot_ui_result_v1 plainroot_ui_theme_parse_json_v1(
    const char* json_utf8, size_t json_length,
    plainroot_ui_theme_v3* output_theme) {
  if (json_utf8 == nullptr || json_length == 0 || output_theme == nullptr ||
      output_theme->struct_size < sizeof(*output_theme) ||
      json_length > static_cast<size_t>(std::numeric_limits<gssize>::max()))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  GError* error = nullptr;
  JsonParser* parser = json_parser_new();
  if (parser == nullptr) return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  const gboolean loaded = json_parser_load_from_data(
      parser, json_utf8, static_cast<gssize>(json_length), &error);
  if (!loaded) {
    if (error != nullptr) g_error_free(error);
    g_object_unref(parser);
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }

  auto* root = json_parser_get_root(parser);
  if (!JSON_NODE_HOLDS_OBJECT(root)) {
    g_object_unref(parser);
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }
  JsonObject* object = json_node_get_object(root);
  if (json_object_has_member(object, "ui_theme")) {
    auto* snapshot = json_object_get_member(object, "ui_theme");
    if (!JSON_NODE_HOLDS_OBJECT(snapshot)) {
      g_object_unref(parser);
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
    object = json_node_get_object(snapshot);
  }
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
  if (json_object_has_member(object, "reduced_motion")) {
    auto* reduced_motion_node = json_object_get_member(object, "reduced_motion");
    if (!JSON_NODE_HOLDS_VALUE(reduced_motion_node) ||
        json_node_get_value_type(reduced_motion_node) != G_TYPE_BOOLEAN) {
      g_object_unref(parser);
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
    reduced_motion = json_node_get_boolean(reduced_motion_node) ? 1u : 0u;
  }
  if (!valid || !json_object_has_member(object, "colors")) {
    g_object_unref(parser);
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }

  auto* colors_node = json_object_get_member(object, "colors");
  if (!JSON_NODE_HOLDS_ARRAY(colors_node)) {
    g_object_unref(parser);
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }
  JsonArray* colors = json_node_get_array(colors_node);
  if (json_array_get_length(colors) != PLAINROOT_UI_COLOR_ROLE_COUNT_V3) {
    g_object_unref(parser);
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }

  plainroot_ui_theme_v3 theme{};
  theme.struct_size = sizeof(theme);
  if (plainroot_ui_theme_default_v3(PLAINROOT_UI_THEME_DARK, &theme) !=
      PLAINROOT_UI_RESULT_OK) {
    g_object_unref(parser);
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
  theme.base.base.font_size = static_cast<float>(font_size);
  theme.base.base.line_height = static_cast<float>(line_height);
  theme.base.base.spacing = static_cast<float>(spacing);
  theme.base.base.control_radius = static_cast<float>(control_radius);
  theme.base.base.focus_width = static_cast<float>(focus_width);
  theme.base.base.motion_scale = static_cast<float>(motion_scale);
  theme.base.base.reduced_motion = reduced_motion;
  for (guint index = 0; index < PLAINROOT_UI_SPACING_COUNT_V2; ++index)
    theme.base.spacing[index] = static_cast<float>(spacing_values[index]);

  for (guint role = 0; role < PLAINROOT_UI_COLOR_ROLE_COUNT_V3; ++role) {
    auto* color_node = json_array_get_element(colors, role);
    if (!JSON_NODE_HOLDS_ARRAY(color_node)) {
      g_object_unref(parser);
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
    JsonArray* color = json_node_get_array(color_node);
    if (json_array_get_length(color) != 4) {
      g_object_unref(parser);
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
    for (guint component = 0; component < 4; ++component) {
      auto* component_node = json_array_get_element(color, component);
      if (!numeric_node(component_node)) {
        g_object_unref(parser);
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      }
      const double channel = numeric_value(component_node);
      if (!std::isfinite(channel) || channel < 0.0 || channel > 1.0) {
        g_object_unref(parser);
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      }
      theme.colors[role][component] = static_cast<float>(channel);
      if (role < PLAINROOT_UI_COLOR_ROLE_COUNT)
        theme.base.base.colors[role][component] =
            static_cast<float>(channel);
    }
  }
  g_object_unref(parser);
  if (plainroot_ui_theme_validate_v3(&theme) != PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *output_theme = theme;
  return PLAINROOT_UI_RESULT_OK;
}
