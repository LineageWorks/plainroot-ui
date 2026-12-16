#include "widgets_internal.hpp"
#include "widget_custom_input_internal.hpp"
#include "widget_text_area_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace {

constexpr float kScrollThumbMinimum = 24.0F;

bool contains(const plainroot_ui_rect_v1& bounds, float x, float y) {
  return x >= bounds.x && y >= bounds.y &&
         x < bounds.x + bounds.width && y < bounds.y + bounds.height;
}

plainroot_ui_widget* deepest_widget_at(plainroot_ui_widget* widget,
                                     float x, float y) {
  if (widget == nullptr || !contains(widget->bounds, x, y)) return nullptr;
  if (widget->role == PLAINROOT_UI_WIDGET_SCROLL_AREA &&
      !contains(widget->viewport_bounds, x, y))
    return widget;
  plainroot::ui::widgets::scroll_unproject_point_internal(widget, x, y);
  for (auto child = widget->children.rbegin(); child != widget->children.rend();
       ++child) {
    if (auto* hit = deepest_widget_at(*child, x, y)) return hit;
  }
  return widget;
}

float clamp_scroll(float offset, float content_extent, float viewport_extent) {
  return std::clamp(offset, 0.0F,
                    std::max(0.0F, content_extent - viewport_extent));
}

}  // namespace

namespace plainroot::ui::widgets {

void scroll_project_rect_internal(const plainroot_ui_widget* area,
                                  plainroot_ui_rect_v1& rect) {
  if (area->content_scale == 1.0F || area->children.empty()) return;
  const auto& origin = area->children.front()->bounds;
  rect.x = origin.x + (rect.x - origin.x) * area->content_scale;
  rect.y = origin.y + (rect.y - origin.y) * area->content_scale;
  rect.width *= area->content_scale;
  rect.height *= area->content_scale;
}

void scroll_unproject_point_internal(const plainroot_ui_widget* area,
                                     float& x, float& y) {
  if (area->content_scale == 1.0F || area->children.empty()) return;
  const auto& origin = area->children.front()->bounds;
  x = origin.x + (x - origin.x) / area->content_scale;
  y = origin.y + (y - origin.y) / area->content_scale;
}

plainroot_ui_event_v1 local_pointer_event_internal(
    const plainroot_ui_widget* widget, const plainroot_ui_event_v1& event) {
  if (widget == nullptr || widget->parent == nullptr) return event;
  auto local = local_pointer_event_internal(widget->parent, event);
  scroll_unproject_point_internal(widget->parent, local.x, local.y);
  return local;
}

void scroll_area_by_internal(plainroot_ui_widget* widget, float dx, float dy) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_SCROLL_AREA)
    return;
  const float next_x = clamp_scroll(
      widget->scroll_x + dx, widget->content_bounds.width,
      widget->viewport_bounds.width);
  const float next_y = clamp_scroll(
      widget->scroll_y + dy, widget->content_bounds.height,
      widget->viewport_bounds.height);
  if (next_x == widget->scroll_x && next_y == widget->scroll_y) return;
  if (next_x != widget->scroll_x) widget->scroll_to_horizontal_end = false;
  widget->scroll_x = next_x;
  widget->scroll_y = next_y;
  mark_dirty(widget->owner);
}

