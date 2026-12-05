#include <plainroot/ui/theme.h>

#include <sstream>
#include <string>

#include "test_support.hpp"

using ui_test::require;

namespace {

std::string theme_json(const char* motion_scheme, float red = 0.1F) {
  std::ostringstream json;
  json << R"({"schema_version":1,"font_size":16,"line_height":1.4,"spacing":8,"control_radius":8,"focus_width":2,"motion_scale":1,"reduced_motion":false,"spacing_scale":[0,4,8,12,16,24,32,48],"colors":[)";
  for (uint32_t role = 0; role < PLAINROOT_UI_COLOR_ROLE_COUNT_V3; ++role) {
    if (role != 0) json << ',';
    json << '[' << red << ",0.2,0.3,1]";
  }
  json << ']';
  if (motion_scheme != nullptr)
    json << ",\"motion_scheme\":\"" << motion_scheme << '\"';
  json << '}';
  return json.str();
}

bool check_spring(uint32_t scheme, uint32_t token, float stiffness,
                  float damping) {
  plainroot_ui_motion_spring_v1 spring{};
  spring.struct_size = sizeof(spring);
  return require(plainroot_ui_theme_motion_token_v1(scheme, token, &spring) ==
                     PLAINROOT_UI_RESULT_OK &&
                     ui_test::near(spring.stiffness, stiffness, 0.001F) &&
                     ui_test::near(spring.damping_ratio, damping, 0.001F),
                 "motion scheme returns the expected spring token");
}

}  // namespace

