#include "widgets_internal.hpp"

#include <array>
#include <new>

namespace {

float typography_scale(uint32_t typography) {
  // Material 3's default type scale, relative to the UI's 16-unit body size.
  constexpr std::array<float, 16> sizes{
      0.0F, 16.0F, 22.0F, 57.0F, 45.0F, 36.0F, 32.0F, 28.0F,
      24.0F, 16.0F, 14.0F, 14.0F, 12.0F, 14.0F, 12.0F, 11.0F};
  return typography < sizes.size() ? sizes[typography] / 16.0F : 0.0F;
}

}  // namespace

extern "C" plainroot_ui_result_v1 plainroot_ui_label_set_typography_v1(
    plainroot_ui_widget* label, uint32_t typography) {
  if (label == nullptr || label->role != PLAINROOT_UI_WIDGET_LABEL ||
      !plainroot::ui::widgets::owns_widget(label->owner, label) ||
      typography_scale(typography) <= 0.0F)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const float scale = typography_scale(typography);
  const float old = label->label_text_scale;
  try {
    label->label_text_scale = scale;
    const auto result = plainroot::ui::widgets::set_widget_text_internal(label, label->text);
    if (result != PLAINROOT_UI_RESULT_OK) label->label_text_scale = old;
    return result;
  } catch (const std::bad_alloc&) {
    label->label_text_scale = old;
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    label->label_text_scale = old;
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}
