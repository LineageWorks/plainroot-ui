#include "widgets_internal.hpp"

#include <algorithm>
#include <cmath>
#include <new>

namespace {

plainroot_ui_widget* create_range_widget(
    plainroot_ui_context* context, uint32_t role, const char* label,
    uint32_t label_length, double minimum, double maximum, double step,
    double value, float flex_weight, plainroot_ui_value_changed_fn changed,
    void* user_data) {
  if (context == nullptr || (label_length != 0 && label == nullptr) ||
      !std::isfinite(minimum) || !std::isfinite(maximum) ||
      !std::isfinite(step) || !std::isfinite(value) || minimum >= maximum ||
      step < 0.0 || value < minimum || value > maximum)
    return nullptr;
  try {
    auto* widget = plainroot::ui::widgets::create_widget_internal(
        context, role, flex_weight);
    if (widget == nullptr) return nullptr;
    const std::string text(label == nullptr ? "" : label, label_length);
    if (plainroot::ui::widgets::set_widget_text_internal(widget, text) !=
        PLAINROOT_UI_RESULT_OK)
      return nullptr;
    widget->range_minimum = minimum;
    widget->range_maximum = maximum;
    widget->range_step = step;
    widget->range_value = value;
    if (role == PLAINROOT_UI_WIDGET_NUMBER_STEPPER) {
      const std::string display =
          plainroot::ui::widgets::format_number_internal(
              context, value, 1, 0, 6, true);
      widget->range_display_metrics.struct_size =
          sizeof(widget->range_display_metrics);
      const auto result = plainroot::ui::widgets::make_text_layout(
          context, display.c_str(), context->text_context,
          &widget->range_display_layout, &widget->range_display_metrics);
      if (result != PLAINROOT_UI_RESULT_OK) return nullptr;
    }
    widget->value_changed = changed;
    widget->callback_data = user_data;
    return widget;
  } catch (...) {
    return nullptr;
  }
}

plainroot_ui_result_v1 range_set(plainroot_ui_widget* widget, uint32_t role,
                               double value) {
  if (widget == nullptr || widget->role != role ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget) ||
      !std::isfinite(value))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  value = std::clamp(value, widget->range_minimum, widget->range_maximum);
  if (widget->range_step > 0.0) {
    value = widget->range_minimum + std::round(
        (value - widget->range_minimum) / widget->range_step) *
            widget->range_step;
    value = std::clamp(value, widget->range_minimum, widget->range_maximum);
  }
  if (widget->range_value != value) {
    if (role == PLAINROOT_UI_WIDGET_NUMBER_STEPPER) {
      const std::string display =
          plainroot::ui::widgets::format_number_internal(
              widget->owner, value, 1, 0, 6, true);
      plainroot_render_text_layout* layout = nullptr;
      plainroot_render_text_metrics_v1 metrics{};
      metrics.struct_size = sizeof(metrics);
      const auto result = plainroot::ui::widgets::make_text_layout(
          widget->owner, display.c_str(), widget->owner->text_context, &layout,
          &metrics);
      if (result != PLAINROOT_UI_RESULT_OK) return result;
      plainroot_render_text_layout_destroy(widget->range_display_layout);
      widget->range_display_layout = layout;
      widget->range_display_metrics = metrics;
    }
    widget->range_value = value;
    plainroot::ui::widgets::mark_dirty(widget->owner);
    plainroot::ui::widgets::notify_value_changed_internal(widget);
  }
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 range_get(const plainroot_ui_widget* widget, uint32_t role,
                               double* value) {
  if (widget == nullptr || value == nullptr || widget->role != role ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *value = widget->range_value;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_widget* create_field_variant(
    plainroot_ui_context* context, const char* initial, uint32_t initial_length,
    const char* placeholder, uint32_t placeholder_length, uint32_t max_bytes,
    float flex_weight, plainroot_ui_value_changed_fn changed, void* user_data,
    uint32_t mode) {
  auto* field = plainroot_ui_text_field_create_v1(
      context, initial, initial_length, placeholder, placeholder_length,
      max_bytes, flex_weight, changed, user_data);
  if (field == nullptr) return nullptr;
  field->field_mode = mode;
  if (plainroot::ui::widgets::set_widget_text_internal(field, field->text) !=
      PLAINROOT_UI_RESULT_OK) {
    (void)plainroot_ui_widget_destroy_subtree_v1(field);
    return nullptr;
  }
  return field;
}

}  // namespace

extern "C" {

plainroot_ui_widget* plainroot_ui_switch_create_v1(
    plainroot_ui_context* context, const char* label_utf8,
    uint32_t label_length, uint32_t checked, float flex_weight,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  if (checked > 1 || context == nullptr ||
      (label_length != 0 && label_utf8 == nullptr))
    return nullptr;
  auto* widget = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_SWITCH, flex_weight);
  if (widget == nullptr) return nullptr;
  if (plainroot::ui::widgets::set_widget_text_internal(
          widget, std::string(label_utf8 == nullptr ? "" : label_utf8,
                              label_length)) != PLAINROOT_UI_RESULT_OK)
    return nullptr;
  widget->checked = checked != 0;
  widget->value_changed = changed;
  widget->callback_data = user_data;
  return widget;
}

plainroot_ui_widget* plainroot_ui_list_box_create_v1(
    plainroot_ui_context* context, float spacing, float flex_weight,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  auto* widget = plainroot_ui_radio_group_create_v1(
      context, spacing, flex_weight, changed, user_data);
  if (widget != nullptr) widget->role = PLAINROOT_UI_WIDGET_LIST_BOX;
  return widget;
}

plainroot_ui_widget* plainroot_ui_list_box_option_create_v1(
    plainroot_ui_context* context, const char* label_utf8,
    uint32_t label_length, int32_t value, float flex_weight) {
  auto* widget = plainroot_ui_radio_button_create_v1(
      context, label_utf8, label_length, value, flex_weight);
  if (widget != nullptr) widget->role = PLAINROOT_UI_WIDGET_LIST_BOX_OPTION;
  return widget;
}

plainroot_ui_result_v1 plainroot_ui_list_box_get_value_v1(
    const plainroot_ui_widget* list_box, int32_t* value, uint32_t* has_value) {
  if (list_box == nullptr || list_box->role != PLAINROOT_UI_WIDGET_LIST_BOX)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return plainroot_ui_radio_group_get_value_v1(list_box, value, has_value);
}

plainroot_ui_result_v1 plainroot_ui_list_box_set_value_v1(
    plainroot_ui_widget* list_box, int32_t value) {
  if (list_box == nullptr || list_box->role != PLAINROOT_UI_WIDGET_LIST_BOX)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return plainroot_ui_radio_group_set_value_v1(list_box, value);
}

plainroot_ui_widget* plainroot_ui_navigation_drawer_create_v1(
    plainroot_ui_context* context, float flex_weight,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  auto* widget = plainroot_ui_list_box_create_v1(
      context, 4.0F, flex_weight, changed, user_data);
  if (widget != nullptr) widget->navigation_drawer = true;
  return widget;
}

plainroot_ui_widget* plainroot_ui_navigation_drawer_item_create_v1(
    plainroot_ui_context* context, const char* label_utf8,
    uint32_t label_length, int32_t value, float flex_weight) {
  auto* widget = plainroot_ui_list_box_option_create_v1(
      context, label_utf8, label_length, value, flex_weight);
  if (widget != nullptr) {
    widget->navigation_drawer_item = true;
    widget->label_text_scale = 14.0F / 16.0F;
    if (plainroot::ui::widgets::set_widget_text_internal(
            widget, widget->text) != PLAINROOT_UI_RESULT_OK)
      return nullptr;
  }
  return widget;
}

plainroot_ui_result_v1 plainroot_ui_navigation_drawer_set_compact_v1(
    plainroot_ui_widget* drawer, uint32_t compact) {
  if (drawer == nullptr || !drawer->navigation_drawer || compact > 1 ||
      !plainroot::ui::widgets::owns_widget(drawer->owner, drawer))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool next = compact != 0;
  if (drawer->navigation_drawer_compact != next) {
    drawer->navigation_drawer_compact = next;
    plainroot::ui::widgets::mark_dirty(drawer->owner);
  }
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_navigation_drawer_get_value_v1(
    const plainroot_ui_widget* drawer, int32_t* value, uint32_t* has_value) {
  return drawer != nullptr && drawer->navigation_drawer
      ? plainroot_ui_list_box_get_value_v1(drawer, value, has_value)
      : PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
}

plainroot_ui_result_v1 plainroot_ui_navigation_drawer_set_value_v1(
    plainroot_ui_widget* drawer, int32_t value) {
  return drawer != nullptr && drawer->navigation_drawer
      ? plainroot_ui_list_box_set_value_v1(drawer, value)
      : PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
}

plainroot_ui_widget* plainroot_ui_slider_create_v1(
    plainroot_ui_context* context, const char* label_utf8,
    uint32_t label_length, double minimum, double maximum, double step,
    double value, float flex_weight,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  return create_range_widget(context, PLAINROOT_UI_WIDGET_SLIDER, label_utf8,
      label_length, minimum, maximum, step, value, flex_weight, changed,
      user_data);
}

plainroot_ui_result_v1 plainroot_ui_slider_get_value_v1(
    const plainroot_ui_widget* slider, double* value) {
  return range_get(slider, PLAINROOT_UI_WIDGET_SLIDER, value);
}

plainroot_ui_result_v1 plainroot_ui_slider_set_value_v1(
    plainroot_ui_widget* slider, double value) {
  return range_set(slider, PLAINROOT_UI_WIDGET_SLIDER, value);
}

plainroot_ui_widget* plainroot_ui_number_stepper_create_v1(
    plainroot_ui_context* context, const char* label_utf8,
    uint32_t label_length, double minimum, double maximum, double step,
    double value, float flex_weight,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  if (step <= 0.0) return nullptr;
  return create_range_widget(context, PLAINROOT_UI_WIDGET_NUMBER_STEPPER,
      label_utf8, label_length, minimum, maximum, step, value, flex_weight,
      changed, user_data);
}

plainroot_ui_widget* plainroot_ui_search_field_create_v1(
    plainroot_ui_context* context, const char* initial_utf8,
    uint32_t initial_length, const char* placeholder_utf8,
    uint32_t placeholder_length, uint32_t max_bytes, float flex_weight,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  return create_field_variant(context, initial_utf8, initial_length,
      placeholder_utf8, placeholder_length, max_bytes, flex_weight, changed,
      user_data, 1);
}

plainroot_ui_widget* plainroot_ui_password_field_create_v1(
    plainroot_ui_context* context, const char* initial_utf8,
    uint32_t initial_length, const char* placeholder_utf8,
    uint32_t placeholder_length, uint32_t max_bytes, float flex_weight,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  return create_field_variant(context, initial_utf8, initial_length,
      placeholder_utf8, placeholder_length, max_bytes, flex_weight, changed,
      user_data, 2);
}

plainroot_ui_result_v1 plainroot_ui_number_stepper_get_value_v1(
    const plainroot_ui_widget* stepper, double* value) {
  return range_get(stepper, PLAINROOT_UI_WIDGET_NUMBER_STEPPER, value);
}

plainroot_ui_result_v1 plainroot_ui_number_stepper_set_value_v1(
    plainroot_ui_widget* stepper, double value) {
  return range_set(stepper, PLAINROOT_UI_WIDGET_NUMBER_STEPPER, value);
}

plainroot_ui_result_v1 plainroot_ui_switch_get_checked_v1(
    const plainroot_ui_widget* widget, uint32_t* checked) {
  if (widget == nullptr || checked == nullptr ||
      widget->role != PLAINROOT_UI_WIDGET_SWITCH ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *checked = widget->checked ? 1u : 0u;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_switch_set_checked_v1(
    plainroot_ui_widget* widget, uint32_t checked) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_SWITCH ||
      checked > 1 || !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (widget->checked != (checked != 0)) {
    widget->checked = checked != 0;
    plainroot::ui::widgets::mark_dirty(widget->owner);
    plainroot::ui::widgets::notify_value_changed_internal(widget);
  }
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_form_field_set_error_v1(
    plainroot_ui_widget* field, const char* utf8, uint32_t utf8_length) {
  if (field == nullptr || field->role != PLAINROOT_UI_WIDGET_FORM_FIELD ||
      (utf8_length != 0 && utf8 == nullptr) ||
      !plainroot::ui::widgets::owns_widget(field->owner, field))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::string error(utf8 == nullptr ? "" : utf8, utf8_length);
    plainroot_render_text_layout* layout = nullptr;
    plainroot_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    if (!error.empty()) {
      const auto result = plainroot::ui::widgets::make_text_layout(
          field->owner, error, field->owner->text_context, &layout, &metrics);
      if (result != PLAINROOT_UI_RESULT_OK) return result;
    }
    field->form_error.swap(error);
    plainroot_render_text_layout_destroy(field->form_error_layout);
    field->form_error_layout = layout;
    field->form_error_metrics = metrics;
    plainroot::ui::widgets::mark_dirty(field->owner);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

}  // extern "C"
