#include "widgets_internal.hpp"
#include "widget_tree_view_internal.hpp"

#include <algorithm>
#include <cmath>
#include <new>

namespace {

bool is_menu(const plainroot_ui_widget *widget) {
  return widget != nullptr && widget->role == PLAINROOT_UI_WIDGET_MENU &&
         plainroot::ui::widgets::owns_widget(widget->owner, widget);
}

bool is_menu_item(const plainroot_ui_widget *widget) {
  return widget != nullptr &&
         widget->role == PLAINROOT_UI_WIDGET_MENU_ITEM &&
         plainroot::ui::widgets::owns_widget(widget->owner, widget);
}

plainroot_ui_widget *menu_root(plainroot_ui_widget *menu) {
  while (menu != nullptr && menu->menu_parent != nullptr)
    menu = menu->menu_parent;
  return menu;
}

bool is_menu_descendant(const plainroot_ui_widget *menu,
                        const plainroot_ui_widget *ancestor) {
  for (auto *current = menu; current != nullptr;
       current = current->menu_parent)
    if (current == ancestor) return true;
  return false;
}

float menu_content_height(const plainroot_ui_widget *menu) {
  float height = 0.0F;
  if (menu == nullptr) return height;
  for (const auto *item : menu->children)
    height += plainroot::ui::widgets::natural_size_internal(item).height;
  return height;
}

float menu_max_scroll(const plainroot_ui_widget *menu) {
  return std::max(0.0F, menu_content_height(menu) - menu->bounds.height);
}

void reset_menu_bounds(plainroot_ui_widget *menu) {
  if (menu == nullptr) return;
  menu->bounds = plainroot_ui_rect_v1{sizeof(plainroot_ui_rect_v1), 0.0F,
                                      0.0F, 0.0F, 0.0F};
}

plainroot_ui_widget *next_enabled(plainroot_ui_widget *menu,
                                  plainroot_ui_widget *current,
                                  bool backwards) {
  if (menu == nullptr || menu->children.empty()) return nullptr;
  auto index = std::find(menu->children.begin(), menu->children.end(), current);
  size_t at = index == menu->children.end()
      ? (backwards ? menu->children.size() : static_cast<size_t>(-1))
      : static_cast<size_t>(index - menu->children.begin());
  for (size_t step = 0; step < menu->children.size(); ++step) {
    if (backwards)
      at = at == 0 || at > menu->children.size() ? menu->children.size() - 1
                                                 : at - 1;
    else
      at = at >= menu->children.size() - 1 ? 0 : at + 1;
    auto *candidate = menu->children[at];
    if (candidate->role == PLAINROOT_UI_WIDGET_MENU_ITEM && candidate->enabled)
      return candidate;
  }
  return nullptr;
}

} // namespace

namespace plainroot::ui::widgets {

void set_menu_radio_selection_internal(plainroot_ui_widget* item,
                                       bool selected) {
  if (item == nullptr || !item->menu_item_radio) return;
  auto* context = item->owner;
  const auto update = [context, item, selected](plainroot_ui_widget* candidate) {
    if (candidate->role != PLAINROOT_UI_WIDGET_MENU_ITEM ||
        !candidate->menu_item_radio)
      return false;
    const bool next = candidate == item ? selected
        : selected ? false : candidate->menu_item_selected;
    if (candidate->menu_item_selected == next) return false;
    candidate->menu_item_selected = next;
    queue_accessibility_change_internal(
        context, candidate->accessibility_id,
        PLAINROOT_UI_ACCESSIBILITY_CHANGE_STATE);
    return true;
  };
  bool changed = false;
  if (item->parent == nullptr) {
    changed = update(item);
  } else {
    for (auto* candidate : item->parent->children)
      changed = update(candidate) || changed;
  }
  if (changed) mark_dirty(context);
}

} // namespace plainroot::ui::widgets

extern "C" plainroot_ui_widget *
plainroot_ui_menu_create_v1(plainroot_ui_context *context,
                            plainroot_ui_widget *anchor, float flex_weight) {
  if (context == nullptr ||
      (anchor != nullptr &&
       !plainroot::ui::widgets::owns_widget(context, anchor)))
    return nullptr;
  auto *menu = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_MENU, flex_weight);
  if (menu == nullptr) return nullptr;
  menu->axis = PLAINROOT_UI_AXIS_VERTICAL;
  menu->menu_anchor = anchor;
  menu->corner_radius_override = 4.0F;
  return menu;
}

