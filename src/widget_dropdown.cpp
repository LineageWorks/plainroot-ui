#include "widgets_internal.hpp"

#include <algorithm>
#include <new>

namespace {

bool contains(const lattice_ui_rect_v1& bounds, float x, float y) {
  return x >= bounds.x && y >= bounds.y && x < bounds.x + bounds.width &&
         y < bounds.y + bounds.height;
}

lattice_ui_widget* find_option(const lattice_ui_widget* dropdown,
                               int32_t value) {
  const auto option = std::find_if(
      dropdown->children.begin(), dropdown->children.end(),
      [value](const lattice_ui_widget* child) {
        return child->role == LATTICE_UI_WIDGET_LIST_BOX_OPTION &&
               child->radio_value == value;
      });
  return option == dropdown->children.end() ? nullptr : *option;
}

lattice_ui_result_v1 set_dropdown_value(lattice_ui_widget* dropdown,
                                        int32_t value, bool notify) {
  auto* option = find_option(dropdown, value);
  if (option == nullptr) return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  const bool changed = !dropdown->has_selected_value ||
                       dropdown->selected_value != value;
  const auto result = lattice::ui::widgets::set_widget_text_internal(
      dropdown, option->text);
  if (result != LATTICE_UI_RESULT_OK) return result;
  dropdown->selected_value = value;
  dropdown->has_selected_value = true;
  if (notify && changed && dropdown->value_changed != nullptr)
    dropdown->value_changed(dropdown->callback_data, dropdown);
  return LATTICE_UI_RESULT_OK;
}

}  // namespace

extern "C" lattice_ui_widget* lattice_ui_dropdown_create_v1(
    lattice_ui_context* context, const char* placeholder_utf8,
    uint32_t placeholder_length, float flex_weight,
    lattice_ui_value_changed_fn changed, void* user_data) {
  if (context == nullptr ||
      (placeholder_length != 0 && placeholder_utf8 == nullptr))
    return nullptr;
  try {
    auto* dropdown = lattice::ui::widgets::create_widget_internal(
        context, LATTICE_UI_WIDGET_DROPDOWN, flex_weight);
    if (dropdown == nullptr) return nullptr;
    dropdown->value_changed = changed;
    dropdown->callback_data = user_data;
    dropdown->placeholder.assign(
        placeholder_utf8 == nullptr ? "" : placeholder_utf8,
        placeholder_length);
    if (lattice::ui::widgets::set_widget_text_internal(
            dropdown, dropdown->placeholder) != LATTICE_UI_RESULT_OK)
      return nullptr;
    return dropdown;
  } catch (...) {
    return nullptr;
  }
}

extern "C" lattice_ui_result_v1 lattice_ui_dropdown_get_value_v1(
    const lattice_ui_widget* dropdown, int32_t* value, uint32_t* has_value) {
  if (dropdown == nullptr || value == nullptr || has_value == nullptr ||
      dropdown->role != LATTICE_UI_WIDGET_DROPDOWN ||
      !lattice::ui::widgets::owns_widget(dropdown->owner, dropdown))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *value = dropdown->selected_value;
  *has_value = dropdown->has_selected_value ? 1u : 0u;
  return LATTICE_UI_RESULT_OK;
}

extern "C" lattice_ui_result_v1 lattice_ui_dropdown_set_value_v1(
    lattice_ui_widget* dropdown, int32_t value) {
  if (dropdown == nullptr || dropdown->role != LATTICE_UI_WIDGET_DROPDOWN ||
      !lattice::ui::widgets::owns_widget(dropdown->owner, dropdown))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  return set_dropdown_value(dropdown, value, true);
}

extern "C" lattice_ui_result_v1 lattice_ui_dropdown_get_open_v1(
    const lattice_ui_widget* dropdown, uint32_t* is_open) {
  if (dropdown == nullptr || is_open == nullptr ||
      dropdown->role != LATTICE_UI_WIDGET_DROPDOWN ||
      !lattice::ui::widgets::owns_widget(dropdown->owner, dropdown))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *is_open = dropdown->dropdown_open ? 1u : 0u;
  return LATTICE_UI_RESULT_OK;
}

extern "C" lattice_ui_result_v1 lattice_ui_dropdown_set_open_v1(
    lattice_ui_widget* dropdown, uint32_t is_open) {
  if (dropdown == nullptr || is_open > 1 ||
      dropdown->role != LATTICE_UI_WIDGET_DROPDOWN ||
      !lattice::ui::widgets::owns_widget(dropdown->owner, dropdown))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  auto* context = dropdown->owner;
  if (is_open != 0 && dropdown->children.empty())
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  if (is_open != 0 && context->open_dropdown != nullptr &&
      context->open_dropdown != dropdown) {
    context->open_dropdown->dropdown_open = false;
    if (context->focused != nullptr &&
        context->focused->parent == context->open_dropdown)
      context->focused = context->open_dropdown;
  }
  const bool next_open = is_open != 0;
  const bool changed = dropdown->dropdown_open != next_open ||
      (next_open && context->open_dropdown != dropdown) ||
      (!next_open && context->open_dropdown == dropdown);
  if (changed) {
    dropdown->dropdown_open = next_open;
    if (next_open)
      context->open_dropdown = dropdown;
    else if (context->open_dropdown == dropdown)
      context->open_dropdown = nullptr;
    if (!next_open && context->focused != dropdown &&
        context->focused != nullptr && context->focused->parent == dropdown)
      context->focused = dropdown;
    lattice::ui::widgets::mark_dirty(context);
  }
  return LATTICE_UI_RESULT_OK;
}