bool scroll_area_keep_visible_internal(plainroot_ui_context* context,
                                       plainroot_ui_widget* widget) {
  if (context == nullptr || widget == nullptr) return false;
  // Keep the requested descendant visible through every scroll viewport.
  // Using each ancestor's immediate child here can scroll a sidebar all the
  // way to the bottom when that child is a tall content container.
  auto target_bounds = widget->bounds;
  const bool table_header = widget->role == PLAINROOT_UI_WIDGET_TABLE &&
                            widget->table_sort_changed != nullptr &&
                            !context->pointer_modality;
  if (table_header) {
    try {
      target_bounds = table_column_bounds_internal(widget, widget->table_keyboard_column);
    } catch (...) {
      return false;
    }
    if (target_bounds.width <= 0.0F || target_bounds.height <= 0.0F) return false;
  }
  bool changed = false;
  for (auto* parent = widget->parent; parent != nullptr;
       parent = parent->parent) {
    if (parent->role != PLAINROOT_UI_WIDGET_SCROLL_AREA) continue;
    scroll_project_rect_internal(parent, target_bounds);
    const float old_scroll_x = parent->scroll_x;
    const float old_scroll_y = parent->scroll_y;
    const bool rtl = text_direction_internal(parent) == PLAINROOT_UI_TEXT_RTL;
    const float horizontal_direction = rtl ? 1.0F : -1.0F;
    // Descendant bounds still reflect the last layout when several inputs
    // change the scroll offset before the next frame.
    target_bounds.x += horizontal_direction * (old_scroll_x - parent->laid_out_scroll_x);
    target_bounds.y -= old_scroll_y - parent->laid_out_scroll_y;
    const auto reveal_delta = [table_header](float start, float end) {
      if (table_header)
        return std::clamp(0.0F, std::min(start, end), std::max(start, end));
      return start < 0.0F ? start : std::max(0.0F, end);
    };
    const auto& viewport = parent->viewport_bounds;
    const float dx = reveal_delta(target_bounds.x - viewport.x,
        target_bounds.x + target_bounds.width - (viewport.x + viewport.width));
    const float dy = reveal_delta(target_bounds.y - viewport.y,
        target_bounds.y + target_bounds.height - (viewport.y + viewport.height));
    scroll_area_by_internal(parent, -horizontal_direction * dx, dy);
    changed = changed || parent->scroll_x != old_scroll_x || parent->scroll_y != old_scroll_y;
    target_bounds.x += horizontal_direction * (parent->scroll_x - old_scroll_x);
    target_bounds.y -= parent->scroll_y - old_scroll_y;
  }
  return changed;
}

float scroll_area_thumb_height_internal(const plainroot_ui_widget* widget) {
  if (widget == nullptr ||
      widget->content_bounds.height <= widget->viewport_bounds.height ||
      widget->viewport_bounds.height <= 2.0F * kScrollBarEndMargin)
    return 0.0F;
  const float track_height =
      widget->viewport_bounds.height - 2.0F * kScrollBarEndMargin;
  return std::min(track_height, std::max(
      kScrollThumbMinimum,
      track_height * widget->viewport_bounds.height /
          widget->content_bounds.height));
}

float scroll_area_thumb_top_internal(const plainroot_ui_widget* widget) {
  const float thumb_height = scroll_area_thumb_height_internal(widget);
  const float track_height = std::max(
      0.0F, widget->viewport_bounds.height - 2.0F * kScrollBarEndMargin);
  const float travel = std::max(0.0F, track_height - thumb_height);
  const float max_scroll = std::max(
      0.0F, widget->content_bounds.height - widget->viewport_bounds.height);
  return widget->viewport_bounds.y + kScrollBarEndMargin +
      (max_scroll > 0.0F ? widget->scroll_y / max_scroll * travel : 0.0F);
}