extern "C" plainroot_ui_widget *plainroot_ui_menu_item_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, float flex_weight,
    plainroot_ui_button_activated_fn activated, void *user_data) {
  if (context == nullptr || (label_length != 0 && label_utf8 == nullptr))
    return nullptr;
  auto *item = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_MENU_ITEM, flex_weight);
  if (item == nullptr) return nullptr;
  try {
    if (plainroot::ui::widgets::set_widget_text_internal(
            item, std::string(label_utf8 == nullptr ? "" : label_utf8,
                              label_length)) != PLAINROOT_UI_RESULT_OK)
      return nullptr;
    item->callback = activated;
    item->callback_data = user_data;
    item->padding_left = 16.0F;
    item->padding_right = 16.0F;
    item->padding_top = 8.0F;
    item->padding_bottom = 8.0F;
    item->corner_radius_override = 4.0F;
    return item;
  } catch (...) {
    return nullptr;
  }
}

extern "C" plainroot_ui_widget *
plainroot_ui_menu_check_item_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, uint32_t checked, float flex_weight,
    plainroot_ui_button_activated_fn activated, void *user_data) {
  if (checked > 1) return nullptr;
  auto *item = plainroot_ui_menu_item_create_v1(
      context, label_utf8, label_length, flex_weight, activated, user_data);
  if (item == nullptr) return nullptr;
  item->menu_item_check = true;
  item->checked = checked != 0;
  item->padding_left = 40.0F;
  return item;
}