namespace lattice::ui::widgets {

bool dropdown_contains_point_internal(const lattice_ui_widget* dropdown,
                                      float x, float y) {
  if (dropdown == nullptr || dropdown->role != LATTICE_UI_WIDGET_DROPDOWN)
    return false;
  if (contains(dropdown->bounds, x, y)) return true;
  if (!dropdown->dropdown_open) return false;
  for (const auto* option : dropdown->children)
    if (contains(option->bounds, x, y)) return true;
  return false;
}

lattice_ui_widget* dropdown_hit_option_internal(lattice_ui_widget* root,
                                                float x, float y) {
  if (root == nullptr) return nullptr;
  if (root->role == LATTICE_UI_WIDGET_DROPDOWN && root->dropdown_open) {
    for (auto option = root->children.rbegin();
         option != root->children.rend(); ++option)
      if (contains((*option)->bounds, x, y)) return *option;
  }
  for (auto child = root->children.rbegin(); child != root->children.rend();
       ++child)
    if (auto* hit = dropdown_hit_option_internal(*child, x, y)) return hit;
  return nullptr;
}

bool dropdown_handle_key_internal(lattice_ui_context* context, uint32_t key) {
  if (context == nullptr) return false;
  auto* focused = context->focused;
  auto* dropdown = context->open_dropdown;
  if (key == LATTICE_UI_KEY_ESCAPE && dropdown != nullptr) {
    (void)lattice_ui_dropdown_set_open_v1(dropdown, 0);
    context->focused = dropdown;
    return true;
  }
  if (focused != nullptr && focused->parent != nullptr &&
      focused->parent->role == LATTICE_UI_WIDGET_DROPDOWN &&
      focused->parent == dropdown) {
    if (key == LATTICE_UI_KEY_ENTER || key == LATTICE_UI_KEY_SPACE) {
      dropdown_select_option_internal(focused);
      return true;
    }
    if (key == LATTICE_UI_KEY_UP || key == LATTICE_UI_KEY_LEFT ||
        key == LATTICE_UI_KEY_DOWN || key == LATTICE_UI_KEY_RIGHT) {
      const auto current = std::find(dropdown->children.begin(),
                                     dropdown->children.end(), focused);
      if (current == dropdown->children.end() || dropdown->children.empty())
        return true;
      const size_t index =
          static_cast<size_t>(current - dropdown->children.begin());
      const size_t count = dropdown->children.size();
      const bool backwards = key == LATTICE_UI_KEY_UP ||
                             key == LATTICE_UI_KEY_LEFT;
      context->focused = dropdown->children[
          backwards ? (index + count - 1) % count : (index + 1) % count];
      return true;
    }
    return false;
  }
  if (focused == nullptr || focused->role != LATTICE_UI_WIDGET_DROPDOWN)
    return false;
  const bool opening_key = key == LATTICE_UI_KEY_ENTER ||
      key == LATTICE_UI_KEY_SPACE || key == LATTICE_UI_KEY_UP ||
      key == LATTICE_UI_KEY_DOWN;
  if (!opening_key) return false;
  const bool prefer_last = key == LATTICE_UI_KEY_UP;
  if (!focused->dropdown_open)
    (void)lattice_ui_dropdown_set_open_v1(focused, 1);
  if (focused->has_selected_value) {
    const auto selected = std::find_if(
        focused->children.begin(), focused->children.end(),
        [focused](const lattice_ui_widget* option) {
          return option->radio_value == focused->selected_value;
        });
    if (selected != focused->children.end()) {
      context->focused = *selected;
      return true;
    }
  }
  if (!focused->children.empty())
    context->focused = prefer_last ? focused->children.back()
                                   : focused->children.front();
  return true;
}

void dropdown_select_option_internal(lattice_ui_widget* option) {
  if (option == nullptr || option->role != LATTICE_UI_WIDGET_LIST_BOX_OPTION ||
      option->parent == nullptr ||
      option->parent->role != LATTICE_UI_WIDGET_DROPDOWN)
    return;
  auto* dropdown = option->parent;
  const bool changed = !dropdown->has_selected_value ||
                       dropdown->selected_value != option->radio_value;
  if (set_dropdown_value(dropdown, option->radio_value, false) !=
      LATTICE_UI_RESULT_OK)
    return;
  (void)lattice_ui_dropdown_set_open_v1(dropdown, 0);
  if (changed && dropdown->value_changed != nullptr)
    dropdown->value_changed(dropdown->callback_data, dropdown);
}

}  // namespace lattice::ui::widgets
