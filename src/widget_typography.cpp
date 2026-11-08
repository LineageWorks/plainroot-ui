#include "widgets_internal.hpp"

#include <array>
#include <new>

namespace {

}  // namespace

namespace plainroot::ui::widgets {

label_typography_metrics_internal label_typography_metrics_for_role_internal(
    uint32_t typography) {
  // Material 3 type scale; sizes are relative to the 16-unit body baseline.
  constexpr std::array<label_typography_metrics_internal, 16> values{{
      {}, {16, 24, 400, 0.5F}, {22, 28, 400, 0.0F},
      {57, 64, 400, -0.25F}, {45, 52, 400, 0.0F}, {36, 44, 400, 0.0F},
      {32, 40, 400, 0.0F}, {28, 36, 400, 0.0F}, {24, 32, 400, 0.0F},
      {16, 24, 500, 0.15F}, {14, 20, 500, 0.1F}, {14, 20, 400, 0.25F},
      {12, 16, 400, 0.4F}, {14, 20, 500, 0.1F}, {12, 16, 500, 0.5F},
      {11, 16, 500, 0.5F}}};
  return typography < values.size()
      ? values[typography] : label_typography_metrics_internal{};
}

}  // namespace plainroot::ui::widgets

extern "C" plainroot_ui_result_v1 plainroot_ui_label_set_typography_v1(
    plainroot_ui_widget* label, uint32_t typography) {
  if (label == nullptr || label->role != PLAINROOT_UI_WIDGET_LABEL ||
      !plainroot::ui::widgets::owns_widget(label->owner, label) ||
      plainroot::ui::widgets::label_typography_metrics_for_role_internal(
          typography).size <= 0.0F)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const auto metrics =
      plainroot::ui::widgets::label_typography_metrics_for_role_internal(
          typography);
  const float scale = metrics.size / 16.0F;
  const float old = label->label_text_scale;
  const float old_weight = label->label_font_weight;
  const float old_tracking = label->label_letter_spacing;
  const float old_line_height = label->label_line_height;
  const uint32_t old_typography = label->label_typography;
  try {
    label->label_typography = typography;
    label->label_text_scale = scale;
    label->label_font_weight = metrics.weight;
    label->label_letter_spacing = metrics.tracking;
    label->label_line_height = metrics.line_height;
    const auto result = plainroot::ui::widgets::set_widget_text_internal(label, label->text);
    if (result != PLAINROOT_UI_RESULT_OK) {
      label->label_typography = old_typography;
      label->label_text_scale = old;
      label->label_font_weight = old_weight;
      label->label_letter_spacing = old_tracking;
      label->label_line_height = old_line_height;
    }
    return result;
  } catch (const std::bad_alloc&) {
    label->label_typography = old_typography;
    label->label_text_scale = old;
    label->label_font_weight = old_weight;
    label->label_letter_spacing = old_tracking;
    label->label_line_height = old_line_height;
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    label->label_typography = old_typography;
    label->label_text_scale = old;
    label->label_font_weight = old_weight;
    label->label_letter_spacing = old_tracking;
    label->label_line_height = old_line_height;
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}
