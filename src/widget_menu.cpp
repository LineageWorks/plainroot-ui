#include "widgets_internal.hpp"

#include <algorithm>
#include <cmath>
#include <new>

namespace {

bool is_menu(const plainroot_ui_widget *widget) {
  return widget != nullptr && widget->role == PLAINROOT_UI_WIDGET_MENU &&
         plainroot::ui::widgets::owns_widget(widget->owner, widget);
}

plainroot_ui_widget *next_enabled(plainroot_ui_widget *menu,
                                  plainroot_ui_widget *current,
                                  bool backwards) {
  if (menu == nullptr || menu->children.empty())
    return nullptr;
  auto index = std::find(menu->children.begin(), menu->children.end(), current);
  size_t at =
      index == menu->children.end()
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

extern "C" plainroot_ui_widget *
plainroot_ui_menu_create_v1(plainroot_ui_context *context,
                            plainroot_ui_widget *anchor, float flex_weight) {
  if (context == nullptr ||
      (anchor != nullptr &&
       !plainroot::ui::widgets::owns_widget(context, anchor)))
    return nullptr;
  auto *menu = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_MENU, flex_weight);
  if (menu == nullptr)
    return nullptr;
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
  if (item == nullptr)
    return nullptr;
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
plainroot_ui_menu_set_anchor_v1(plainroot_ui_widget *menu,
                                plainroot_ui_widget *anchor) {
  if (!is_menu(menu) ||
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
  if (!is_menu(menu) || !std::isfinite(x) || !std::isfinite(y) ||
      std::abs(x) > 1.0e7F || std::abs(y) > 1.0e7F)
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
  if (context == nullptr || context->open_menu == nullptr)
    return;
  auto *menu = context->open_menu;
  menu->menu_open = false;
  context->open_menu = nullptr;
  if (context->hovered != nullptr && context->hovered->parent == menu)
    context->hovered = nullptr;
  if (restore_anchor) {
    context->focused = menu->menu_anchor != nullptr
                           ? menu->menu_anchor
                           : context->menu_focus_before;
    context->focused_link_run = static_cast<size_t>(-1);
  }
  context->menu_focus_before = nullptr;
  context->has_active_animations = true;
  context->tooltip_refresh_pending = true;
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

plainroot_ui_widget *menu_hit_item_internal(plainroot_ui_widget *menu, float x,
                                            float y) {
  if (!menu_contains_point_internal(menu, x, y))
    return nullptr;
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

bool menu_handle_key_internal(plainroot_ui_context *context, uint32_t key) {
  if (context == nullptr || context->open_menu == nullptr)
    return false;
  auto *menu = context->open_menu;
  if (key == PLAINROOT_UI_KEY_ESCAPE) {
    menu_close_internal(context, true);
    return true;
  }
  if (key == PLAINROOT_UI_KEY_HOME || key == PLAINROOT_UI_KEY_END) {
    auto current = key == PLAINROOT_UI_KEY_HOME
                       ? next_enabled(menu, nullptr, false)
                       : next_enabled(menu, nullptr, true);
    if (current != nullptr)
      context->focused = current;
    mark_dirty(context);
    return true;
  }
  if (key == PLAINROOT_UI_KEY_UP || key == PLAINROOT_UI_KEY_DOWN) {
    auto *next =
        next_enabled(menu, context->focused, key == PLAINROOT_UI_KEY_UP);
    if (next != nullptr)
      context->focused = next;
    mark_dirty(context);
    return true;
  }
  return false;
}

} // namespace plainroot::ui::widgets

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
  if (open && context->open_menu != nullptr && context->open_menu != menu)
    plainroot::ui::widgets::menu_close_internal(context, true);
  if (menu->menu_open == open && (!open || context->open_menu == menu))
    return PLAINROOT_UI_RESULT_OK;
  if (!open && context->open_menu == menu) {
    plainroot::ui::widgets::menu_close_internal(context, true);
    return PLAINROOT_UI_RESULT_OK;
  }
  if (open)
    context->menu_focus_before = context->focused;
  menu->menu_open = open;
  if (open)
    context->open_menu = menu;
  else if (context->open_menu == menu)
    context->open_menu = nullptr;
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
      if (result != PLAINROOT_UI_RESULT_OK)
        return result;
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
    if (title_result != PLAINROOT_UI_RESULT_OK)
      return title_result;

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