extern "C" plainroot_ui_widget *
plainroot_ui_menu_radio_item_create_v1(
    plainroot_ui_context *context, const char *label_utf8,
    uint32_t label_length, uint32_t selected, float flex_weight,
    plainroot_ui_button_activated_fn activated, void *user_data) {
  if (selected > 1) return nullptr;
  auto *item = plainroot_ui_menu_item_create_v1(
      context, label_utf8, label_length, flex_weight, activated, user_data);
  if (item == nullptr) return nullptr;
  item->menu_item_radio = true;
  item->menu_item_selected = selected != 0;
  item->padding_left = 40.0F;
  return item;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_menu_radio_item_get_selected_v1(
    const plainroot_ui_widget *item, uint32_t *selected) {
  if (!is_menu_item(item) || !item->menu_item_radio || selected == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *selected = item->menu_item_selected ? 1U : 0U;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_menu_radio_item_set_selected_v1(
    plainroot_ui_widget *item, uint32_t selected) {
  if (!is_menu_item(item) || !item->menu_item_radio || selected > 1)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot::ui::widgets::set_menu_radio_selection_internal(
      item, selected != 0);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_widget *
plainroot_ui_menu_separator_create_v1(plainroot_ui_context *context,
                                      float flex_weight) {
  auto *separator = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_MENU_SEPARATOR, flex_weight);
  if (separator != nullptr) {
    separator->padding_top = 8.0F;
    separator->padding_bottom = 8.0F;
  }
  return separator;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_menu_item_set_submenu_v1(plainroot_ui_widget *item,
                                      plainroot_ui_widget *submenu) {
  if (!is_menu_item(item) || item->parent == nullptr ||
      item->parent->role != PLAINROOT_UI_WIDGET_MENU)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (item->menu_submenu == submenu) return PLAINROOT_UI_RESULT_OK;
  if (submenu != nullptr &&
      (!is_menu(submenu) || submenu->owner != item->owner ||
       submenu == item->parent || submenu->menu_open ||
       (submenu->menu_parent_item != nullptr &&
        submenu->menu_parent_item != item)))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (submenu != nullptr) {
    for (auto *ancestor = item->parent; ancestor != nullptr;
         ancestor = ancestor->menu_parent)
      if (ancestor == submenu) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }
  auto *context = item->owner;
  if (item->menu_submenu != nullptr) {
    if (item->menu_submenu->menu_open && context->open_menu != nullptr &&
        is_menu_descendant(context->open_menu, item->menu_submenu))
      plainroot::ui::widgets::menu_close_internal(context, true);
    item->menu_submenu->menu_parent = nullptr;
    item->menu_submenu->menu_parent_item = nullptr;
    item->menu_submenu->menu_anchor = nullptr;
  }
  item->menu_submenu = submenu;
  if (submenu != nullptr) {
    submenu->menu_parent = item->parent;
    submenu->menu_parent_item = item;
    submenu->menu_anchor = item;
    submenu->menu_has_pointer_position = false;
    submenu->scroll_y = 0.0F;
  }
  plainroot::ui::widgets::mark_dirty(context);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_menu_set_max_height_v1(plainroot_ui_widget *menu,
                                    float max_height) {
  if (!is_menu(menu) || !std::isfinite(max_height) || max_height < 0.0F ||
      max_height > 1.0e7F)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  menu->menu_max_height = max_height;
  menu->scroll_y = std::clamp(menu->scroll_y, 0.0F, menu_max_scroll(menu));
  plainroot::ui::widgets::mark_dirty(menu->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_menu_set_owner_v1(plainroot_ui_widget *menu,
                               plainroot_ui_widget *owner) {
  if (!is_menu(menu) || menu->parent != nullptr || menu->pending_destroy ||
      menu->owner->root == menu || menu->owner->modal_root == menu ||
      (owner != nullptr &&
       (!plainroot::ui::widgets::owns_widget(menu->owner, owner) || owner->pending_destroy)))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (menu->menu_owner == owner) return PLAINROOT_UI_RESULT_OK;
  for (auto* ancestor = owner; ancestor != nullptr;
       ancestor = ancestor->parent ? ancestor->parent : ancestor->menu_owner)
    if (ancestor == menu) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    if (owner != nullptr) owner->owned_menus.push_back(menu);
    if (menu->menu_owner != nullptr) std::erase(menu->menu_owner->owned_menus, menu);
    menu->menu_owner = owner;
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" plainroot_ui_result_v1
plainroot_ui_menu_set_anchor_v1(plainroot_ui_widget *menu,
                                plainroot_ui_widget *anchor) {
  if (!is_menu(menu) || menu->menu_parent_item != nullptr ||
      (anchor != nullptr &&
       !plainroot::ui::widgets::owns_widget(menu->owner, anchor)) ||
      anchor == menu)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  menu->menu_anchor = anchor;
  menu->menu_has_pointer_position = false;
  plainroot::ui::widgets::mark_dirty(menu->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_menu_set_position_v1(plainroot_ui_widget *menu, float x, float y) {
  if (!is_menu(menu) || menu->menu_parent_item != nullptr ||
      !std::isfinite(x) || !std::isfinite(y) || std::abs(x) > 1.0e7F ||
      std::abs(y) > 1.0e7F)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  menu->menu_pointer_x = x;
  menu->menu_pointer_y = y;
  menu->menu_has_pointer_position = true;
  plainroot::ui::widgets::mark_dirty(menu->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_menu_get_open_v1(const plainroot_ui_widget *menu,
                              uint32_t *is_open) {
  if (!is_menu(menu) || is_open == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *is_open = menu->menu_open ? 1U : 0U;
  return PLAINROOT_UI_RESULT_OK;
}

namespace plainroot::ui::widgets {

void menu_close_internal(plainroot_ui_context *context, bool restore_anchor) {
  if (context == nullptr || context->open_menu == nullptr) return;
  auto *root = menu_root(context->open_menu);
  for (auto *menu = context->open_menu; menu != nullptr;
       menu = menu->menu_parent) {
    if (context->scroll_drag_widget == menu) context->scroll_drag_widget = nullptr;
    menu->menu_open = false;
  }
  context->open_menu = nullptr;
  if (context->hovered != nullptr &&
      context->hovered->role == PLAINROOT_UI_WIDGET_MENU_ITEM)
    context->hovered = nullptr;
  if (restore_anchor) {
    context->focused = root != nullptr && root->menu_anchor != nullptr
                           ? root->menu_anchor
                           : context->menu_focus_before;
    context->focused_link_run = static_cast<size_t>(-1);
  }
  context->menu_focus_before = nullptr;
  context->has_active_animations = true;
  context->tooltip_refresh_pending = true;
  mark_dirty(context);
}

void menu_close_deepest_internal(plainroot_ui_context *context) {
  if (context == nullptr || context->open_menu == nullptr) return;
  auto *menu = context->open_menu;
  if (menu->menu_parent == nullptr) {
    menu_close_internal(context, true);
    return;
  }
  if (context->scroll_drag_widget == menu) context->scroll_drag_widget = nullptr;
  menu->menu_open = false;
  context->popup_prefix.clear();
  context->open_menu = menu->menu_parent;
  context->focused = menu->menu_parent_item;
  context->focused_link_run = static_cast<size_t>(-1);
  context->has_active_animations = true;
  context->tooltip_refresh_pending = true;
  mark_dirty(context);
}

void menu_open_submenu_internal(plainroot_ui_context *context,
                                plainroot_ui_widget *item) {
  if (context == nullptr || !is_menu_item(item) || !item->enabled ||
      item->menu_submenu == nullptr || item->parent == nullptr ||
      item->parent->role != PLAINROOT_UI_WIDGET_MENU ||
      !item->parent->menu_open)
    return;
  if (context->open_menu != nullptr &&
      is_menu_descendant(context->open_menu, item->menu_submenu))
    return;
  auto *parent = item->parent;
  if (context->open_menu == nullptr ||
      !is_menu_descendant(context->open_menu, parent))
    return;
  while (context->open_menu != parent)
    menu_close_deepest_internal(context);
  auto *submenu = item->menu_submenu;
  submenu->menu_open = true;
  submenu->scroll_y = 0.0F;
  submenu->popup_follow_focus = true;
  reset_menu_bounds(submenu);
  context->popup_prefix.clear();
  context->open_menu = submenu;
  context->focused = next_enabled(submenu, nullptr, false);
  context->focused_link_run = static_cast<size_t>(-1);
  context->has_active_animations = true;
  context->tooltip_refresh_pending = true;
  mark_dirty(context);
}

void menu_hover_item_internal(plainroot_ui_context *context,
                              plainroot_ui_widget *item) {
  if (context == nullptr || !is_menu_item(item) || item->parent == nullptr ||
      !item->parent->menu_open || context->open_menu == nullptr ||
      !is_menu_descendant(context->open_menu, item->parent))
    return;
  if (item->menu_submenu != nullptr &&
      is_menu_descendant(context->open_menu, item->menu_submenu))
    return;
  while (context->open_menu != item->parent)
    menu_close_deepest_internal(context);
  if (item->menu_submenu != nullptr)
    menu_open_submenu_internal(context, item);
  else
    mark_dirty(context);
}

bool menu_contains_point_internal(const plainroot_ui_widget *menu, float x,
                                  float y) {
  if (menu == nullptr || menu->role != PLAINROOT_UI_WIDGET_MENU ||
      !menu->menu_open)
    return false;
  return x >= menu->bounds.x && y >= menu->bounds.y &&
         x < menu->bounds.x + menu->bounds.width &&
         y < menu->bounds.y + menu->bounds.height;
}

bool menu_chain_contains_point_internal(const plainroot_ui_context *context,
                                        float x, float y) {
  if (context == nullptr) return false;
  for (auto *menu = context->open_menu; menu != nullptr;
       menu = menu->menu_parent)
    if (menu_contains_point_internal(menu, x, y)) return true;
  return false;
}

plainroot_ui_widget *menu_hit_item_internal(plainroot_ui_widget *menu, float x,
                                            float y) {
  if (!menu_contains_point_internal(menu, x, y)) return nullptr;
  for (auto item = menu->children.rbegin(); item != menu->children.rend();
       ++item) {
    auto *candidate = *item;
    if (candidate->role == PLAINROOT_UI_WIDGET_MENU_ITEM &&
        candidate->enabled && x >= candidate->bounds.x &&
        y >= candidate->bounds.y &&
        x < candidate->bounds.x + candidate->bounds.width &&
        y < candidate->bounds.y + candidate->bounds.height)
      return candidate;
  }
  return nullptr;
}

plainroot_ui_widget *menu_hit_item_any_internal(
    const plainroot_ui_context *context, float x, float y) {
  if (context == nullptr) return nullptr;
  for (auto *menu = context->open_menu; menu != nullptr;
       menu = menu->menu_parent)
    if (auto *item = menu_hit_item_internal(menu, x, y)) return item;
  return nullptr;
}

bool menu_handle_scroll_internal(plainroot_ui_context *context, float x,
                                 float y, float delta_y) {
  if (context == nullptr || delta_y == 0.0F) return false;
  for (auto *menu = context->open_menu; menu != nullptr;
       menu = menu->menu_parent) {
    if (!menu_contains_point_internal(menu, x, y)) continue;
    const float maximum = menu_max_scroll(menu);
    if (maximum <= 0.0F) return true;
    const float next = std::clamp(menu->scroll_y + delta_y, 0.0F, maximum);
    if (next != menu->scroll_y) {
      menu->popup_follow_focus = false;
      menu->scroll_y = next;
      mark_dirty(context);
    }
    return true;
  }
  return false;
}

bool popup_handle_text_internal(plainroot_ui_context* context, const char* utf8,
                                uint32_t length) {
  auto* popup = context->open_menu ? context->open_menu : context->open_dropdown;
  if (!popup || !utf8 || length == 0 || length > 256 || popup->children.empty())
    return false;
  auto folded = tree_view_detail::fold_utf8_internal(std::string(utf8, length));
  if (folded.empty()) return false;
  const auto now = std::chrono::steady_clock::now();
  auto& prefix = context->popup_prefix;
  const bool extend = now < context->popup_prefix_deadline &&
                      !prefix.empty() && prefix != folded && prefix.size() + folded.size() <= 256;
  if (!extend) prefix.clear();
  prefix += folded;
  context->popup_prefix_deadline = now + std::chrono::milliseconds(750);
  const auto& rows = popup->children;
  auto current = std::find(rows.begin(), rows.end(), context->focused);
  size_t index = current == rows.end() ? 0 :
      (static_cast<size_t>(current - rows.begin()) + (extend ? 0 : 1)) % rows.size();
  for (size_t n = 0; n < rows.size(); ++n, index = (index + 1) % rows.size()) {
    auto* row = rows[index];
    if (row->role == PLAINROOT_UI_WIDGET_MENU_SEPARATOR || !row->enabled ||
        !row->presence_visible || row->pending_destroy ||
        !tree_view_detail::fold_utf8_internal(row->text).starts_with(prefix))
      continue;
    if (context->focused != row) {
      if (context->focused)
        queue_accessibility_change_internal(context, context->focused->accessibility_id,
                                            PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS);
      context->focused = row;
      queue_accessibility_change_internal(context, row->accessibility_id,
                                          PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS);
    }
    popup->popup_follow_focus = true;
    context->pointer_modality = false;
    mark_dirty(context);
    break;
  }
  return true;
}

bool menu_handle_key_internal(plainroot_ui_context *context, uint32_t key) {
  if (context == nullptr || context->open_menu == nullptr) return false;
  auto *menu = context->open_menu;
  if (key == PLAINROOT_UI_KEY_ESCAPE) {
    menu_close_deepest_internal(context);
    return true;
  }
  if (key == PLAINROOT_UI_KEY_HOME || key == PLAINROOT_UI_KEY_END) {
    auto *current = key == PLAINROOT_UI_KEY_HOME
        ? next_enabled(menu, nullptr, false)
        : next_enabled(menu, nullptr, true);
    if (current != nullptr) {
      context->focused = current;
      menu->popup_follow_focus = true;
    }
    mark_dirty(context);
    return true;
  }
  if (key == PLAINROOT_UI_KEY_UP || key == PLAINROOT_UI_KEY_DOWN) {
    auto *next = next_enabled(menu, context->focused,
                              key == PLAINROOT_UI_KEY_UP);
    if (next != nullptr) {
      context->focused = next;
      menu->popup_follow_focus = true;
    }
    mark_dirty(context);
    return true;
  }
  const bool rtl = text_direction_internal(menu) == PLAINROOT_UI_TEXT_RTL;
  const uint32_t open_key = rtl ? PLAINROOT_UI_KEY_LEFT : PLAINROOT_UI_KEY_RIGHT;
  const uint32_t close_key = rtl ? PLAINROOT_UI_KEY_RIGHT : PLAINROOT_UI_KEY_LEFT;
  if (key == close_key && menu->menu_parent != nullptr) {
    menu_close_deepest_internal(context);
    return true;
  }
  if (key == open_key && context->focused != nullptr &&
      context->focused->parent == menu &&
      context->focused->menu_submenu != nullptr) {
    menu_open_submenu_internal(context, context->focused);
    return true;
  }
  return false;
}

} // namespace plainroot::ui::widgets

extern "C" plainroot_ui_result_v1
plainroot_ui_menu_set_click_through_v1(plainroot_ui_widget *menu, uint32_t enabled) {
  if (!is_menu(menu) || enabled > 1U) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  menu->menu_click_through = enabled != 0;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_menu_set_open_v1(plainroot_ui_widget *menu, uint32_t is_open) {
  if (!is_menu(menu) || is_open > 1U)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto *context = menu->owner;
  const bool open = is_open != 0;
  if (open && std::none_of(menu->children.begin(), menu->children.end(),
                           [](const plainroot_ui_widget *item) {
                             return item->role ==
                                        PLAINROOT_UI_WIDGET_MENU_ITEM &&
                                    item->enabled;
                           }))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (open && context->open_dropdown != nullptr)
    (void)plainroot_ui_dropdown_set_open_v1(context->open_dropdown, 0);
  if (menu->menu_parent != nullptr) {
    if (open) {
      if (!menu->menu_parent->menu_open ||
          menu->menu_parent_item == nullptr ||
          menu->menu_parent_item->menu_submenu != menu)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      plainroot::ui::widgets::menu_open_submenu_internal(
          context, menu->menu_parent_item);
      return context->open_menu != nullptr &&
                     is_menu_descendant(context->open_menu, menu)
                 ? PLAINROOT_UI_RESULT_OK
                 : PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
    if (menu->menu_open && context->open_menu != nullptr &&
        is_menu_descendant(context->open_menu, menu)) {
      while (context->open_menu != menu->menu_parent &&
             is_menu_descendant(context->open_menu, menu))
        plainroot::ui::widgets::menu_close_deepest_internal(context);
      if (menu->menu_open)
        plainroot::ui::widgets::menu_close_deepest_internal(context);
    }
    return PLAINROOT_UI_RESULT_OK;
  }
  if (open && menu->menu_open && context->open_menu != nullptr &&
      is_menu_descendant(context->open_menu, menu))
    return PLAINROOT_UI_RESULT_OK;
  if (open && context->open_menu != nullptr && context->open_menu != menu)
    plainroot::ui::widgets::menu_close_internal(context, false);
  if (menu->menu_open == open && (!open || context->open_menu == menu))
    return PLAINROOT_UI_RESULT_OK;
  if (!open && context->open_menu != nullptr &&
      is_menu_descendant(context->open_menu, menu)) {
    plainroot::ui::widgets::menu_close_internal(context, true);
    return PLAINROOT_UI_RESULT_OK;
  }
  if (open) context->menu_focus_before = context->focused;
  menu->menu_open = open;
  if (open) {
    menu->scroll_y = 0.0F;
    menu->popup_follow_focus = true;
    reset_menu_bounds(menu);
    context->popup_prefix.clear();
    context->open_menu = menu;
  } else if (context->open_menu == menu) {
    context->open_menu = nullptr;
  }
  if (open) {
    context->focused = next_enabled(menu, nullptr, false);
    context->focused_link_run = static_cast<size_t>(-1);
  } else {
    context->focused = menu->menu_anchor != nullptr
                           ? menu->menu_anchor
                           : context->menu_focus_before;
    context->menu_focus_before = nullptr;
  }
  context->has_active_animations = true;
  context->tooltip_refresh_pending = true;
  plainroot::ui::widgets::mark_dirty(context);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_widget_set_tooltip_v1(plainroot_ui_widget *widget,
                                   const char *utf8, uint32_t utf8_length) {
  if (widget == nullptr || (utf8_length != 0 && utf8 == nullptr) ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::string next(utf8 == nullptr ? "" : utf8, utf8_length);
    plainroot_render_text_layout *layout = nullptr;
    plainroot_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    if (!next.empty()) {
      const auto result = plainroot::ui::widgets::make_text_layout(
          widget->owner, next, widget->owner->text_context, &layout, &metrics,
          plainroot::ui::widgets::text_direction_internal(widget));
      if (result != PLAINROOT_UI_RESULT_OK) return result;
    }
    plainroot_render_text_layout_destroy(widget->tooltip_layout);
    widget->tooltip_layout = layout;
    widget->tooltip_metrics = metrics;
    widget->tooltip_text = std::move(next);
    plainroot_render_text_paragraph_layout_destroy(
        widget->tooltip_supporting_layout);
    widget->tooltip_supporting_layout = nullptr;
    widget->tooltip_supporting_metrics = {};
    widget->tooltip_supporting_metrics.struct_size =
        sizeof(widget->tooltip_supporting_metrics);
    widget->tooltip_supporting_text.clear();
    if (widget->owner->hovered == widget || widget->owner->focused == widget) {
      widget->owner->has_active_animations = true;
      widget->owner->tooltip_refresh_pending = true;
    }
    if (widget->owner->tooltip_visible == widget)
      widget->owner->tooltip_visible = nullptr;
    plainroot::ui::widgets::mark_dirty(widget->owner);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc &) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" plainroot_ui_result_v1
plainroot_ui_widget_set_rich_tooltip_v1(
    plainroot_ui_widget *widget, const char *title_utf8,
    uint32_t title_length, const char *supporting_utf8,
    uint32_t supporting_length) {
  if (widget == nullptr || title_utf8 == nullptr || supporting_utf8 == nullptr ||
      title_length == 0 || supporting_length == 0 ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::string title(title_utf8, title_length);
    std::string supporting(supporting_utf8, supporting_length);
    plainroot_render_text_layout *title_layout = nullptr;
    plainroot_render_text_metrics_v1 title_metrics{};
    title_metrics.struct_size = sizeof(title_metrics);
    const auto title_result = plainroot::ui::widgets::make_text_layout(
        widget->owner, title, widget->owner->text_context, &title_layout,
        &title_metrics,
        plainroot::ui::widgets::text_direction_internal(widget));
    if (title_result != PLAINROOT_UI_RESULT_OK) return title_result;

    plainroot_render_text_run_v1 run{};
    run.struct_size = sizeof(run);
    run.utf8 = supporting.data();
    run.utf8_length = supporting_length;
    plainroot_render_text_paragraph_options_v1 options{};
    options.struct_size = sizeof(options);
    options.max_width = 280.0F;
    options.font_size = widget->owner->theme.font_size * 0.875F;
    options.line_spacing = 2.0F;
    options.direction =
        plainroot::ui::widgets::text_direction_internal(widget) ==
                PLAINROOT_UI_TEXT_RTL
            ? PLAINROOT_RENDER_TEXT_RTL
            : PLAINROOT_RENDER_TEXT_LTR;
    options.language = widget->owner->language.empty()
        ? nullptr : widget->owner->language.c_str();
    auto *supporting_layout = plainroot_render_text_paragraph_layout_create_v1(
        widget->owner->text_context, &options, &run, 1);
    if (supporting_layout == nullptr) {
      plainroot_render_text_layout_destroy(title_layout);
      return PLAINROOT_UI_RESULT_RENDER_ERROR;
    }
    plainroot_render_text_paragraph_metrics_v1 supporting_metrics{};
    supporting_metrics.struct_size = sizeof(supporting_metrics);
    if (!plainroot_render_text_paragraph_layout_metrics_v1(
            supporting_layout, &supporting_metrics)) {
      plainroot_render_text_layout_destroy(title_layout);
      plainroot_render_text_paragraph_layout_destroy(supporting_layout);
      return PLAINROOT_UI_RESULT_RENDER_ERROR;
    }

    plainroot_render_text_layout_destroy(widget->tooltip_layout);
    plainroot_render_text_paragraph_layout_destroy(
        widget->tooltip_supporting_layout);
    widget->tooltip_layout = title_layout;
    widget->tooltip_metrics = title_metrics;
    widget->tooltip_text = std::move(title);
    widget->tooltip_supporting_layout = supporting_layout;
    widget->tooltip_supporting_metrics = supporting_metrics;
    widget->tooltip_supporting_text = std::move(supporting);
    if (widget->owner->hovered == widget || widget->owner->focused == widget) {
      widget->owner->has_active_animations = true;
      widget->owner->tooltip_refresh_pending = true;
    }
    if (widget->owner->tooltip_visible == widget)
      widget->owner->tooltip_visible = nullptr;
    plainroot::ui::widgets::mark_dirty(widget->owner);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc &) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}