bool popup_scroll_pointer_internal(plainroot_ui_context* context, const plainroot_ui_event_v1& event) {
  auto* popup = context->scroll_drag_widget;
  if (popup && popup->role != PLAINROOT_UI_WIDGET_MENU && popup->role != PLAINROOT_UI_WIDGET_DROPDOWN)
    return false;
  if (event.type == PLAINROOT_UI_EVENT_POINTER_DOWN) {
    popup = context->open_dropdown ? context->open_dropdown : context->open_menu;
    while (popup && !contains(popup->viewport_bounds, event.x, event.y))
      popup = popup->menu_parent;
    if (!popup) return false;
    const auto& rect = popup->viewport_bounds;
    const bool rtl = text_direction_internal(popup) == PLAINROOT_UI_TEXT_RTL;
    const float thumb = scroll_area_thumb_height_internal(popup);
    if (thumb <= 0 || (rtl ? event.x >= rect.x + 12 : event.x < rect.x + rect.width - 12))
      return false;
    const float top = scroll_area_thumb_top_internal(popup);
    context->scroll_drag_grab_offset = event.y >= top && event.y < top + thumb
        ? event.y - top : thumb * 0.5F;
    context->scroll_drag_widget = popup;
    context->pressed = nullptr;
    popup->popup_follow_focus = false;
  } else if (!popup) {
    return false;
  }
  if (event.type == PLAINROOT_UI_EVENT_POINTER_UP)
    context->scroll_drag_widget = nullptr;
  if (!popup->menu_open && !popup->dropdown_open) {
    context->scroll_drag_widget = nullptr;
    return true;
  }
  const auto& rect = popup->viewport_bounds;
  const float travel = rect.height - 2 * kScrollBarEndMargin - scroll_area_thumb_height_internal(popup);
  if (travel > 0) {
    const float position = event.y - context->scroll_drag_grab_offset - rect.y - kScrollBarEndMargin;
    popup->scroll_y = std::clamp(position / travel, 0.0F, 1.0F) *
        std::max(0.0F, popup->content_bounds.height - rect.height);
    mark_dirty(context);
  }
  return true;
}

float scroll_area_thumb_width_internal(const plainroot_ui_widget* widget) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_SCROLL_AREA ||
      widget->content_bounds.width <= widget->viewport_bounds.width ||
      widget->viewport_bounds.width <= 2.0F * kScrollBarEndMargin)
    return 0.0F;
  const float track_width =
      widget->viewport_bounds.width - 2.0F * kScrollBarEndMargin;
  return std::min(track_width, std::max(
      kScrollThumbMinimum,
      track_width * widget->viewport_bounds.width /
          widget->content_bounds.width));
}

float scroll_area_thumb_left_internal(const plainroot_ui_widget* widget) {
  const float thumb_width = scroll_area_thumb_width_internal(widget);
  const float track_width = std::max(
      0.0F, widget->viewport_bounds.width - 2.0F * kScrollBarEndMargin);
  const float travel = std::max(0.0F, track_width - thumb_width);
  const float max_scroll = std::max(
      0.0F, widget->content_bounds.width - widget->viewport_bounds.width);
  const float ratio = max_scroll > 0.0F
      ? widget->scroll_x / max_scroll : 0.0F;
  const bool rtl = text_direction_internal(widget) == PLAINROOT_UI_TEXT_RTL;
  return widget->viewport_bounds.x + kScrollBarEndMargin +
      (rtl ? (1.0F - ratio) : ratio) * travel;
}

bool scroll_area_viewport_contains_internal(const plainroot_ui_widget* widget,
                                            float x, float y) {
  return widget != nullptr && widget->role == PLAINROOT_UI_WIDGET_SCROLL_AREA &&
         contains(widget->viewport_bounds, x, y);
}

float text_area_thumb_height_internal(const plainroot_ui_widget* widget) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_TEXT_AREA ||
      widget->bounds.height <= 0.0F)
    return 0.0F;
  const auto visible = text_area_visible_rows_internal(widget);
  if (widget->text_lines.size() <= visible) return 0.0F;
  const float track_height =
      widget->bounds.height - 2.0F * kScrollBarEndMargin;
  if (track_height <= 0.0F) return 0.0F;
  return std::min(track_height, std::max(
      kScrollThumbMinimum,
      track_height * static_cast<float>(visible) /
          static_cast<float>(widget->text_lines.size())));
}

float text_area_thumb_top_internal(const plainroot_ui_widget* widget) {
  const float thumb_height = text_area_thumb_height_internal(widget);
  const float track_height =
      std::max(0.0F, widget->bounds.height - 2.0F * kScrollBarEndMargin);
  const float travel = std::max(0.0F, track_height - thumb_height);
  const auto visible = text_area_visible_rows_internal(widget);
  const size_t max_line = widget->text_lines.size() > visible
      ? widget->text_lines.size() - visible : 0;
  const float ratio = max_line > 0
      ? static_cast<float>(widget->first_visible_line) /
            static_cast<float>(max_line)
      : 0.0F;
  return widget->bounds.y + kScrollBarEndMargin + ratio * travel;
}

