#include "widgets_internal.hpp"

#include <cmath>
#include <new>

namespace {

constexpr uint32_t kCheckCodepoint = 0xe668;

std::string encode_utf8(uint32_t codepoint) {
  std::string result;
  result.push_back(static_cast<char>(0xe0u | (codepoint >> 12)));
  result.push_back(static_cast<char>(0x80u | ((codepoint >> 6) & 0x3fu)));
  result.push_back(static_cast<char>(0x80u | (codepoint & 0x3fu)));
  return result;
}

bool valid_chip_type(uint32_t type) {
  return type >= PLAINROOT_UI_CHIP_ASSIST &&
         type <= PLAINROOT_UI_CHIP_SUGGESTION;
}

bool is_valid_chip(const plainroot_ui_widget *chip) {
  return chip != nullptr && chip->role == PLAINROOT_UI_WIDGET_CHIP &&
         plainroot::ui::widgets::owns_widget(chip->owner, chip);
}

bool create_check_layout(plainroot_ui_context *context,
                         plainroot_ui_widget *chip) {
  const std::string check = encode_utf8(kCheckCodepoint);
  plainroot_render_text_layout_options_v1 options{};
  options.struct_size = sizeof(options);
  options.utf8 = check.data();
  options.utf8_length = static_cast<uint32_t>(check.size());
  options.font_size = 18.0F;
  options.direction = context->text_direction == PLAINROOT_UI_TEXT_RTL
                          ? PLAINROOT_RENDER_TEXT_RTL
                          : PLAINROOT_RENDER_TEXT_LTR;
  options.language =
      context->language.empty() ? nullptr : context->language.c_str();
  chip->chip_check_layout =
      plainroot_render_text_layout_create_v1(context->text_context, &options);
  if (chip->chip_check_layout == nullptr)
    return false;
  chip->chip_check_metrics.struct_size = sizeof(chip->chip_check_metrics);
  if (!plainroot_render_text_layout_metrics_v1(chip->chip_check_layout,
                                               &chip->chip_check_metrics))
    return false;
  chip->chip_check_metrics.advance_x =
      std::abs(chip->chip_check_metrics.advance_x);
  return true;
}

bool create_remove_layout(plainroot_ui_context *context,
                          plainroot_ui_widget *chip) {
  const std::string close = encode_utf8(0xe5cd);
  plainroot_render_text_layout_options_v1 options{};
  options.struct_size = sizeof(options);
  options.utf8 = close.data();
  options.utf8_length = static_cast<uint32_t>(close.size());
  options.font_size = 18.0F;
  options.direction = context->text_direction == PLAINROOT_UI_TEXT_RTL
                          ? PLAINROOT_RENDER_TEXT_RTL
                          : PLAINROOT_RENDER_TEXT_LTR;
  options.language =
      context->language.empty() ? nullptr : context->language.c_str();
  chip->chip_remove_layout =
      plainroot_render_text_layout_create_v1(context->text_context, &options);
  if (chip->chip_remove_layout == nullptr) return false;
  chip->chip_remove_metrics.struct_size = sizeof(chip->chip_remove_metrics);
  if (!plainroot_render_text_layout_metrics_v1(
          chip->chip_remove_layout, &chip->chip_remove_metrics))
    return false;
  chip->chip_remove_metrics.advance_x =
      std::abs(chip->chip_remove_metrics.advance_x);
  return true;
}

} // namespace

extern "C" plainroot_ui_widget *plainroot_ui_chip_create_v1(
    plainroot_ui_context *context, uint32_t type, const char *label_utf8,
    uint32_t label_length, uint32_t selected, float flex_weight,
    plainroot_ui_button_activated_fn activated, void *user_data) {
  return plainroot_ui_chip_create_v2(
      context, type, label_utf8, label_length, selected,
      type == PLAINROOT_UI_CHIP_FILTER, flex_weight, activated, user_data);
}

