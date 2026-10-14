#include <plainroot/ui/theme.h>

#include <json-glib/json-glib.h>

#include <cstring>

namespace {

struct SpringValue {
  float stiffness;
  float damping_ratio;
};

constexpr SpringValue kStandard[6]{{1400.0F, 0.9F}, {700.0F, 0.9F},
                                   {300.0F, 0.9F}, {3800.0F, 1.0F},
                                   {1600.0F, 1.0F}, {800.0F, 1.0F}};
constexpr SpringValue kExpressive[6]{{800.0F, 0.6F}, {380.0F, 0.8F},
                                     {200.0F, 0.8F}, {3800.0F, 1.0F},
                                     {1600.0F, 1.0F}, {800.0F, 1.0F}};

bool valid_scheme(uint32_t scheme) {
  return scheme == PLAINROOT_UI_MOTION_SCHEME_STANDARD ||
         scheme == PLAINROOT_UI_MOTION_SCHEME_EXPRESSIVE;
}

}  // namespace

extern "C" {

plainroot_ui_result_v1 plainroot_ui_theme_default_v4(
    uint32_t preset, plainroot_ui_theme_v4* theme) {
  if (theme == nullptr || theme->struct_size < sizeof(*theme))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot_ui_theme_v4 value{};
  value.struct_size = sizeof(value);
  value.base.struct_size = sizeof(value.base);
  const auto result = plainroot_ui_theme_default_v3(preset, &value.base);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  value.motion_scheme = PLAINROOT_UI_MOTION_SCHEME_STANDARD;
  *theme = value;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_theme_validate_v4(
    const plainroot_ui_theme_v4* theme) {
  if (theme == nullptr || theme->struct_size < sizeof(*theme) ||
      !valid_scheme(theme->motion_scheme) ||
      plainroot_ui_theme_validate_v3(&theme->base) !=
          PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_theme_motion_token_v1(
    uint32_t scheme, uint32_t token,
    plainroot_ui_motion_spring_v1* spring) {
  if (!valid_scheme(scheme) || token < PLAINROOT_UI_MOTION_FAST_SPATIAL ||
      token > PLAINROOT_UI_MOTION_SLOW_EFFECTS || spring == nullptr ||
      spring->struct_size < sizeof(*spring))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const auto& value = (scheme == PLAINROOT_UI_MOTION_SCHEME_STANDARD
                           ? kStandard
                           : kExpressive)[token - 1];
  plainroot_ui_motion_spring_v1 result{};
  result.struct_size = sizeof(result);
  result.stiffness = value.stiffness;
  result.damping_ratio = value.damping_ratio;
  *spring = result;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_theme_parse_json_v2(
    const char* json_utf8, size_t json_length, plainroot_ui_theme_v4* theme) {
  if (theme == nullptr || theme->struct_size < sizeof(*theme))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  plainroot_ui_theme_v3 base{};
  base.struct_size = sizeof(base);
  const auto parse_result =
      plainroot_ui_theme_parse_json_v1(json_utf8, json_length, &base);
  if (parse_result != PLAINROOT_UI_RESULT_OK) return parse_result;

  JsonParser* parser = json_parser_new();
  if (parser == nullptr) return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  GError* error = nullptr;
  if (!json_parser_load_from_data(parser, json_utf8,
                                  static_cast<gssize>(json_length), &error)) {
    if (error != nullptr) g_error_free(error);
    g_object_unref(parser);
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }

  auto* root = json_parser_get_root(parser);
  if (!JSON_NODE_HOLDS_OBJECT(root)) {
    g_object_unref(parser);
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }
  auto* object = json_node_get_object(root);
  if (json_object_has_member(object, "ui_theme")) {
    auto* snapshot = json_object_get_member(object, "ui_theme");
    if (!JSON_NODE_HOLDS_OBJECT(snapshot)) {
      g_object_unref(parser);
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
    object = json_node_get_object(snapshot);
  }

  uint32_t scheme = PLAINROOT_UI_MOTION_SCHEME_STANDARD;
  if (json_object_has_member(object, "motion_scheme")) {
    auto* node = json_object_get_member(object, "motion_scheme");
    if (!JSON_NODE_HOLDS_VALUE(node) ||
        json_node_get_value_type(node) != G_TYPE_STRING) {
      g_object_unref(parser);
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
    const char* name = json_node_get_string(node);
    if (name == nullptr) {
      g_object_unref(parser);
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
    if (std::strcmp(name, "standard") == 0) {
      scheme = PLAINROOT_UI_MOTION_SCHEME_STANDARD;
    } else if (std::strcmp(name, "expressive") == 0) {
      scheme = PLAINROOT_UI_MOTION_SCHEME_EXPRESSIVE;
    } else {
      g_object_unref(parser);
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
  }
  g_object_unref(parser);

  plainroot_ui_theme_v4 result{};
  result.struct_size = sizeof(result);
  result.base = base;
  result.motion_scheme = scheme;
  *theme = result;
  return PLAINROOT_UI_RESULT_OK;
}

}  // extern "C"