int main() {
  plainroot_ui_theme_v4 theme{};
  theme.struct_size = sizeof(theme);
  if (!require(plainroot_ui_theme_default_v4(PLAINROOT_UI_THEME_DARK, &theme) ==
                       PLAINROOT_UI_RESULT_OK &&
                   theme.motion_scheme == PLAINROOT_UI_MOTION_SCHEME_STANDARD &&
                   plainroot_ui_theme_validate_v4(&theme) ==
                       PLAINROOT_UI_RESULT_OK,
               "V4 defaults to a valid standard motion scheme"))
    return 1;

  if (!check_spring(PLAINROOT_UI_MOTION_SCHEME_STANDARD,
                    PLAINROOT_UI_MOTION_FAST_SPATIAL, 1400.0F, 0.9F) ||
      !check_spring(PLAINROOT_UI_MOTION_SCHEME_STANDARD,
                    PLAINROOT_UI_MOTION_DEFAULT_EFFECTS, 1600.0F, 1.0F) ||
      !check_spring(PLAINROOT_UI_MOTION_SCHEME_EXPRESSIVE,
                    PLAINROOT_UI_MOTION_DEFAULT_SPATIAL, 380.0F, 0.8F) ||
      !check_spring(PLAINROOT_UI_MOTION_SCHEME_EXPRESSIVE,
                    PLAINROOT_UI_MOTION_SLOW_EFFECTS, 800.0F, 1.0F))
    return 1;

  theme.motion_scheme = 99;
  if (!require(plainroot_ui_theme_validate_v4(&theme) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "unknown motion schemes are rejected"))
    return 1;

  const auto standard_json = theme_json(nullptr);
  plainroot_ui_theme_v4 parsed{};
  parsed.struct_size = sizeof(parsed);
  if (!require(plainroot_ui_theme_parse_json_v2(
                   standard_json.data(), standard_json.size(), &parsed) ==
                       PLAINROOT_UI_RESULT_OK &&
                   parsed.motion_scheme == PLAINROOT_UI_MOTION_SCHEME_STANDARD,
               "theme JSON defaults an omitted motion scheme to standard"))
    return 1;

  const auto expressive_json = theme_json("expressive");
  if (!require(plainroot_ui_theme_parse_json_v2(
                   expressive_json.data(), expressive_json.size(), &parsed) ==
                       PLAINROOT_UI_RESULT_OK &&
                   parsed.motion_scheme == PLAINROOT_UI_MOTION_SCHEME_EXPRESSIVE,
               "theme JSON parses the expressive scheme"))
    return 1;

  const auto invalid_json = theme_json("playful");
  const auto previous_scheme = parsed.motion_scheme;
  if (!require(plainroot_ui_theme_parse_json_v2(
                   invalid_json.data(), invalid_json.size(), &parsed) ==
                       PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
                   parsed.motion_scheme == previous_scheme,
               "invalid schemes reject without changing the output theme"))
    return 1;

  const auto active_snapshot = theme_json(nullptr, 0.1F);
  const auto light_snapshot = theme_json(nullptr, 0.7F);
  const auto dark_snapshot = theme_json(nullptr, 0.2F);
  const std::string bundle = "{\"ui_theme\":" + active_snapshot +
      ",\"ui_theme_light\":" + light_snapshot +
      ",\"ui_theme_dark\":" + dark_snapshot + "}";
  plainroot_ui_theme_v5 bundled{};
  bundled.struct_size = sizeof(bundled);
  if (!require(plainroot_ui_theme_parse_bundle_json_v1(
                   bundle.data(), bundle.size(),
                   PLAINROOT_UI_THEME_VARIANT_FOLLOW_ACTIVE, &bundled) ==
                       PLAINROOT_UI_RESULT_OK &&
                   ui_test::near(
                       bundled.base.base.colors[PLAINROOT_UI_COLOR_PRIMARY_V3][0],
                       0.1F, 0.001F),
               "bundle parser selects the active snapshot"))
    return 1;
  if (!require(plainroot_ui_theme_parse_bundle_json_v1(
                   bundle.data(), bundle.size(),
                   PLAINROOT_UI_THEME_VARIANT_LIGHT, &bundled) ==
                       PLAINROOT_UI_RESULT_OK &&
                   ui_test::near(
                       bundled.base.base.colors[PLAINROOT_UI_COLOR_PRIMARY_V3][0],
                       0.7F, 0.001F) &&
                   plainroot_ui_theme_parse_bundle_json_v1(
                       bundle.data(), bundle.size(),
                       PLAINROOT_UI_THEME_VARIANT_DARK, &bundled) ==
                       PLAINROOT_UI_RESULT_OK &&
                   ui_test::near(
                       bundled.base.base.colors[PLAINROOT_UI_COLOR_PRIMARY_V3][0],
                       0.2F, 0.001F),
               "bundle parser selects explicit light and dark snapshots"))
    return 1;
  const float previous_primary =
      bundled.base.base.colors[PLAINROOT_UI_COLOR_PRIMARY_V3][0];
  const std::string incomplete_bundle =
      "{\"ui_theme\":" + active_snapshot + "}";
  if (!require(plainroot_ui_theme_parse_bundle_json_v1(
                   incomplete_bundle.data(), incomplete_bundle.size(),
                   PLAINROOT_UI_THEME_VARIANT_LIGHT, &bundled) ==
                       PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
                   ui_test::near(
                       bundled.base.base.colors[PLAINROOT_UI_COLOR_PRIMARY_V3][0],
                       previous_primary, 0.001F) &&
                   plainroot_ui_theme_parse_bundle_json_v1(
                       bundle.data(), bundle.size(), 99, &bundled) ==
                       PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "missing variants and unknown IDs reject without mutation"))
    return 1;

  const std::string attached_bundle = bundle.substr(0, bundle.size() - 1) +
      ",\"ui_targets\":{\"org.plainroot.clock\":{\"ui_theme\":" + light_snapshot +
      ",\"ui_theme_dark\":" + active_snapshot + "}}}";
  if (!require(plainroot_ui_theme_parse_target_bundle_json_v1(
                   attached_bundle.data(), attached_bundle.size(), "org.plainroot.clock",
                   PLAINROOT_UI_THEME_VARIANT_DARK, &bundled) == PLAINROOT_UI_RESULT_OK &&
                   ui_test::near(
                       bundled.base.base.colors[PLAINROOT_UI_COLOR_PRIMARY_V3][0], 0.1F, 0.001F) &&
                   plainroot_ui_theme_parse_target_bundle_json_v1(
                       attached_bundle.data(), attached_bundle.size(), "org.plainroot.other",
                       PLAINROOT_UI_THEME_VARIANT_DARK, &bundled) == PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
                   ui_test::near(
                       bundled.base.base.colors[PLAINROOT_UI_COLOR_PRIMARY_V3][0], 0.1F, 0.001F),
               "attached palettes select a target and variant without changing the base snapshot"))
    return 1;

  plainroot_ui_motion_spring_v1 invalid_spring{};
  invalid_spring.struct_size = sizeof(invalid_spring);
  return require(plainroot_ui_theme_motion_token_v1(
                     PLAINROOT_UI_MOTION_SCHEME_STANDARD, 0, &invalid_spring) ==
                     PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
                 "unknown motion tokens are rejected")
             ? 0
             : 1;
}
