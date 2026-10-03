#include "widgets_internal.hpp"

#include <algorithm>

extern "C" {

lattice_ui_result_v1 lattice_ui_button_set_style_v1(
    lattice_ui_widget* button, uint32_t style) {
  if (button == nullptr ||
      (button->role != LATTICE_UI_WIDGET_BUTTON &&
       button->role != LATTICE_UI_WIDGET_SPLIT_BUTTON) ||
      style < LATTICE_UI_BUTTON_STYLE_RAISED ||
      style > LATTICE_UI_BUTTON_STYLE_OUTLINED ||
      !lattice::ui::widgets::owns_widget(button->owner, button))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  button->button_style = style;
  lattice::ui::widgets::mark_dirty(button->owner);
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_widget* lattice_ui_split_button_create_v1(
    lattice_ui_context* context, const char* utf8, uint32_t utf8_length,
    float flex_weight, lattice_ui_button_activated_fn primary,
    lattice_ui_button_activated_fn secondary, void* user_data) {
  if (secondary == nullptr) return nullptr;
  auto* button = lattice_ui_button_create_v1(
      context, utf8, utf8_length, flex_weight, primary, user_data);
  if (button == nullptr) return nullptr;
  button->role = LATTICE_UI_WIDGET_SPLIT_BUTTON;
  button->secondary_callback = secondary;
  return button;
}

lattice_ui_widget* lattice_ui_button_group_create_v1(
    lattice_ui_context* context, float flex_weight,
    lattice_ui_value_changed_fn changed, void* user_data) {
  auto* group = lattice::ui::widgets::create_widget_internal(
      context, LATTICE_UI_WIDGET_BUTTON_GROUP, flex_weight);
  if (group != nullptr) {
    group->axis = LATTICE_UI_AXIS_HORIZONTAL;
    group->spacing = 0.0F;
    group->value_changed = changed;
    group->callback_data = user_data;
  }
  return group;
}

lattice_ui_widget* lattice_ui_button_group_option_create_v1(
    lattice_ui_context* context, const char* utf8, uint32_t utf8_length,
    int32_t value, float flex_weight) {
  if (context == nullptr || (utf8_length != 0 && utf8 == nullptr))
    return nullptr;
  auto* option = lattice::ui::widgets::create_widget_internal(
      context, LATTICE_UI_WIDGET_BUTTON_GROUP_OPTION, flex_weight);
  if (option == nullptr) return nullptr;
  option->radio_value = value;
  if (lattice::ui::widgets::set_widget_text_internal(
          option, std::string(utf8 == nullptr ? "" : utf8, utf8_length)) !=
      LATTICE_UI_RESULT_OK)
    return nullptr;
  return option;
}

lattice_ui_result_v1 lattice_ui_button_group_get_value_v1(
    const lattice_ui_widget* group, int32_t* value, uint32_t* has_value) {
  if (group == nullptr || value == nullptr || has_value == nullptr ||
      group->role != LATTICE_UI_WIDGET_BUTTON_GROUP ||
      !lattice::ui::widgets::owns_widget(group->owner, group))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *value = group->selected_value;
  *has_value = group->has_selected_value ? 1u : 0u;
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_button_group_set_value_v1(
    lattice_ui_widget* group, int32_t value) {
  if (group == nullptr || group->role != LATTICE_UI_WIDGET_BUTTON_GROUP ||
      !lattice::ui::widgets::owns_widget(group->owner, group))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  const auto option = std::find_if(group->children.begin(), group->children.end(),
      [value](const lattice_ui_widget* child) {
        return child->radio_value == value;
      });
  if (option == group->children.end()) return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  if (!group->has_selected_value || group->selected_value != value) {
    group->selected_value = value;
    group->has_selected_value = true;
    lattice::ui::widgets::mark_dirty(group->owner);
    if (group->value_changed != nullptr)
      group->value_changed(group->callback_data, group);
  }
  return LATTICE_UI_RESULT_OK;
}

}  // extern "C"
