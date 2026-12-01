#include "widgets_internal.hpp"

#include <algorithm>
#include <new>

namespace {

bool contains(const plainroot_ui_rect_v1& bounds, float x, float y) {
  return x >= bounds.x && y >= bounds.y && x < bounds.x + bounds.width &&
         y < bounds.y + bounds.height;
}

plainroot_ui_widget* find_option(const plainroot_ui_widget* dropdown,
                               int32_t value) {
  const auto option = std::find_if(
      dropdown->children.begin(), dropdown->children.end(),
      [value](const plainroot_ui_widget* child) {
        return child->role == PLAINROOT_UI_WIDGET_LIST_BOX_OPTION &&
               child->radio_value == value;
      });
  return option == dropdown->children.end() ? nullptr : *option;
}

plainroot_ui_result_v1 set_dropdown_value(plainroot_ui_widget* dropdown,
                                        int32_t value, bool notify) {
  auto* option = find_option(dropdown, value);
  if (option == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool changed = !dropdown->has_selected_value ||
                       dropdown->selected_value != value;
  const auto result = plainroot::ui::widgets::set_widget_text_internal(
      dropdown, option->text);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  dropdown->selected_value = value;
  dropdown->has_selected_value = true;
  if (notify && changed)
    plainroot::ui::widgets::notify_value_changed_internal(dropdown);
  return PLAINROOT_UI_RESULT_OK;
}

}  // namespace

extern "C" plainroot_ui_widget* plainroot_ui_dropdown_create_v1(
    plainroot_ui_context* context, const char* placeholder_utf8,
    uint32_t placeholder_length, float flex_weight,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  if (context == nullptr ||
      (placeholder_length != 0 && placeholder_utf8 == nullptr))
    return nullptr;
  try {
    auto* dropdown = plainroot::ui::widgets::create_widget_internal(
        context, PLAINROOT_UI_WIDGET_DROPDOWN, flex_weight);
    if (dropdown == nullptr) return nullptr;
    dropdown->value_changed = changed;
    dropdown->callback_data = user_data;
    dropdown->placeholder.assign(
        placeholder_utf8 == nullptr ? "" : placeholder_utf8,
        placeholder_length);
    if (plainroot::ui::widgets::set_widget_text_internal(
            dropdown, dropdown->placeholder) != PLAINROOT_UI_RESULT_OK)
      return nullptr;
    return dropdown;
  } catch (...) {
    return nullptr;
  }
}

extern "C" plainroot_ui_result_v1 plainroot_ui_dropdown_get_value_v1(
    const plainroot_ui_widget* dropdown, int32_t* value, uint32_t* has_value) {
  if (dropdown == nullptr || value == nullptr || has_value == nullptr ||
      dropdown->role != PLAINROOT_UI_WIDGET_DROPDOWN ||
      !plainroot::ui::widgets::owns_widget(dropdown->owner, dropdown))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *value = dropdown->selected_value;
  *has_value = dropdown->has_selected_value ? 1u : 0u;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_dropdown_set_value_v1(
    plainroot_ui_widget* dropdown, int32_t value) {
  if (dropdown == nullptr || dropdown->role != PLAINROOT_UI_WIDGET_DROPDOWN ||
      !plainroot::ui::widgets::owns_widget(dropdown->owner, dropdown))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return set_dropdown_value(dropdown, value, true);
}

extern "C" plainroot_ui_result_v1 plainroot_ui_dropdown_get_open_v1(
    const plainroot_ui_widget* dropdown, uint32_t* is_open) {
  if (dropdown == nullptr || is_open == nullptr ||
      dropdown->role != PLAINROOT_UI_WIDGET_DROPDOWN ||
      !plainroot::ui::widgets::owns_widget(dropdown->owner, dropdown))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *is_open = dropdown->dropdown_open ? 1u : 0u;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_dropdown_set_open_v1(
    plainroot_ui_widget* dropdown, uint32_t is_open) {
  if (dropdown == nullptr || is_open > 1 ||
      dropdown->role != PLAINROOT_UI_WIDGET_DROPDOWN ||
      !plainroot::ui::widgets::owns_widget(dropdown->owner, dropdown))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto* context = dropdown->owner;
  if (is_open != 0 && dropdown->children.empty())
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (is_open != 0 && context->open_menu != nullptr)
    plainroot::ui::widgets::menu_close_internal(context, true);
  if (is_open != 0 && context->open_dropdown != nullptr &&
      context->open_dropdown != dropdown) {
    if (context->scroll_drag_widget == context->open_dropdown) context->scroll_drag_widget = nullptr;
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
    if (context->scroll_drag_widget == dropdown) context->scroll_drag_widget = nullptr;
    dropdown->dropdown_open = next_open;
    if (next_open) {
      context->popup_prefix.clear();
      dropdown->scroll_y = 0.0F;
      dropdown->viewport_bounds = {};
      dropdown->popup_follow_focus = true;
      context->open_dropdown = dropdown;
    } else if (context->open_dropdown == dropdown)
      context->open_dropdown = nullptr;
    if (!next_open && context->focused != dropdown &&
        context->focused != nullptr && context->focused->parent == dropdown)
      context->focused = dropdown;
    plainroot::ui::widgets::mark_dirty(context);
  }
  return PLAINROOT_UI_RESULT_OK;
}

namespace plainroot::ui::widgets {

bool dropdown_contains_point_internal(const plainroot_ui_widget* dropdown,
                                      float x, float y) {
  if (dropdown == nullptr || dropdown->role != PLAINROOT_UI_WIDGET_DROPDOWN)
    return false;
  if (contains(dropdown->bounds, x, y)) return true;
  return dropdown->dropdown_open && contains(dropdown->viewport_bounds, x, y);
}

plainroot_ui_widget* dropdown_hit_option_internal(plainroot_ui_widget* root,
                                                float x, float y) {
  if (root == nullptr) return nullptr;
  if (root->role == PLAINROOT_UI_WIDGET_DROPDOWN && root->dropdown_open &&
      contains(root->viewport_bounds, x, y)) {
    for (auto option = root->children.rbegin();
         option != root->children.rend(); ++option)
      if (contains((*option)->bounds, x, y)) return *option;
  }
  for (auto child = root->children.rbegin(); child != root->children.rend();
       ++child)
    if (auto* hit = dropdown_hit_option_internal(*child, x, y)) return hit;
  return nullptr;
}

bool dropdown_handle_key_internal(plainroot_ui_context* context, uint32_t key) {
  if (context == nullptr) return false;
  auto* focused = context->focused;
  auto* dropdown = context->open_dropdown;
  if (key == PLAINROOT_UI_KEY_ESCAPE && dropdown != nullptr) {
    (void)plainroot_ui_dropdown_set_open_v1(dropdown, 0);
    context->focused = dropdown;
    return true;
  }
  if (focused != nullptr && focused->parent != nullptr &&
      focused->parent->role == PLAINROOT_UI_WIDGET_DROPDOWN &&
      focused->parent == dropdown) {
    if (key == PLAINROOT_UI_KEY_ENTER || key == PLAINROOT_UI_KEY_SPACE) {
      dropdown_select_option_internal(focused);
      return true;
    }
    if (key == PLAINROOT_UI_KEY_HOME || key == PLAINROOT_UI_KEY_END) {
      context->focused = key == PLAINROOT_UI_KEY_HOME
          ? dropdown->children.front() : dropdown->children.back();
      dropdown->popup_follow_focus = true;
      mark_dirty(context);
      return true;
    }
    if (key == PLAINROOT_UI_KEY_UP || key == PLAINROOT_UI_KEY_LEFT ||
        key == PLAINROOT_UI_KEY_DOWN || key == PLAINROOT_UI_KEY_RIGHT) {
      const auto current = std::find(dropdown->children.begin(),
                                     dropdown->children.end(), focused);
      if (current == dropdown->children.end() || dropdown->children.empty())
        return true;
      const size_t index =
          static_cast<size_t>(current - dropdown->children.begin());
      const size_t count = dropdown->children.size();
      const bool backwards = key == PLAINROOT_UI_KEY_UP ||
                             key == PLAINROOT_UI_KEY_LEFT;
      context->focused = dropdown->children[
          backwards ? (index + count - 1) % count : (index + 1) % count];
      dropdown->popup_follow_focus = true;
      mark_dirty(context);
      return true;
    }
    return false;
  }
  if (focused == nullptr || focused->role != PLAINROOT_UI_WIDGET_DROPDOWN)
    return false;
  const bool opening_key = key == PLAINROOT_UI_KEY_ENTER ||
      key == PLAINROOT_UI_KEY_SPACE || key == PLAINROOT_UI_KEY_UP ||
      key == PLAINROOT_UI_KEY_DOWN;
  if (!opening_key) return false;
  const bool prefer_last = key == PLAINROOT_UI_KEY_UP;
  if (!focused->dropdown_open)
    (void)plainroot_ui_dropdown_set_open_v1(focused, 1);
  focused->popup_follow_focus = true;
  mark_dirty(context);
  if (focused->has_selected_value) {
    const auto selected = std::find_if(
        focused->children.begin(), focused->children.end(),
        [focused](const plainroot_ui_widget* option) {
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

void dropdown_select_option_internal(plainroot_ui_widget* option) {
  if (option == nullptr || option->role != PLAINROOT_UI_WIDGET_LIST_BOX_OPTION ||
      option->parent == nullptr ||
      option->parent->role != PLAINROOT_UI_WIDGET_DROPDOWN)
    return;
  auto* dropdown = option->parent;
  const bool changed = !dropdown->has_selected_value ||
                       dropdown->selected_value != option->radio_value;
  if (set_dropdown_value(dropdown, option->radio_value, false) !=
      PLAINROOT_UI_RESULT_OK)
    return;
  (void)plainroot_ui_dropdown_set_open_v1(dropdown, 0);
  if (changed)
    plainroot::ui::widgets::notify_value_changed_internal(dropdown);
}

}  // namespace plainroot::ui::widgets
