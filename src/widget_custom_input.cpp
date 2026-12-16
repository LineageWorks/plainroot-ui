#include "widget_custom_input_internal.hpp"

#include <utility>

#include <exception>

namespace plainroot::ui::widgets {

plainroot_ui_result_v1 dispatch_custom_input_internal(
    plainroot_ui_context *context, plainroot_ui_widget *widget,
    const plainroot_ui_event_v1 *event, bool *handled) {
  if (handled != nullptr)
    *handled = false;
  if (context == nullptr || widget == nullptr || event == nullptr ||
      handled == nullptr || widget->owner != context ||
      (widget->input_callback == nullptr &&
       (widget->role != PLAINROOT_UI_WIDGET_TABLE ||
        widget->table_sort_changed == nullptr)))
    return PLAINROOT_UI_RESULT_OK;
  uint8_t callback_handled = 0;
  plainroot_ui_result_v1 result = PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  const bool layout_was_current = context->laid_out;
  if (widget->input_callback != nullptr) {
    try {
      result = widget->input_callback(widget->input_callback_data, widget,
                                      event, &callback_handled);
    } catch (...) {
      return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
    }
  } else {
    result = PLAINROOT_UI_RESULT_OK;
  }
  if (result != PLAINROOT_UI_RESULT_OK)
    return result;
  if ((callback_handled == PLAINROOT_UI_EVENT_UNHANDLED ||
       callback_handled == PLAINROOT_UI_EVENT_UNHANDLED_NO_REDRAW) &&
      widget->role == PLAINROOT_UI_WIDGET_TABLE &&
      plainroot::ui::widgets::table_handle_input_internal(context, widget,
                                                          event))
    callback_handled = PLAINROOT_UI_EVENT_HANDLED;
  const bool pass_through_deferred_redraw =
      callback_handled == PLAINROOT_UI_EVENT_UNHANDLED_NO_REDRAW;
  *handled = callback_handled != PLAINROOT_UI_EVENT_UNHANDLED &&
             !pass_through_deferred_redraw;
  const bool defer_refresh =
      callback_handled ==
          PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT_NO_REDRAW ||
      pass_through_deferred_redraw;
  if (defer_refresh)
    // UI mutations made by the callback may have invalidated layout. The
    // caller explicitly deferred this event's redraw, so keep the prior
    // layout state until it schedules the later refresh.
    context->laid_out = layout_was_current;
  const uint8_t normalized_handling =
      *handled ? static_cast<uint8_t>(PLAINROOT_UI_EVENT_HANDLED)
               : static_cast<uint8_t>(PLAINROOT_UI_EVENT_UNHANDLED);
  context->last_custom_event_handling =
      callback_handled == PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT ||
              callback_handled ==
                  PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT_NO_REDRAW ||
              pass_through_deferred_redraw
          ? callback_handled : normalized_handling;
  if (*handled && !defer_refresh)
    mark_dirty(context);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 dispatch_custom_text_input_internal(
    plainroot_ui_context *context, plainroot_ui_widget *widget,
    const char *utf8, uint32_t utf8_length, bool *handled) {
  if (handled != nullptr)
    *handled = false;
  if (context == nullptr || widget == nullptr || handled == nullptr ||
      widget->owner != context || widget->text_input_callback == nullptr)
    return PLAINROOT_UI_RESULT_OK;
  uint8_t callback_handled = 0;
  plainroot_ui_result_v1 result = PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  try {
    result = widget->text_input_callback(widget->input_callback_data, widget,
                                         utf8, utf8_length, &callback_handled);
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
  if (result != PLAINROOT_UI_RESULT_OK)
    return result;
  *handled = callback_handled != 0;
  context->last_custom_event_handling =
      *handled ? PLAINROOT_UI_EVENT_HANDLED : PLAINROOT_UI_EVENT_UNHANDLED;
  if (*handled)
    mark_dirty(context);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1
dispatch_custom_scroll_internal(plainroot_ui_context *context,
                                plainroot_ui_widget *widget, float delta_x,
                                float delta_y, bool *handled) {
  if (handled != nullptr)
    *handled = false;
  if (context == nullptr || widget == nullptr || handled == nullptr ||
      widget->owner != context || widget->scroll_callback == nullptr)
    return PLAINROOT_UI_RESULT_OK;
  uint8_t callback_handled = 0;
  plainroot_ui_result_v1 result = PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  try {
    result = widget->scroll_callback(widget->input_callback_data, widget,
                                     delta_x, delta_y, &callback_handled);
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
  if (result != PLAINROOT_UI_RESULT_OK)
    return result;
  *handled = callback_handled != 0;
  context->last_custom_event_handling =
      *handled ? PLAINROOT_UI_EVENT_HANDLED : PLAINROOT_UI_EVENT_UNHANDLED;
  if (*handled)
    mark_dirty(context);
  return PLAINROOT_UI_RESULT_OK;
}

} // namespace plainroot::ui::widgets

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_input_callbacks_v1(
    plainroot_ui_widget *widget, plainroot_ui_widget_input_fn input_callback,
    plainroot_ui_widget_text_input_fn text_callback,
    plainroot_ui_widget_scroll_fn scroll_callback, void *user_data) {
  if (widget == nullptr || widget->owner == nullptr ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  widget->input_callback = input_callback;
  widget->text_input_callback = text_callback;
  widget->scroll_callback = scroll_callback;
  widget->input_callback_data = user_data;
  plainroot::ui::widgets::mark_dirty(widget->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_widget_set_accessibility_role_v1(plainroot_ui_widget *widget,
                                              uint32_t role) {
  if (widget == nullptr || widget->owner == nullptr ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget) ||
      (role != 0 && (role < PLAINROOT_UI_WIDGET_CONTAINER ||
                     role > PLAINROOT_UI_WIDGET_TERMINAL)) ||
      (widget->role != PLAINROOT_UI_WIDGET_CONTAINER &&
       widget->input_callback == nullptr &&
       widget->text_input_callback == nullptr))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  widget->accessibility_role_override = role;
  plainroot::ui::widgets::mark_dirty(widget->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_pointer_callbacks_v1(
    plainroot_ui_widget *widget, plainroot_ui_widget_scroll_input_fn scroll,
    plainroot_ui_widget_middle_fn middle, void *user_data) {
  using namespace plainroot::ui::widgets;
  if (widget == nullptr || !owns_widget(widget->owner, widget) ||
      widget->pending_destroy)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto *context = widget->owner;
  context_operation_scope operation(context);
  if (context->middle_owner == widget &&
      (widget->middle_callback != middle || widget->pointer_callback_data != user_data))
    cancel_middle_internal(context);
  if (widget->pending_destroy || context->clear_pending)
    return PLAINROOT_UI_RESULT_OK;
  widget->scroll_input_callback = scroll;
  widget->middle_callback = middle;
  widget->pointer_callback_data = user_data;
  return PLAINROOT_UI_RESULT_OK;
}
