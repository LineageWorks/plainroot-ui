#include "widgets_internal.hpp"

#include <cmath>
#include <new>

namespace {

lattice_ui_widget* create_labeled_control(lattice_ui_context* context,
                                          uint32_t role, const char* text,
                                          uint32_t length, float flex) {
  if (context == nullptr || (length != 0 && text == nullptr)) return nullptr;
  try {
    auto* widget = lattice::ui::widgets::create_widget_internal(context, role,
                                                                  flex);
    if (widget == nullptr) return nullptr;
    const auto result = lattice::ui::widgets::set_widget_text_internal(
        widget, std::string(text == nullptr ? "" : text, length));
    return result == LATTICE_UI_RESULT_OK ? widget : nullptr;
  } catch (...) {
    return nullptr;
  }
}

void notify(lattice_ui_widget* widget) {
  auto* group = widget->role == LATTICE_UI_WIDGET_RADIO_BUTTON
                    ? widget->parent
                    : widget;
  if (group != nullptr && group->value_changed != nullptr)
    group->value_changed(group->callback_data, group);
}

}  // namespace

extern "C" {

lattice_ui_widget* lattice_ui_text_field_create_v1(
    lattice_ui_context* context, const char* initial_utf8,
    uint32_t initial_length, const char* placeholder_utf8,
    uint32_t placeholder_length, uint32_t max_bytes, float flex_weight,
    lattice_ui_value_changed_fn changed, void* user_data) {
  if ((placeholder_length != 0 && placeholder_utf8 == nullptr) ||
      (max_bytes != 0 && initial_length > max_bytes))
    return nullptr;
  auto* widget = create_labeled_control(context, LATTICE_UI_WIDGET_TEXT_FIELD,
                                        initial_utf8, initial_length,
                                        flex_weight);
  if (widget == nullptr) return nullptr;
  try {
    widget->placeholder.assign(placeholder_utf8 == nullptr ? ""
                                                             : placeholder_utf8,
                               placeholder_length);
    widget->max_bytes = max_bytes;
    widget->cursor = widget->selection_anchor = widget->text.size();
    widget->value_changed = changed;
    widget->callback_data = user_data;
    if (!widget->placeholder.empty()) {
      auto result = lattice::ui::widgets::make_text_layout(
          context, widget->placeholder, context->text_context,
          &widget->placeholder_layout, &widget->placeholder_metrics);
      if (result != LATTICE_UI_RESULT_OK) return nullptr;
    }
    return widget;
  } catch (...) {
    return nullptr;
  }
}

lattice_ui_widget* lattice_ui_checkbox_create_v1(
    lattice_ui_context* context, const char* label_utf8, uint32_t label_length,
    uint32_t checked, float flex_weight,
    lattice_ui_value_changed_fn changed, void* user_data) {
  if (checked > 1) return nullptr;
  auto* widget = create_labeled_control(context, LATTICE_UI_WIDGET_CHECKBOX,
                                        label_utf8, label_length, flex_weight);
  if (widget != nullptr) {
    widget->checked = checked != 0;
    widget->value_changed = changed;
    widget->callback_data = user_data;
  }
  return widget;
}

lattice_ui_widget* lattice_ui_radio_group_create_v1(
    lattice_ui_context* context, float spacing, float flex_weight,
    lattice_ui_value_changed_fn changed, void* user_data) {
  if (!std::isfinite(spacing) || spacing < 0.0F) return nullptr;
  auto* group = lattice::ui::widgets::create_widget_internal(
      context, LATTICE_UI_WIDGET_RADIO_GROUP, flex_weight);
  if (group != nullptr) {
    group->axis = LATTICE_UI_AXIS_VERTICAL;
    group->spacing = spacing;
    group->value_changed = changed;
    group->callback_data = user_data;
  }
  return group;
}

lattice_ui_widget* lattice_ui_radio_button_create_v1(
    lattice_ui_context* context, const char* label_utf8, uint32_t label_length,
    int32_t value, float flex_weight) {
  auto* button = create_labeled_control(context,
                                        LATTICE_UI_WIDGET_RADIO_BUTTON,
                                        label_utf8, label_length, flex_weight);
  if (button != nullptr) button->radio_value = value;
  return button;
}

lattice_ui_widget* lattice_ui_form_field_create_v1(
    lattice_ui_context* context, const char* label_utf8,
    uint32_t label_length, const char* description_utf8,
    uint32_t description_length, float spacing, float flex_weight) {
  if ((label_length != 0 && label_utf8 == nullptr) ||
      (description_length != 0 && description_utf8 == nullptr) ||
      !std::isfinite(spacing) || spacing < 0.0F)
    return nullptr;
  auto* field = lattice::ui::widgets::create_widget_internal(
      context, LATTICE_UI_WIDGET_FORM_FIELD, flex_weight);
  if (field == nullptr) return nullptr;
  field->form_label.assign(label_utf8 == nullptr ? "" : label_utf8,
                           label_length);
  field->form_description.assign(
      description_utf8 == nullptr ? "" : description_utf8,
      description_length);
  field->axis = LATTICE_UI_AXIS_VERTICAL;
  field->spacing = spacing;
  auto* label = create_labeled_control(context, LATTICE_UI_WIDGET_LABEL,
                                        label_utf8, label_length, 0.0F);
  if (label == nullptr ||
      lattice_ui_widget_add_child_v1(field, label) != LATTICE_UI_RESULT_OK)
    return nullptr;
  if (description_length != 0) {
    auto* description = create_labeled_control(
        context, LATTICE_UI_WIDGET_LABEL, description_utf8,
        description_length, 0.0F);
    if (description == nullptr) return nullptr;
    description->color_role = LATTICE_UI_COLOR_TEXT_SECONDARY;
    if (lattice_ui_widget_add_child_v1(field, description) !=
        LATTICE_UI_RESULT_OK)
      return nullptr;
  }
  return field;
}

lattice_ui_result_v1 lattice_ui_text_field_get_text_v1(
    const lattice_ui_widget* widget, const char** utf8,
    uint32_t* utf8_length) {
  if (widget == nullptr || utf8 == nullptr || utf8_length == nullptr ||
      widget->role != LATTICE_UI_WIDGET_TEXT_FIELD ||
      !lattice::ui::widgets::owns_widget(widget->owner, widget))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *utf8 = widget->text.c_str();
  *utf8_length = static_cast<uint32_t>(widget->text.size());
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_checkbox_get_checked_v1(
    const lattice_ui_widget* widget, uint32_t* checked) {
  if (widget == nullptr || checked == nullptr ||
      widget->role != LATTICE_UI_WIDGET_CHECKBOX ||
      !lattice::ui::widgets::owns_widget(widget->owner, widget))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *checked = widget->checked ? 1u : 0u;
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_checkbox_set_checked_v1(
    lattice_ui_widget* widget, uint32_t checked) {
  if (widget == nullptr || checked > 1 ||
      widget->role != LATTICE_UI_WIDGET_CHECKBOX ||
      !lattice::ui::widgets::owns_widget(widget->owner, widget))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  if (widget->checked != (checked != 0)) {
    widget->checked = checked != 0;
    notify(widget);
    lattice::ui::widgets::mark_dirty(widget->owner);
  }
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_radio_group_get_value_v1(
    const lattice_ui_widget* group, int32_t* value, uint32_t* has_value) {
  if (group == nullptr || value == nullptr || has_value == nullptr ||
      group->role != LATTICE_UI_WIDGET_RADIO_GROUP ||
      !lattice::ui::widgets::owns_widget(group->owner, group))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *value = group->selected_value;
  *has_value = group->has_selected_value ? 1u : 0u;
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_radio_group_set_value_v1(
    lattice_ui_widget* group, int32_t value) {
  if (group == nullptr || group->role != LATTICE_UI_WIDGET_RADIO_GROUP ||
      !lattice::ui::widgets::owns_widget(group->owner, group))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  bool found = false;
  for (const auto* child : group->children)
    found |= child->role == LATTICE_UI_WIDGET_RADIO_BUTTON &&
             child->radio_value == value;
  if (!found) return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  if (!group->has_selected_value || group->selected_value != value) {
    group->selected_value = value;
    group->has_selected_value = true;
    notify(group);
    lattice::ui::widgets::mark_dirty(group->owner);
  }
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_context_insert_text_v1(
    lattice_ui_context* context, const char* utf8, uint32_t utf8_length) {
  if (context == nullptr || (utf8_length != 0 && utf8 == nullptr))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  auto* field = context->focused;
  if (field == nullptr || field->role != LATTICE_UI_WIDGET_TEXT_FIELD)
    return LATTICE_UI_RESULT_OK;
  try {
    const size_t begin = std::min(field->cursor, field->selection_anchor);
    const size_t end = std::max(field->cursor, field->selection_anchor);
    const size_t new_size = field->text.size() - (end - begin) + utf8_length;
    if (field->max_bytes != 0 && new_size > field->max_bytes)
      return LATTICE_UI_RESULT_OK;
    std::string next = field->text;
    next.replace(begin, end - begin, utf8 == nullptr ? "" : utf8,
                 utf8_length);
    const auto result = lattice::ui::widgets::set_widget_text_internal(
        field, next);
    if (result != LATTICE_UI_RESULT_OK) return result;
    field->cursor = field->selection_anchor = begin + utf8_length;
    if (field->value_changed != nullptr)
      field->value_changed(field->callback_data, field);
    return LATTICE_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return LATTICE_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return LATTICE_UI_RESULT_INTERNAL_ERROR;
  }
}

}  // extern "C"
