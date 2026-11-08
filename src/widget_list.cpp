#include "widgets_internal.hpp"

extern "C" plainroot_ui_widget* plainroot_ui_list_create_v1(
    plainroot_ui_context* context, float flex_weight) {
  auto* widget = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_LIST, flex_weight);
  if (widget != nullptr) widget->axis = PLAINROOT_UI_AXIS_VERTICAL;
  return widget;
}

extern "C" plainroot_ui_widget* plainroot_ui_list_item_create_v1(
    plainroot_ui_context* context, float flex_weight) {
  auto* widget = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_LIST_ITEM, flex_weight);
  if (widget != nullptr) {
    widget->axis = PLAINROOT_UI_AXIS_HORIZONTAL;
    widget->spacing = plainroot::ui::widgets::spacing_token_internal(
        context, PLAINROOT_UI_SPACE_3);
    widget->padding_left = 16.0F;
    widget->padding_right = 16.0F;
    widget->padding_top = 8.0F;
    widget->padding_bottom = 8.0F;
  }
  return widget;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_list_item_set_variant_v1(
    plainroot_ui_widget* list_item, uint32_t variant) {
  if (list_item == nullptr ||
      list_item->role != PLAINROOT_UI_WIDGET_LIST_ITEM ||
      !plainroot::ui::widgets::owns_widget(list_item->owner, list_item) ||
      variant < PLAINROOT_UI_LIST_ITEM_ONE_LINE ||
      variant > PLAINROOT_UI_LIST_ITEM_THREE_LINE)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (list_item->list_item_variant != variant) {
    list_item->list_item_variant = variant;
    plainroot::ui::widgets::mark_dirty(list_item->owner);
  }
  return PLAINROOT_UI_RESULT_OK;
}
