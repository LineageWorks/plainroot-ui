#include "widgets_internal.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <new>

namespace {

lattice_ui_widget* create_range_widget(
    lattice_ui_context* context, uint32_t role, const char* label,
    uint32_t label_length, double minimum, double maximum, double step,
    double value, float flex_weight, lattice_ui_value_changed_fn changed,
    void* user_data) {
  if (context == nullptr || (label_length != 0 && label == nullptr) ||
      !std::isfinite(minimum) || !std::isfinite(maximum) ||
      !std::isfinite(step) || !std::isfinite(value) || minimum >= maximum ||
      step < 0.0 || value < minimum || value > maximum)
    return nullptr;
  try {
    auto* widget = lattice::ui::widgets::create_widget_internal(
        context, role, flex_weight);
    if (widget == nullptr) return nullptr;
    const std::string text(label == nullptr ? "" : label, label_length);
    if (lattice::ui::widgets::set_widget_text_internal(widget, text) !=
        LATTICE_UI_RESULT_OK)
      return nullptr;
    widget->range_minimum = minimum;
    widget->range_maximum = maximum;
    widget->range_step = step;
    widget->range_value = value;
    if (role == LATTICE_UI_WIDGET_NUMBER_STEPPER) {
      char buffer[64]{};
      std::snprintf(buffer, sizeof(buffer), "%.6g", value);
      widget->range_display_metrics.struct_size =
          sizeof(widget->range_display_metrics);
      const auto result = lattice::ui::widgets::make_text_layout(
          context, buffer, context->text_context, &widget->range_display_layout,
          &widget->range_display_metrics);
      if (result != LATTICE_UI_RESULT_OK) return nullptr;
    }
    widget->value_changed = changed;
    widget->callback_data = user_data;
    return widget;
  } catch (...) {
    return nullptr;
  }
}

lattice_ui_result_v1 range_set(lattice_ui_widget* widget, uint32_t role,
                               double value) {
  if (widget == nullptr || widget->role != role ||
      !lattice::ui::widgets::owns_widget(widget->owner, widget) ||
      !std::isfinite(value))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  value = std::clamp(value, widget->range_minimum, widget->range_maximum);
  if (widget->range_step > 0.0) {
    value = widget->range_minimum + std::round(
        (value - widget->range_minimum) / widget->range_step) *
            widget->range_step;
    value = std::clamp(value, widget->range_minimum, widget->range_maximum);
  }
  if (widget->range_value != value) {
    if (role == LATTICE_UI_WIDGET_NUMBER_STEPPER) {
      char buffer[64]{};
      std::snprintf(buffer, sizeof(buffer), "%.6g", value);
      lattice_render_text_layout* layout = nullptr;
      lattice_render_text_metrics_v1 metrics{};
      metrics.struct_size = sizeof(metrics);
      const auto result = lattice::ui::widgets::make_text_layout(
          widget->owner, buffer, widget->owner->text_context, &layout,
          &metrics);
      if (result != LATTICE_UI_RESULT_OK) return result;
      lattice_render_text_layout_destroy(widget->range_display_layout);
      widget->range_display_layout = layout;
      widget->range_display_metrics = metrics;
    }
    widget->range_value = value;
    lattice::ui::widgets::mark_dirty(widget->owner);
    if (widget->value_changed != nullptr)
      widget->value_changed(widget->callback_data, widget);
  }
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 range_get(const lattice_ui_widget* widget, uint32_t role,
                               double* value) {
  if (widget == nullptr || value == nullptr || widget->role != role ||
      !lattice::ui::widgets::owns_widget(widget->owner, widget))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *value = widget->range_value;
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_widget* create_field_variant(
    lattice_ui_context* context, const char* initial, uint32_t initial_length,
    const char* placeholder, uint32_t placeholder_length, uint32_t max_bytes,
    float flex_weight, lattice_ui_value_changed_fn changed, void* user_data,
    uint32_t mode) {
  auto* field = lattice_ui_text_field_create_v1(
      context, initial, initial_length, placeholder, placeholder_length,
      max_bytes, flex_weight, changed, user_data);
  if (field == nullptr) return nullptr;
  field->field_mode = mode;
  if (lattice::ui::widgets::set_widget_text_internal(field, field->text) !=
      LATTICE_UI_RESULT_OK)
    return nullptr;
  return field;
}

}  // namespace

extern "C" {

lattice_ui_widget* lattice_ui_switch_create_v1(
    lattice_ui_context* context, const char* label_utf8,
    uint32_t label_length, uint32_t checked, float flex_weight,
    lattice_ui_value_changed_fn changed, void* user_data) {
  if (checked > 1 || context == nullptr ||
      (label_length != 0 && label_utf8 == nullptr))
    return nullptr;
  auto* widget = lattice::ui::widgets::create_widget_internal(
      context, LATTICE_UI_WIDGET_SWITCH, flex_weight);
  if (widget == nullptr) return nullptr;
  if (lattice::ui::widgets::set_widget_text_internal(
          widget, std::string(label_utf8 == nullptr ? "" : label_utf8,
                              label_length)) != LATTICE_UI_RESULT_OK)
    return nullptr;
  widget->checked = checked != 0;
  widget->value_changed = changed;
  widget->callback_data = user_data;
  return widget;
}

lattice_ui_widget* lattice_ui_list_box_create_v1(
    lattice_ui_context* context, float spacing, float flex_weight,
    lattice_ui_value_changed_fn changed, void* user_data) {
  auto* widget = lattice_ui_radio_group_create_v1(
      context, spacing, flex_weight, changed, user_data);
  if (widget != nullptr) widget->role = LATTICE_UI_WIDGET_LIST_BOX;
  return widget;
}

lattice_ui_widget* lattice_ui_list_box_option_create_v1(
    lattice_ui_context* context, const char* label_utf8,
    uint32_t label_length, int32_t value, float flex_weight) {
  auto* widget = lattice_ui_radio_button_create_v1(
      context, label_utf8, label_length, value, flex_weight);
  if (widget != nullptr) widget->role = LATTICE_UI_WIDGET_LIST_BOX_OPTION;
  return widget;
}

lattice_ui_result_v1 lattice_ui_list_box_get_value_v1(
    const lattice_ui_widget* list_box, int32_t* value, uint32_t* has_value) {
  if (list_box == nullptr || list_box->role != LATTICE_UI_WIDGET_LIST_BOX)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  return lattice_ui_radio_group_get_value_v1(list_box, value, has_value);
}

lattice_ui_result_v1 lattice_ui_list_box_set_value_v1(
    lattice_ui_widget* list_box, int32_t value) {
  if (list_box == nullptr || list_box->role != LATTICE_UI_WIDGET_LIST_BOX)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  return lattice_ui_radio_group_set_value_v1(list_box, value);
}

lattice_ui_widget* lattice_ui_slider_create_v1(
    lattice_ui_context* context, const char* label_utf8,
    uint32_t label_length, double minimum, double maximum, double step,
    double value, float flex_weight,
    lattice_ui_value_changed_fn changed, void* user_data) {
  return create_range_widget(context, LATTICE_UI_WIDGET_SLIDER, label_utf8,
      label_length, minimum, maximum, step, value, flex_weight, changed,
      user_data);
}

lattice_ui_result_v1 lattice_ui_slider_get_value_v1(
    const lattice_ui_widget* slider, double* value) {
  return range_get(slider, LATTICE_UI_WIDGET_SLIDER, value);
}

lattice_ui_result_v1 lattice_ui_slider_set_value_v1(
    lattice_ui_widget* slider, double value) {
  return range_set(slider, LATTICE_UI_WIDGET_SLIDER, value);
}

lattice_ui_widget* lattice_ui_number_stepper_create_v1(
    lattice_ui_context* context, const char* label_utf8,
    uint32_t label_length, double minimum, double maximum, double step,
    double value, float flex_weight,
    lattice_ui_value_changed_fn changed, void* user_data) {
  if (step <= 0.0) return nullptr;
  return create_range_widget(context, LATTICE_UI_WIDGET_NUMBER_STEPPER,
      label_utf8, label_length, minimum, maximum, step, value, flex_weight,
      changed, user_data);
}

lattice_ui_widget* lattice_ui_search_field_create_v1(
    lattice_ui_context* context, const char* initial_utf8,
    uint32_t initial_length, const char* placeholder_utf8,
    uint32_t placeholder_length, uint32_t max_bytes, float flex_weight,
    lattice_ui_value_changed_fn changed, void* user_data) {
  return create_field_variant(context, initial_utf8, initial_length,
      placeholder_utf8, placeholder_length, max_bytes, flex_weight, changed,
      user_data, 1);
}

lattice_ui_widget* lattice_ui_password_field_create_v1(
    lattice_ui_context* context, const char* initial_utf8,
    uint32_t initial_length, const char* placeholder_utf8,
    uint32_t placeholder_length, uint32_t max_bytes, float flex_weight,
    lattice_ui_value_changed_fn changed, void* user_data) {
  return create_field_variant(context, initial_utf8, initial_length,
      placeholder_utf8, placeholder_length, max_bytes, flex_weight, changed,
      user_data, 2);
}

lattice_ui_result_v1 lattice_ui_number_stepper_get_value_v1(
    const lattice_ui_widget* stepper, double* value) {
  return range_get(stepper, LATTICE_UI_WIDGET_NUMBER_STEPPER, value);
}

lattice_ui_result_v1 lattice_ui_number_stepper_set_value_v1(
    lattice_ui_widget* stepper, double value) {
  return range_set(stepper, LATTICE_UI_WIDGET_NUMBER_STEPPER, value);
}

lattice_ui_result_v1 lattice_ui_switch_get_checked_v1(
    const lattice_ui_widget* widget, uint32_t* checked) {
  if (widget == nullptr || checked == nullptr ||
      widget->role != LATTICE_UI_WIDGET_SWITCH ||
      !lattice::ui::widgets::owns_widget(widget->owner, widget))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *checked = widget->checked ? 1u : 0u;
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_switch_set_checked_v1(
    lattice_ui_widget* widget, uint32_t checked) {
  if (widget == nullptr || widget->role != LATTICE_UI_WIDGET_SWITCH ||
      checked > 1 || !lattice::ui::widgets::owns_widget(widget->owner, widget))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  if (widget->checked != (checked != 0)) {
    widget->checked = checked != 0;
    lattice::ui::widgets::mark_dirty(widget->owner);
    if (widget->value_changed != nullptr)
      widget->value_changed(widget->callback_data, widget);
  }
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_form_field_set_error_v1(
    lattice_ui_widget* field, const char* utf8, uint32_t utf8_length) {
  if (field == nullptr || field->role != LATTICE_UI_WIDGET_FORM_FIELD ||
      (utf8_length != 0 && utf8 == nullptr) ||
      !lattice::ui::widgets::owns_widget(field->owner, field))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::string error(utf8 == nullptr ? "" : utf8, utf8_length);
    lattice_render_text_layout* layout = nullptr;
    lattice_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    if (!error.empty()) {
      const auto result = lattice::ui::widgets::make_text_layout(
          field->owner, error, field->owner->text_context, &layout, &metrics);
      if (result != LATTICE_UI_RESULT_OK) return result;
    }
    field->form_error.swap(error);
    lattice_render_text_layout_destroy(field->form_error_layout);
    field->form_error_layout = layout;
    field->form_error_metrics = metrics;
    lattice::ui::widgets::mark_dirty(field->owner);
    return LATTICE_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return LATTICE_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return LATTICE_UI_RESULT_INTERNAL_ERROR;
  }
}

}  // extern "C"
