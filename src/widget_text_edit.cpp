#include "widgets_internal.hpp"

#include <algorithm>
#include <new>

extern "C" plainroot_ui_result_v1 plainroot_ui_text_field_set_submit_callback_v1(
    plainroot_ui_widget* widget, plainroot_ui_value_changed_fn submitted, void* user_data) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_TEXT_FIELD ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (widget->owner->keyboard_pressed == widget &&
      widget->owner->keyboard_pressed_key == PLAINROOT_UI_KEY_ENTER) {
    widget->owner->keyboard_pressed = nullptr;
    widget->owner->keyboard_pressed_key = 0;
    plainroot::ui::widgets::mark_dirty(widget->owner);
  }
  widget->text_submitted = submitted;
  widget->text_submit_data = submitted ? user_data : nullptr;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_context_get_selection_v1(
    plainroot_ui_context* context, const char** utf8,
    uint32_t* utf8_length) {
  if (context == nullptr || utf8 == nullptr || utf8_length == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *utf8 = "";
  *utf8_length = 0;
  try {
    context->selected_text.clear();
    const auto* focused = context->focused;
    if (focused == nullptr || focused->field_mode == 2 ||
        (focused->role != PLAINROOT_UI_WIDGET_TEXT_FIELD &&
         focused->role != PLAINROOT_UI_WIDGET_TEXT_AREA &&
         focused->role != PLAINROOT_UI_WIDGET_RICH_TEXT))
      return PLAINROOT_UI_RESULT_OK;
    const size_t begin = std::min(
        std::min(focused->cursor, focused->selection_anchor), focused->text.size());
    const size_t end = std::min(
        std::max(focused->cursor, focused->selection_anchor), focused->text.size());
    if (begin == end) return PLAINROOT_UI_RESULT_OK;
    context->selected_text.assign(focused->text, begin, end - begin);
    if (context->selected_text.size() > UINT32_MAX)
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    *utf8 = context->selected_text.c_str();
    *utf8_length = static_cast<uint32_t>(context->selected_text.size());
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}
