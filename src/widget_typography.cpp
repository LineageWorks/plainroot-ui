#include "widgets_internal.hpp"

#include <new>

extern "C" plainroot_ui_result_v1 plainroot_ui_label_set_typography_v1(
    plainroot_ui_widget* label, uint32_t typography) {
  if (label == nullptr || label->role != PLAINROOT_UI_WIDGET_LABEL ||
      !plainroot::ui::widgets::owns_widget(label->owner, label) ||
      (typography != PLAINROOT_UI_LABEL_BODY && typography != PLAINROOT_UI_LABEL_TITLE_LARGE))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const float scale = typography == PLAINROOT_UI_LABEL_TITLE_LARGE ? 22.0F / 16.0F : 1.0F;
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