void scroll_area_set_from_pointer_internal(plainroot_ui_context* context,
                                           float pointer_x, float pointer_y) {
  if (context == nullptr || context->scroll_drag_widget == nullptr) return;
  auto* widget = context->scroll_drag_widget;
  if (context->scroll_drag_horizontal) {
    const float thumb_width = scroll_area_thumb_width_internal(widget);
    const float track_width = std::max(
        0.0F, widget->viewport_bounds.width - 2.0F * kScrollBarEndMargin);
    const float travel = track_width - thumb_width;
    const float max_scroll = std::max(
        0.0F, widget->content_bounds.width - widget->viewport_bounds.width);
    if (travel <= 0.0F || max_scroll <= 0.0F) return;
    const float left = std::clamp(
        pointer_x - context->scroll_drag_grab_offset,
        widget->viewport_bounds.x + kScrollBarEndMargin,
        widget->viewport_bounds.x + kScrollBarEndMargin + travel);
    float ratio =
        (left - widget->viewport_bounds.x - kScrollBarEndMargin) / travel;
    if (text_direction_internal(widget) == PLAINROOT_UI_TEXT_RTL)
      ratio = 1.0F - ratio;
    scroll_area_by_internal(widget, ratio * max_scroll - widget->scroll_x,
                            0.0F);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
    const float thumb_height = text_area_thumb_height_internal(widget);
    const float track_height = std::max(
        0.0F, widget->bounds.height - 2.0F * kScrollBarEndMargin);
    const float travel = track_height - thumb_height;
    const auto visible = text_area_visible_rows_internal(widget);
    const size_t max_line = widget->text_lines.size() > visible
        ? widget->text_lines.size() - visible : 0;
    if (travel <= 0.0F || max_line == 0) return;
    const float top = std::clamp(
        pointer_y - context->scroll_drag_grab_offset,
        widget->bounds.y + kScrollBarEndMargin,
        widget->bounds.y + kScrollBarEndMargin + travel);
    const float ratio =
        (top - widget->bounds.y - kScrollBarEndMargin) / travel;
    const size_t next = static_cast<size_t>(std::round(
        ratio * static_cast<float>(max_line)));
    if (next != widget->first_visible_line) {
      widget->first_visible_line = next;
      mark_dirty(context);
    }
    return;
  }
  const float thumb_height = scroll_area_thumb_height_internal(widget);
  const float track_height = std::max(
      0.0F, widget->viewport_bounds.height - 2.0F * kScrollBarEndMargin);
  const float travel = track_height - thumb_height;
  const float max_scroll = std::max(
      0.0F, widget->content_bounds.height - widget->viewport_bounds.height);
  if (travel <= 0.0F || max_scroll <= 0.0F) return;
  const float top = std::clamp(
      pointer_y - context->scroll_drag_grab_offset,
      widget->viewport_bounds.y + kScrollBarEndMargin,
      widget->viewport_bounds.y + kScrollBarEndMargin + travel);
  const float ratio =
      (top - widget->viewport_bounds.y - kScrollBarEndMargin) / travel;
  scroll_area_by_internal(widget, 0.0F, ratio * max_scroll - widget->scroll_y);
}

