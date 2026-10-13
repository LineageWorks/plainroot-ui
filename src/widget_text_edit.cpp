#include "widgets_internal.hpp"

#include <algorithm>
#include <new>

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
    if (focused == nullptr ||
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
