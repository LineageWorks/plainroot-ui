#include <plainroot/ui/theme.h>

#include <json-glib/json-glib.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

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

bool numeric_node(JsonNode* node) {
  if (node == nullptr || !JSON_NODE_HOLDS_VALUE(node)) return false;
  const auto type = json_node_get_value_type(node);
  return g_type_is_a(type, G_TYPE_DOUBLE) ||
         g_type_is_a(type, G_TYPE_INT64) || g_type_is_a(type, G_TYPE_INT);
}

double numeric_value(JsonNode* node) {
  const auto type = json_node_get_value_type(node);
  if (g_type_is_a(type, G_TYPE_DOUBLE)) return json_node_get_double(node);
  return static_cast<double>(json_node_get_int(node));
}

JsonObject* theme_object(JsonNode* root) {
  if (!JSON_NODE_HOLDS_OBJECT(root)) return nullptr;
  auto* object = json_node_get_object(root);
  if (!json_object_has_member(object, "ui_theme")) return object;
  auto* snapshot = json_object_get_member(object, "ui_theme");
  return JSON_NODE_HOLDS_OBJECT(snapshot) ? json_node_get_object(snapshot)
                                          : nullptr;
}

bool parse_status_colors(JsonObject* object,
                         float colors[PLAINROOT_UI_STATUS_COLOR_ROLE_COUNT_V5][4]) {
  if (object == nullptr || colors == nullptr ||
      !json_object_has_member(object, "status_colors"))
    return true;
  auto* node = json_object_get_member(object, "status_colors");
  if (!JSON_NODE_HOLDS_ARRAY(node)) return false;
  auto* array = json_node_get_array(node);
  if (json_array_get_length(array) !=
      PLAINROOT_UI_STATUS_COLOR_ROLE_COUNT_V5)
    return false;
  for (guint role = 0; role < PLAINROOT_UI_STATUS_COLOR_ROLE_COUNT_V5; ++role) {
    auto* color_node = json_array_get_element(array, role);
    if (!JSON_NODE_HOLDS_ARRAY(color_node)) return false;
    auto* color = json_node_get_array(color_node);
    if (json_array_get_length(color) != 4) return false;
    for (guint channel = 0; channel < 4; ++channel) {
      auto* component = json_array_get_element(color, channel);
      if (!numeric_node(component)) return false;
      const double value = numeric_value(component);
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
      theme->struct_size < sizeof(*theme) ||
      json_length > static_cast<size_t>(std::numeric_limits<gssize>::max()))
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

  JsonParser* parser = json_parser_new();
  if (parser == nullptr) return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  GError* error = nullptr;
  if (!json_parser_load_from_data(parser, json_utf8,
                                 static_cast<gssize>(json_length), &error)) {
    if (error != nullptr) g_error_free(error);
    g_object_unref(parser);
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }
  const bool valid = parse_status_colors(
      theme_object(json_parser_get_root(parser)), value.status_colors);
  g_object_unref(parser);
  if (!valid || plainroot_ui_theme_validate_v5(&value) !=
                    PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *theme = value;
  return PLAINROOT_UI_RESULT_OK;
}

}  // extern "C"
