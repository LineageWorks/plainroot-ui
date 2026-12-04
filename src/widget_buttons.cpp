#include "widgets_internal.hpp"

#include <algorithm>

extern "C" {

plainroot_ui_result_v1 plainroot_ui_button_set_style_v1(
    plainroot_ui_widget* button, uint32_t style) {
  if (button == nullptr ||
      (button->role != PLAINROOT_UI_WIDGET_BUTTON &&
       button->role != PLAINROOT_UI_WIDGET_SPLIT_BUTTON) ||
      style < PLAINROOT_UI_BUTTON_STYLE_RAISED ||
      style > PLAINROOT_UI_BUTTON_STYLE_FILLED_TONAL ||
      !plainroot::ui::widgets::owns_widget(button->owner, button))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  button->button_style = style;
  plainroot::ui::widgets::mark_dirty(button->owner);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_button_set_text_alignment_v1(
    plainroot_ui_widget* button, uint32_t alignment) {
  if (button == nullptr ||
      (button->role != PLAINROOT_UI_WIDGET_BUTTON &&
       button->role != PLAINROOT_UI_WIDGET_SPLIT_BUTTON) ||
      alignment < PLAINROOT_UI_ALIGN_START ||
      alignment > PLAINROOT_UI_ALIGN_END ||
      !plainroot::ui::widgets::owns_widget(button->owner, button))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  button->button_text_alignment = alignment;
  plainroot::ui::widgets::mark_dirty(button->owner);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_widget* plainroot_ui_split_button_create_v1(
    plainroot_ui_context* context, const char* utf8, uint32_t utf8_length,
    float flex_weight, plainroot_ui_button_activated_fn primary,
    plainroot_ui_button_activated_fn secondary, void* user_data) {
  if (secondary == nullptr) return nullptr;
  auto* button = plainroot_ui_button_create_v1(
      context, utf8, utf8_length, flex_weight, primary, user_data);
  if (button == nullptr) return nullptr;
  button->role = PLAINROOT_UI_WIDGET_SPLIT_BUTTON;
  button->secondary_callback = secondary;
  return button;
}

plainroot_ui_widget* plainroot_ui_button_group_create_v1(
    plainroot_ui_context* context, float flex_weight,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  auto* group = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_BUTTON_GROUP, flex_weight);
  if (group != nullptr) {
    group->axis = PLAINROOT_UI_AXIS_HORIZONTAL;
    group->spacing = 0.0F;
    group->value_changed = changed;
    group->callback_data = user_data;
  }
  return group;
}

plainroot_ui_widget* plainroot_ui_button_group_option_create_v1(
    plainroot_ui_context* context, const char* utf8, uint32_t utf8_length,
    int32_t value, float flex_weight) {
  if (context == nullptr || (utf8_length != 0 && utf8 == nullptr))
    return nullptr;
  auto* option = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION, flex_weight);
  if (option == nullptr) return nullptr;
  option->label_text_scale = 14.0F / 16.0F;
  option->radio_value = value;
  if (plainroot::ui::widgets::set_widget_text_internal(
          option, std::string(utf8 == nullptr ? "" : utf8, utf8_length)) !=
      PLAINROOT_UI_RESULT_OK)
    return nullptr;
  return option;
}

plainroot_ui_result_v1 plainroot_ui_button_group_get_value_v1(
    const plainroot_ui_widget* group, int32_t* value, uint32_t* has_value) {
  if (group == nullptr || value == nullptr || has_value == nullptr ||
      group->role != PLAINROOT_UI_WIDGET_BUTTON_GROUP ||
      !plainroot::ui::widgets::owns_widget(group->owner, group))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *value = group->selected_value;
  *has_value = group->has_selected_value ? 1u : 0u;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_button_group_set_value_v1(
    plainroot_ui_widget* group, int32_t value) {
  if (group == nullptr || group->role != PLAINROOT_UI_WIDGET_BUTTON_GROUP ||
      !plainroot::ui::widgets::owns_widget(group->owner, group))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const auto option = std::find_if(group->children.begin(), group->children.end(),
      [value](const plainroot_ui_widget* child) {
        return child->radio_value == value;
      });
  if (option == group->children.end()) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (!group->has_selected_value || group->selected_value != value) {
    group->selected_value = value;
    group->has_selected_value = true;
    plainroot::ui::widgets::mark_dirty(group->owner);
    plainroot::ui::widgets::notify_value_changed_internal(group);
  }
  return PLAINROOT_UI_RESULT_OK;
}

}  // extern "C"

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_click_handlers_v1(
    plainroot_ui_widget* widget, plainroot_ui_button_activated_fn clicked,
    plainroot_ui_button_activated_fn double_clicked, void* user_data) {
  if (widget == nullptr ||
      (widget->role != PLAINROOT_UI_WIDGET_BUTTON &&
       widget->role != PLAINROOT_UI_WIDGET_CHECKBOX) ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto& pending = widget->owner->pending_clicks;
  pending.erase(std::remove_if(pending.begin(), pending.end(),
                               [widget](const auto& item) {
                                 return item.widget == widget;
                               }), pending.end());
  widget->pointer_click_v2 = nullptr;
  widget->pointer_clicked = clicked;
  widget->pointer_double_clicked = double_clicked;
  widget->pointer_click_data = user_data;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_click_handler_v2(
    plainroot_ui_widget* widget, plainroot_ui_pointer_click_fn callback,
    void* user_data) {
  const auto result = plainroot_ui_widget_set_click_handlers_v1(
      widget, nullptr, nullptr, user_data);
  if (result == PLAINROOT_UI_RESULT_OK) widget->pointer_click_v2 = callback;
  return result;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_rubber_band_handler_v1(
    plainroot_ui_widget* widget, plainroot_ui_rubber_band_fn callback, void* user_data) {
  if (widget == nullptr || !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot::ui::widgets::context_operation_scope operation(widget->owner);
  if (widget->owner->rubber_band.area == widget)
    plainroot::ui::widgets::cancel_rubber_band_internal(widget->owner);
  widget->rubber_band_callback = callback;
  widget->rubber_band_update = nullptr;
  widget->rubber_band_data = user_data;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_rubber_band_handler_v2(
    plainroot_ui_widget* widget, plainroot_ui_rubber_band_update_fn callback, void* user_data) {
  if (widget == nullptr || !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot::ui::widgets::context_operation_scope operation(widget->owner);
  if (widget->owner->rubber_band.area == widget)
    plainroot::ui::widgets::cancel_rubber_band_internal(widget->owner);
  widget->rubber_band_callback = nullptr;
  widget->rubber_band_update = callback;
  widget->rubber_band_data = user_data;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_context_menu_handler_v1(
    plainroot_ui_widget* widget, plainroot_ui_button_activated_fn callback,
    void* user_data) {
  if (widget == nullptr || !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  widget->context_menu_callback = callback;
  widget->context_menu_data = user_data;
  return PLAINROOT_UI_RESULT_OK;
}