void scroll_area_page_internal(plainroot_ui_context* context,
                               plainroot_ui_widget* focused, float direction,
                               bool shift) {
  if (context == nullptr || focused == nullptr ||
      !std::isfinite(direction) || direction == 0.0F)
    return;
  for (auto* ancestor = focused; ancestor != nullptr;
       ancestor = ancestor->parent) {
    if (ancestor->role != PLAINROOT_UI_WIDGET_SCROLL_AREA) continue;
    const bool horizontal = ancestor->horizontal_scroll_only ||
        (ancestor->scroll_keyboard_navigation && shift && !ancestor->vertical_scroll_only);
    const auto& viewport = ancestor->viewport_bounds;
    const float step = direction * std::max(1.0F,
        (horizontal ? viewport.width : viewport.height) * 0.9F);
    const float before = horizontal ? ancestor->scroll_x : ancestor->scroll_y;
    scroll_area_by_internal(ancestor, horizontal ? step : 0.0F, horizontal ? 0.0F : step);
    if ((horizontal ? ancestor->scroll_x : ancestor->scroll_y) != before) return;
  }
}

}  // namespace plainroot::ui::widgets

extern "C" {

plainroot_ui_widget* plainroot_ui_scroll_area_create_v1(
    plainroot_ui_context* context, float viewport_width, float viewport_height,
    float flex_weight) {
  if (!std::isfinite(viewport_width) || viewport_width < 0.0F ||
      !std::isfinite(viewport_height) || viewport_height < 0.0F)
    return nullptr;
  auto* area = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_SCROLL_AREA, flex_weight);
  if (area != nullptr) {
    area->preferred_viewport_width = viewport_width;
    area->preferred_viewport_height = viewport_height;
  }
  return area;
}

plainroot_ui_widget* plainroot_ui_vertical_scroll_area_create_v1(
    plainroot_ui_context* context, float viewport_width, float viewport_height,
    float flex_weight) {
  auto* area = plainroot_ui_scroll_area_create_v1(
      context, viewport_width, viewport_height, flex_weight);
  if (area != nullptr) area->vertical_scroll_only = true;
  return area;
}

plainroot_ui_widget* plainroot_ui_horizontal_scroll_area_create_v1(
    plainroot_ui_context* context, float viewport_width, float flex_weight) {
  if (!std::isfinite(viewport_width) || viewport_width < 0.0F ||
      !std::isfinite(flex_weight) || flex_weight < 0.0F)
    return nullptr;
  auto* area = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_SCROLL_AREA, flex_weight);
  if (area != nullptr) {
    area->preferred_viewport_width = viewport_width;
    area->horizontal_scroll_only = true;
  }
  return area;
}

