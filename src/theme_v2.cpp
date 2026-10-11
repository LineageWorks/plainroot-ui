#include <plainroot/ui/theme.h>

#include <cmath>

namespace {

constexpr float kDefaultSpacing[PLAINROOT_UI_SPACING_COUNT_V2] = {
    0.0F, 4.0F, 8.0F, 12.0F, 16.0F, 24.0F, 32.0F, 48.0F};

}  // namespace

extern "C" {

plainroot_ui_result_v1 plainroot_ui_theme_default_v2(
    uint32_t preset, plainroot_ui_theme_v2* theme) {
  if (theme == nullptr || theme->struct_size < sizeof(*theme))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  plainroot_ui_theme_v2 value{};
  value.struct_size = sizeof(value);
  value.base.struct_size = sizeof(value.base);
  const auto result = plainroot_ui_theme_default_v1(preset, &value.base);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  for (uint32_t index = 0; index < PLAINROOT_UI_SPACING_COUNT_V2; ++index)
    value.spacing[index] = kDefaultSpacing[index];
  *theme = value;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_theme_validate_v2(
    const plainroot_ui_theme_v2* theme) {
  if (theme == nullptr || theme->struct_size < sizeof(*theme) ||
      plainroot_ui_theme_validate_v1(&theme->base) != PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  if (!std::isfinite(theme->spacing[PLAINROOT_UI_SPACE_0]) ||
      theme->spacing[PLAINROOT_UI_SPACE_0] != 0.0F)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  float previous = 0.0F;
  for (const float value : theme->spacing) {
    if (!std::isfinite(value) || value < previous || value > 1024.0F)
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    previous = value;
  }
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_theme_spacing_v2(
    const plainroot_ui_theme_v2* theme, uint32_t token, float* value) {
  if (plainroot_ui_theme_validate_v2(theme) != PLAINROOT_UI_RESULT_OK ||
      token >= PLAINROOT_UI_SPACING_COUNT_V2 || value == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *value = theme->spacing[token];
  return PLAINROOT_UI_RESULT_OK;
}

}  // extern "C"