extern "C" plainroot_ui_widget *plainroot_ui_chip_create_v2(
    plainroot_ui_context *context, uint32_t type, const char *label_utf8,
    uint32_t label_length, uint32_t selected, uint32_t show_selection_indicator,
    float flex_weight, plainroot_ui_button_activated_fn activated,
    void *user_data) {
  if (context == nullptr || !valid_chip_type(type) || label_utf8 == nullptr ||
      label_length == 0 || selected > 1 || show_selection_indicator > 1 ||
      (type != PLAINROOT_UI_CHIP_FILTER && (selected != 0 || show_selection_indicator != 0)) ||
      !std::isfinite(flex_weight) || flex_weight < 0.0F)
    return nullptr;
  try {
    auto *chip = plainroot::ui::widgets::create_widget_internal(
        context, PLAINROOT_UI_WIDGET_CHIP, flex_weight);
    if (chip == nullptr)
      return nullptr;
    chip->chip_type = type;
    chip->checked = selected != 0;
    chip->callback = activated;
    chip->callback_data = user_data;
    chip->corner_radius_override = 8.0F;
    chip->label_text_scale = 14.0F / 16.0F;
    if (plainroot::ui::widgets::set_widget_text_internal(
            chip, std::string(label_utf8, label_length)) !=
        PLAINROOT_UI_RESULT_OK)
      return nullptr;
    if (show_selection_indicator && !create_check_layout(context, chip))
      return nullptr;
    return chip;
  } catch (...) {
    return nullptr;
  }
}

extern "C" plainroot_ui_widget *plainroot_ui_input_chip_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, float flex_weight,
    plainroot_ui_button_activated_fn removed, void *user_data) {
  if (context == nullptr || label_utf8 == nullptr || label_length == 0 ||
      removed == nullptr || !std::isfinite(flex_weight) || flex_weight < 0.0F)
    return nullptr;
  try {
    auto *chip = plainroot::ui::widgets::create_widget_internal(
        context, PLAINROOT_UI_WIDGET_CHIP, flex_weight);
    if (chip == nullptr) return nullptr;
    chip->chip_type = PLAINROOT_UI_CHIP_INPUT;
    chip->callback = removed;
    chip->callback_data = user_data;
    chip->corner_radius_override = 8.0F;
    chip->label_text_scale = 14.0F / 16.0F;
    if (plainroot::ui::widgets::set_widget_text_internal(
            chip, std::string(label_utf8, label_length)) !=
            PLAINROOT_UI_RESULT_OK ||
        !create_remove_layout(context, chip))
      return nullptr;
    return chip;
  } catch (...) {
    return nullptr;
  }
}

extern "C" plainroot_ui_result_v1
plainroot_ui_chip_get_selected_v1(const plainroot_ui_widget *chip,
                                  uint32_t *selected) {
  if (!is_valid_chip(chip) || selected == nullptr ||
      chip->chip_type != PLAINROOT_UI_CHIP_FILTER)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *selected = chip->checked ? 1u : 0u;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_chip_set_selected_v1(plainroot_ui_widget *chip,
                                  uint32_t selected) {
  if (!is_valid_chip(chip) || selected > 1 ||
      chip->chip_type != PLAINROOT_UI_CHIP_FILTER)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool value = selected != 0;
  if (chip->checked == value)
    return PLAINROOT_UI_RESULT_OK;
  chip->checked = value;
  plainroot::ui::widgets::mark_dirty(chip->owner);
  return PLAINROOT_UI_RESULT_OK;
}

namespace plainroot::ui::widgets {

bool input_chip_remove_hit_internal(const plainroot_ui_widget *chip,
                                    float x, float y) {
  if (chip == nullptr || chip->role != PLAINROOT_UI_WIDGET_CHIP ||
      chip->chip_type != PLAINROOT_UI_CHIP_INPUT ||
      y < chip->bounds.y || y >= chip->bounds.y + chip->bounds.height)
    return false;
  constexpr float kRemoveTargetWidth = 28.0F;
  if (text_direction_internal(chip) == PLAINROOT_UI_TEXT_RTL) {
    const float inset = styled_padding_internal(chip, 0, 12.0F);
    return x >= chip->bounds.x + inset &&
           x < chip->bounds.x + inset + kRemoveTargetWidth;
  }
  const float inset = styled_padding_internal(chip, 2, 12.0F);
  return x >= chip->bounds.x + chip->bounds.width - inset -
                     kRemoveTargetWidth &&
         x < chip->bounds.x + chip->bounds.width - inset;
}

} // namespace plainroot::ui::widgets