plainroot_ui_result_v1 plainroot_ui_scroll_area_set_keyboard_navigation_v1(
    plainroot_ui_widget* area, uint32_t enabled) {
  if (area == nullptr || area->role != PLAINROOT_UI_WIDGET_SCROLL_AREA ||
      !plainroot::ui::widgets::owns_widget(area->owner, area) || enabled > 1U)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool keyboard_navigation = enabled != 0;
  if (area->scroll_keyboard_navigation == keyboard_navigation) return PLAINROOT_UI_RESULT_OK;
  area->scroll_keyboard_navigation = keyboard_navigation;
  if (!keyboard_navigation && area->owner->focused == area &&
      area->input_callback == nullptr && area->text_input_callback == nullptr) {
    area->owner->focused = nullptr;
    plainroot::ui::widgets::queue_accessibility_change_internal(
        area->owner, area->accessibility_id, PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS);
  }
  plainroot::ui::widgets::mark_dirty(area->owner);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_scroll_area_set_viewport_width_v1(
    plainroot_ui_widget* area, float viewport_width) {
  if (area == nullptr || area->role != PLAINROOT_UI_WIDGET_SCROLL_AREA ||
      !plainroot::ui::widgets::owns_widget(area->owner, area) ||
      !std::isfinite(viewport_width) || viewport_width < 0.0F)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (area->preferred_viewport_width != viewport_width) {
    area->preferred_viewport_width = viewport_width;
    area->scroll_x = 0.0F;
    area->scroll_y = 0.0F;
    plainroot::ui::widgets::mark_dirty(area->owner);
  }
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_scroll_area_set_content_size_v1(
    plainroot_ui_widget* area, float width, float height) {
  if (area == nullptr || area->role != PLAINROOT_UI_WIDGET_SCROLL_AREA ||
      !plainroot::ui::widgets::owns_widget(area->owner, area) ||
      area->vertical_scroll_only || area->horizontal_scroll_only ||
      !std::isfinite(width) || !std::isfinite(height) ||
      !std::isfinite(width * area->fixed_content_scale) ||
      !std::isfinite(height * area->fixed_content_scale) ||
      width < 0.0F || height < 0.0F || (width == 0.0F) != (height == 0.0F))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (area->fixed_content_width == width && area->fixed_content_height == height)
    return PLAINROOT_UI_RESULT_OK;
  area->fixed_content_width = width;
  area->fixed_content_height = height;
  if (width == 0.0F) area->fixed_content_scale = 1.0F;
  area->scroll_x = 0.0F;
  area->scroll_y = 0.0F;
  plainroot::ui::widgets::mark_dirty(area->owner);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_scroll_area_set_content_scale_v1(
    plainroot_ui_widget* area, float scale) {
  if (area == nullptr || area->role != PLAINROOT_UI_WIDGET_SCROLL_AREA ||
      !plainroot::ui::widgets::owns_widget(area->owner, area) ||
      area->fixed_content_width <= 0.0F || !std::isfinite(scale) ||
      (scale != 0.0F && (scale < 0.0625F || scale > 4.0F)) ||
      !std::isfinite(area->fixed_content_width * scale) ||
      !std::isfinite(area->fixed_content_height * scale))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (area->fixed_content_scale != scale) {
    const float previous = area->owner->laid_out ? area->content_scale
        : area->fixed_content_scale;
    const float ratio = previous > 0.0F ? scale / previous : 0.0F;
    area->scroll_x *= ratio;
    area->scroll_y *= ratio;
    area->fixed_content_scale = scale;
    plainroot::ui::widgets::mark_dirty(area->owner);
  }
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_scroll_area_set_offset_v1(
    plainroot_ui_widget* area, float x, float y) {
  if (area == nullptr || area->role != PLAINROOT_UI_WIDGET_SCROLL_AREA ||
      !plainroot::ui::widgets::owns_widget(area->owner, area) ||
      !std::isfinite(x) || !std::isfinite(y) || x < 0.0F || y < 0.0F)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool scroll_to_horizontal_end = area->horizontal_scroll_only &&
      x == std::numeric_limits<float>::max();
  if (area->owner->laid_out) {
    x = clamp_scroll(x, area->content_bounds.width,
                     area->viewport_bounds.width);
    y = clamp_scroll(y, area->content_bounds.height,
                     area->viewport_bounds.height);
  }
  if (area->scroll_x != x || area->scroll_y != y ||
      area->scroll_to_horizontal_end != scroll_to_horizontal_end) {
    area->scroll_to_horizontal_end = scroll_to_horizontal_end;
    area->scroll_x = x;
    area->scroll_y = y;
    plainroot::ui::widgets::mark_dirty(area->owner);
  }
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_scroll_area_get_offset_v1(
    const plainroot_ui_widget* area, float* x, float* y) {
  if (area == nullptr || x == nullptr || y == nullptr ||
      area->role != PLAINROOT_UI_WIDGET_SCROLL_AREA ||
      !plainroot::ui::widgets::owns_widget(area->owner, area))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *x = area->scroll_x;
  *y = area->scroll_y;
  return PLAINROOT_UI_RESULT_OK;
}

static plainroot_ui_result_v1 handle_scroll(
    plainroot_ui_context* context, float pointer_x, float pointer_y,
    float delta_x, float delta_y, const plainroot_ui_scroll_input_v1* event) {
  if (context == nullptr || !std::isfinite(pointer_x) ||
      !std::isfinite(pointer_y) || !std::isfinite(delta_x) ||
      !std::isfinite(delta_y))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (!context->has_layout || context->root == nullptr)
    return PLAINROOT_UI_RESULT_INSUFFICIENT_SPACE;
  if (plainroot::ui::widgets::menu_handle_scroll_internal(
          context, pointer_x, pointer_y, delta_y))
    return PLAINROOT_UI_RESULT_OK;
  auto* dropdown = context->open_dropdown;
  if (dropdown != nullptr && contains(dropdown->viewport_bounds, pointer_x, pointer_y)) {
    const float next = clamp_scroll(dropdown->scroll_y + delta_y,
        dropdown->content_bounds.height, dropdown->viewport_bounds.height);
    if (next != dropdown->scroll_y) {
      dropdown->popup_follow_focus = false;
      dropdown->scroll_y = next;
      plainroot::ui::widgets::mark_dirty(context);
    }
    return PLAINROOT_UI_RESULT_OK;
  }
  auto* hit = deepest_widget_at(context->modal_root == nullptr
                                    ? context->root : context->modal_root,
                                pointer_x, pointer_y);
  if (hit == nullptr) return PLAINROOT_UI_RESULT_OK;
  using namespace plainroot::ui::widgets;
  context_operation_scope operation(event == nullptr ? nullptr : context);
  auto* const active = context->modal_root == nullptr ? context->root : context->modal_root;
  const auto live = [&] {
    if (context->clear_pending ||
        active != (context->modal_root == nullptr ? context->root : context->modal_root))
      return false;
    for (auto* widget = hit; widget; widget = widget->parent) {
      if (widget->pending_destroy) return false;
      if (widget == active) return true;
    }
    return false;
  };
  for (auto* current = hit; current != nullptr; current = current->parent) {
    if (event != nullptr && current->enabled && current->scroll_input_callback != nullptr) {
      auto local = *event;
      plainroot_ui_event_v1 pointer{};
      pointer.x = event->x;
      pointer.y = event->y;
      const auto translated = local_pointer_event_internal(current, pointer);
      local.x = translated.x;
      local.y = translated.y;
      uint8_t consumed = 0;
      plainroot_ui_result_v1 result = PLAINROOT_UI_RESULT_INTERNAL_ERROR;
      try {
        result = current->scroll_input_callback(current->pointer_callback_data,
                                                 current, &local, &consumed);
      } catch (...) {
        return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
      }
      if (result != PLAINROOT_UI_RESULT_OK) return result;
      if (consumed) {
        mark_dirty(context);
        return PLAINROOT_UI_RESULT_OK;
      }
      if (!live()) return PLAINROOT_UI_RESULT_OK;
    }
    bool custom_handled = false;
    const auto custom_result =
        plainroot::ui::widgets::dispatch_custom_scroll_internal(
            context, current, delta_x, delta_y, &custom_handled);
    if (custom_result != PLAINROOT_UI_RESULT_OK) return custom_result;
    if (custom_handled || (event != nullptr && !live())) return PLAINROOT_UI_RESULT_OK;
  }
  if (hit->role == PLAINROOT_UI_WIDGET_TEXT_AREA && delta_y != 0.0F &&
      !hit->text_lines.empty()) {
    const auto& metrics = hit->text_lines.front().metrics;
    const float line_height = std::max(
        1.0F, metrics.ascent + metrics.descent + metrics.line_gap);
    const size_t steps = static_cast<size_t>(std::max(
        1.0F, std::round(std::abs(delta_y) / line_height)));
    const size_t visible = plainroot::ui::widgets::text_area_visible_rows_internal(hit);
    const size_t maximum = hit->text_lines.size() > visible
        ? hit->text_lines.size() - visible : 0;
    const size_t next = delta_y > 0.0F
        ? std::min(maximum, hit->first_visible_line + steps)
        : (steps > hit->first_visible_line
               ? 0 : hit->first_visible_line - steps);
    if (maximum != 0) {
      if (next != hit->first_visible_line) {
        hit->first_visible_line = next;
        plainroot::ui::widgets::mark_dirty(context);
      }
      return PLAINROOT_UI_RESULT_OK;
    }
  }
  for (auto* ancestor = hit; ancestor != nullptr; ancestor = ancestor->parent) {
    if (ancestor->role != PLAINROOT_UI_WIDGET_SCROLL_AREA) continue;
    const float old_x = ancestor->scroll_x;
    const float old_y = ancestor->scroll_y;
    plainroot::ui::widgets::scroll_area_by_internal(
        ancestor, ancestor->vertical_scroll_only ? 0.0F : delta_x,
        ancestor->horizontal_scroll_only ? 0.0F : delta_y);
    if (ancestor->scroll_x != old_x) delta_x = 0.0F;
    if (ancestor->scroll_y != old_y) delta_y = 0.0F;
    if (delta_x == 0.0F && delta_y == 0.0F) break;
  }
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_context_handle_scroll_v1(
    plainroot_ui_context* context, float pointer_x, float pointer_y,
    float delta_x, float delta_y) {
  return handle_scroll(context, pointer_x, pointer_y, delta_x, delta_y, nullptr);
}

plainroot_ui_result_v1 plainroot_ui_context_handle_scroll_v2(
    plainroot_ui_context* context, const plainroot_ui_scroll_input_v1* event) {
  if (event == nullptr || event->struct_size < sizeof(*event))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return handle_scroll(context, event->x, event->y, event->delta_x, event->delta_y, event);
}

plainroot_ui_result_v1 plainroot_ui_context_handle_middle_v1(
    plainroot_ui_context* context, uint32_t phase, float x, float y, uint8_t* delivered) {
  using namespace plainroot::ui::widgets;
  if (delivered != nullptr) *delivered = 0;
  if (context == nullptr || phase < PLAINROOT_UI_MIDDLE_BEGIN ||
      phase > PLAINROOT_UI_MIDDLE_CANCEL ||
      (phase != PLAINROOT_UI_MIDDLE_CANCEL && (!std::isfinite(x) || !std::isfinite(y))))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  auto* owner = context->middle_owner;
  if (phase == PLAINROOT_UI_MIDDLE_BEGIN) {
    if (owner || context->middle_callback_active || !context->has_layout ||
        context->clear_pending || context->open_menu || context->open_dropdown ||
        context->modal_sheet_dismissing)
      return PLAINROOT_UI_RESULT_OK;
    auto* root = context->modal_root ? context->modal_root : context->root;
    for (owner = deepest_widget_at(root, x, y); owner != nullptr; owner = owner->parent) {
      if (!owner->enabled || !owner->presence_visible || owner->pending_destroy)
        return PLAINROOT_UI_RESULT_OK;
      if (owner->middle_callback) break;
    }
    context->middle_owner = owner;
  }
  if (owner == nullptr) return PLAINROOT_UI_RESULT_OK;
  context_operation_scope operation(context);
  if (phase != PLAINROOT_UI_MIDDLE_CANCEL) {
    context->middle_x = x;
    context->middle_y = y;
  }
  if (phase == PLAINROOT_UI_MIDDLE_END || phase == PLAINROOT_UI_MIDDLE_CANCEL)
    context->middle_owner = nullptr;

  plainroot_ui_event_v1 pointer{};
  pointer.x = context->middle_x;
  pointer.y = context->middle_y;
  const auto local = local_pointer_event_internal(owner, pointer);
  const bool nested = std::exchange(context->middle_callback_active, true);
  auto result = PLAINROOT_UI_RESULT_OK;
  try {
    owner->middle_callback(owner->pointer_callback_data, owner, phase, local.x, local.y);
  } catch (...) {
    context->middle_owner = nullptr;
    result = PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
  context->middle_callback_active = nested;
  mark_dirty(context);
  if (delivered != nullptr) *delivered = 1;
  return result;
}

}  // extern "C"

void plainroot::ui::widgets::cancel_middle_internal(plainroot_ui_context* context) {
  if (context->middle_owner != nullptr)
    (void)plainroot_ui_context_handle_middle_v1(
        context, PLAINROOT_UI_MIDDLE_CANCEL, 0.0F, 0.0F, nullptr);
}
