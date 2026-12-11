#include "widgets_internal.hpp"
#include "accessibility_private.hpp"
#include "responsive_breakpoints.hpp"
#include "widget_rich_text_internal.hpp"
#include "widget_text_area_internal.hpp"
#include "widget_text_field_internal.hpp"

#include "geometry.hpp"

#include <algorithm>
#include <cmath>
#include <new>
#include <stdexcept>

namespace {

using Size = plainroot_ui_natural_size;
using Stage = plainroot_ui_layout_stage;

bool needs_width_aware_height(const plainroot_ui_widget* widget) {
  if (widget == nullptr) return false;
  if (widget->role == PLAINROOT_UI_WIDGET_LIST ||
      widget->role == PLAINROOT_UI_WIDGET_LIST_ITEM)
    return std::any_of(widget->children.begin(), widget->children.end(),
                       needs_width_aware_height);
  if (widget->role == PLAINROOT_UI_WIDGET_SCROLL_AREA)
    return widget->horizontal_scroll_only;
  if (widget->adaptive_axis_enabled) return true;
  if (widget->role == PLAINROOT_UI_WIDGET_TREE ||
      widget->role == PLAINROOT_UI_WIDGET_WRAP ||
      widget->role == PLAINROOT_UI_WIDGET_PAGINATION ||
      widget->role == PLAINROOT_UI_WIDGET_TOOLBAR ||
      widget->role == PLAINROOT_UI_WIDGET_GRID ||
      widget->role == PLAINROOT_UI_WIDGET_RICH_TEXT ||
      widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER ||
      widget->role == PLAINROOT_UI_WIDGET_TIME_PICKER ||
      widget->role == PLAINROOT_UI_WIDGET_DISCLOSURE ||
      widget->role == PLAINROOT_UI_WIDGET_CALLOUT ||
      widget->role == PLAINROOT_UI_WIDGET_CARD)
    return true;
  if (widget->role == PLAINROOT_UI_WIDGET_TABS) return true;
  if (widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
      widget->role == PLAINROOT_UI_WIDGET_TAB) {
    if (widget->active_index < widget->children.size() &&
        needs_width_aware_height(widget->children[widget->active_index]))
      return true;
    // Retained pages affect the switcher's measured height even when they
    // contain only fixed-size widgets. Otherwise a taller outgoing page can
    // be laid out in too little space while hosted by a scroll area.
    return (widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
            widget->role == PLAINROOT_UI_WIDGET_TABS) &&
        widget->has_outgoing_view &&
        widget->outgoing_view_index < widget->children.size();
  }
  if (widget->role == PLAINROOT_UI_WIDGET_OVERLAY)
    return std::any_of(widget->children.begin(), widget->children.end(),
                       needs_width_aware_height);
  if (widget->role == PLAINROOT_UI_WIDGET_ALIGNMENT ||
      widget->role == PLAINROOT_UI_WIDGET_PADDING ||
      widget->role == PLAINROOT_UI_WIDGET_CAROUSEL ||
      widget->role == PLAINROOT_UI_WIDGET_CONTAINER) {
    return std::any_of(widget->children.begin(), widget->children.end(),
                       needs_width_aware_height);
  }
  return false;
}

plainroot_ui_rect_v1 child_rect(float x, float y, float width, float height) {
  plainroot_ui_rect_v1 result{};
  result.struct_size = sizeof(result);
  result.x = x;
  result.y = y;
  result.width = std::max(0.0F, width);
  result.height = std::max(0.0F, height);
  return result;
}

void stage_hidden(plainroot_ui_widget* widget,
                  const plainroot_ui_rect_v1& bounds, Stage& staged) {
  staged.emplace_back(widget, bounds);
  for (auto* child : widget->children)
    stage_hidden(child, bounds, staged);
}

// Menu rows are laid out in window coordinates so painting and hit testing
// share one viewport, including when the trigger lives inside a scroll area.
void stage_popup_rows(plainroot_ui_widget* popup, const plainroot_ui_rect_v1& viewport,
                      float content_height, float row_x, float row_width, Stage& staged) {
  const auto* focused = popup->owner->focused;
  float top = 0.0F;
  const size_t start = staged.size();
  for (auto* row : popup->children) {
    const float height = plainroot::ui::widgets::natural_size_internal(row).height;
    const bool selected = popup->role == PLAINROOT_UI_WIDGET_DROPDOWN &&
        (focused == nullptr || focused->parent != popup) &&
        popup->has_selected_value && popup->selected_value == row->radio_value;
    if (popup->popup_follow_focus && (row == focused || selected))
      popup->scroll_y = std::clamp(popup->scroll_y,
          top + std::min(height, viewport.height) - viewport.height, top);
    plainroot::ui::widgets::stage_layout_internal(
        row, child_rect(row_x, viewport.y + top, row_width, height), staged);
    top += height;
  }
  popup->viewport_bounds = viewport;
  popup->content_bounds = child_rect(viewport.x, viewport.y, viewport.width, content_height);
  popup->scroll_y = std::clamp(popup->scroll_y, 0.0F,
                               std::max(0.0F, content_height - viewport.height));
  for (size_t i = start; i < staged.size(); ++i)
    staged[i].second.y -= popup->scroll_y;
}

void stage_dropdown_popup(plainroot_ui_widget* dropdown,
                          const plainroot_ui_rect_v1& window, Stage& staged) {
  auto anchor = dropdown->bounds;
  for (auto* parent = dropdown->parent; parent != nullptr; parent = parent->parent) {
    if (parent->role != PLAINROOT_UI_WIDGET_SCROLL_AREA) continue;
    plainroot::ui::widgets::scroll_project_rect_internal(parent, anchor);
    const auto& clip = parent->viewport_bounds;
    const float x = std::max(anchor.x, clip.x);
    const float y = std::max(anchor.y, clip.y);
    anchor = child_rect(x, y, std::min(anchor.x + anchor.width, clip.x + clip.width) - x,
                        std::min(anchor.y + anchor.height, clip.y + clip.height) - y);
  }
  if (anchor.width <= 0 || anchor.height <= 0 || anchor.y >= window.y + window.height ||
      anchor.y + anchor.height <= window.y || anchor.x >= window.x + window.width ||
      anchor.x + anchor.width <= window.x) {
    (void)plainroot_ui_dropdown_set_open_v1(dropdown, 0);
    return;
  }
  float width = anchor.width;
  float content_height = 0.0F;
  float largest_row = 0.0F;
  for (const auto* option : dropdown->children) {
    const Size size = plainroot::ui::widgets::natural_size_internal(option);
    width = std::max(width, size.width);
    content_height += size.height;
    largest_row = std::max(largest_row, size.height);
  }
  width = std::min(width, window.width);
  const bool rtl = plainroot::ui::widgets::text_direction_internal(dropdown) ==
                   PLAINROOT_UI_TEXT_RTL;
  const float left_aligned = anchor.x;
  const float right_aligned = anchor.x + anchor.width - width;
  const float max_x = window.x + (window.width - width);
  const float preferred = rtl ? right_aligned : left_aligned;
  const float opposite = rtl ? left_aligned : right_aligned;
  const float x = (preferred < window.x || preferred > max_x) &&
                  opposite >= window.x && opposite <= max_x
      ? opposite : std::clamp(preferred, window.x, max_x);
  const float below = std::max(0.0F, window.y + window.height - anchor.y - anchor.height);
  const float above = std::max(0.0F, anchor.y - window.y);
  const bool open_below = content_height <= below || below >= above;
  float height = std::min(content_height, open_below ? below : above);
  float y = open_below ? anchor.y + anchor.height : anchor.y - height;
  if (height < largest_row) {
    // A tall trigger can leave less than one usable row on either side.
    height = std::min(content_height, window.height);
    y = std::clamp(y, window.y, window.y + (window.height - height));
  }
  stage_popup_rows(dropdown, child_rect(x, y, width, height), content_height, x, width, staged);
}

float aligned_origin(float origin, float available, float wanted,
                     uint32_t alignment) {
  if (alignment == PLAINROOT_UI_ALIGN_CENTER)
    return origin + std::max(0.0F, available - wanted) * 0.5F;
  if (alignment == PLAINROOT_UI_ALIGN_END)
    return origin + std::max(0.0F, available - wanted);
  return origin;
}

void stage_split_pane(plainroot_ui_widget* widget,
                      const plainroot_ui_rect_v1& bounds, Stage& staged) {
  if (widget->children.size() != 2)
    throw PLAINROOT_UI_RESULT_INSUFFICIENT_SPACE;
  const bool horizontal = widget->axis == PLAINROOT_UI_AXIS_HORIZONTAL;
  const float total = horizontal ? bounds.width : bounds.height;
  const float divider = std::min(widget->split_divider_size, total);
  const float available = std::max(0.0F, total - divider);
  const auto child_minimum = [horizontal](const plainroot_ui_widget* child) {
    if (child == nullptr ||
        (!child->presence_visible && !child->presence_transition_animating))
      return 0.0F;
    const float minimum = horizontal ? child->minimum_width
                                     : child->minimum_height;
    const auto margins = plainroot::ui::widgets::styled_margins_internal(child);
    const float before = horizontal ? margins.left : margins.top;
    const float after = horizontal ? margins.right : margins.bottom;
    return minimum + before + after;
  };
  const float minimum_first = std::max(
      widget->split_first_minimum, child_minimum(widget->children[0]));
  const float minimum_second = std::max(
      widget->split_second_minimum, child_minimum(widget->children[1]));
  float first = available * widget->split_ratio;
  if (available >= minimum_first + minimum_second) {
    first = std::clamp(first, minimum_first, available - minimum_second);
  } else if (minimum_first + minimum_second > 0.0F) {
    first = available * minimum_first / (minimum_first + minimum_second);
  }
  const float second = std::max(0.0F, available - first);
  if (horizontal) {
    const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                     PLAINROOT_UI_TEXT_RTL;
    const float first_x = rtl ? bounds.x + second + divider : bounds.x;
    const float second_x = rtl ? bounds.x : bounds.x + first + divider;
    plainroot::ui::widgets::stage_layout_internal(widget->children[0],
        child_rect(first_x, bounds.y, first, bounds.height), staged);
    plainroot::ui::widgets::stage_layout_internal(widget->children[1],
        child_rect(second_x, bounds.y, second, bounds.height), staged);
  } else {
    plainroot::ui::widgets::stage_layout_internal(widget->children[0],
        child_rect(bounds.x, bounds.y, bounds.width, first), staged);
    plainroot::ui::widgets::stage_layout_internal(widget->children[1],
        child_rect(bounds.x, bounds.y + first + divider, bounds.width, second),
        staged);
  }
}

void stage_grid(plainroot_ui_widget* widget, const plainroot_ui_rect_v1& bounds,
                Stage& staged) {
  if (widget->children.empty()) return;
  const size_t columns = plainroot::ui::widgets::grid_columns_for_width_internal(
      widget, bounds.width);
  const size_t rows = (widget->children.size() + columns - 1) / columns;
  const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                   PLAINROOT_UI_TEXT_RTL;
  const float column_spacing = columns > 1
      ? std::min(plainroot::ui::widgets::styled_gap_internal(
                     widget, widget->column_spacing),
                 bounds.width / static_cast<float>(columns - 1))
      : 0.0F;
  const float width = std::max(0.0F,
      (bounds.width - column_spacing * static_cast<float>(columns - 1)) /
          static_cast<float>(columns));
  std::vector<float> row_heights(rows, 0.0F);
  for (size_t index = 0; index < widget->children.size(); ++index) {
    const Size size = plainroot::ui::widgets::natural_size_internal(
        widget->children[index]);
    const float child_height =
        needs_width_aware_height(widget->children[index])
            ? plainroot::ui::widgets::wrap_height_for_width_internal(
                  widget->children[index], width)
            : size.height;
    row_heights[index / columns] = std::max(row_heights[index / columns],
                                           child_height);
  }
  float y = bounds.y;
  for (size_t row = 0; row < rows; ++row) {
    for (size_t column = 0; column < columns; ++column) {
      const size_t index = row * columns + column;
      if (index >= widget->children.size()) break;
      const size_t visual_column = rtl ? columns - column - 1 : column;
      const float x = bounds.x + static_cast<float>(visual_column) *
          (width + column_spacing);
      plainroot::ui::widgets::stage_layout_internal(widget->children[index],
          child_rect(x, y, width, row_heights[row]), staged);
    }
    y += row_heights[row] + plainroot::ui::widgets::styled_gap_internal(
        widget, widget->row_spacing);
  }
}

void stage_wrap(plainroot_ui_widget* widget, const plainroot_ui_rect_v1& bounds,
                Stage& staged) {
  const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                   PLAINROOT_UI_TEXT_RTL;
  const float column_gap = plainroot::ui::widgets::styled_gap_internal(
      widget, widget->column_spacing);
  float row_width = 0.0F;
  float y = bounds.y;
  float row_height = 0.0F;
  bool has_child = false;
  for (auto* child : widget->children) {
    const Size size = plainroot::ui::widgets::natural_size_internal(child);
    const float width = std::min(size.width, bounds.width);
    const float height = needs_width_aware_height(child)
        ? plainroot::ui::widgets::wrap_height_for_width_internal(child, width)
        : size.height;
    if (has_child && row_width + column_gap + width > bounds.width) {
      row_width = 0.0F;
      y += row_height + plainroot::ui::widgets::styled_gap_internal(
          widget, widget->row_spacing);
      row_height = 0.0F;
      has_child = false;
    }
    if (has_child) row_width += column_gap;
    const float logical_x = widget->toolbar_end_slot && child == widget->children.back()
        ? bounds.width - width : row_width;
    const float child_x = bounds.x + (rtl ? bounds.width - logical_x - width : logical_x);
    plainroot::ui::widgets::stage_layout_internal(child,
        child_rect(child_x, y, width,
                   std::min(height, std::max(0.0F,
                                             bounds.y + bounds.height - y))),
        staged);
    row_width += width;
    row_height = std::max(row_height, height);
    has_child = true;
  }
}

}  // namespace

namespace plainroot::ui::widgets {

std::array<plainroot_ui_rect_v1, 3> centered_row_bounds_internal(
    const plainroot_ui_widget* widget, const plainroot_ui_rect_v1& bounds) {
  std::array<float, 3> wanted{};
  for (size_t index = 0; index < widget->children.size(); ++index)
    wanted[index] = natural_size_internal(widget->children[index]).width;

  const float width = bounds.width;
  const float gap = std::min(width * 0.5F,
      styled_gap_internal(widget, widget->spacing));
  const float start_gap =
      wanted[0] > 0 && (wanted[1] > 0 || wanted[2] > 0) ? gap : 0;
  const float end_gap = wanted[1] > 0 && wanted[2] > 0 ? gap : 0;
  const float side_space = std::max(0.0F, width - start_gap - end_gap);
  const float total_side_width = wanted[0] + wanted[2];
  const float side_scale =
      total_side_width > side_space ? side_space / total_side_width : 1.0F;
  const float start_width = wanted[0] * side_scale;
  const float end_width = wanted[2] * side_scale;
  const float center_minimum_x = start_width + start_gap;
  const float center_space =
      std::max(0.0F, width - end_width - end_gap - center_minimum_x);
  const float center_width = std::min(wanted[1], center_space);
  const float center_x = std::clamp((width - center_width) * 0.5F,
      center_minimum_x, center_minimum_x + (center_space - center_width));
  const bool rtl = text_direction_internal(widget) == PLAINROOT_UI_TEXT_RTL;
  const auto rect = [&](float x, float child_width) {
    const float visual_x = rtl ? width - x - child_width : x;
    return child_rect(bounds.x + visual_x, bounds.y, child_width,
                      bounds.height);
  };
  return {rect(0.0F, start_width), rect(center_x, center_width),
          rect(width - end_width, end_width)};
}

plainroot_ui_rect_v1 split_divider_bounds_internal(
    const plainroot_ui_widget* widget) {
  plainroot_ui_rect_v1 empty{};
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_SPLIT_PANE ||
      widget->children.size() != 2)
    return empty;
  const auto& first = widget->children[0]->bounds;
  const bool horizontal = widget->axis == PLAINROOT_UI_AXIS_HORIZONTAL;
  if (horizontal) {
    const bool rtl = text_direction_internal(widget) == PLAINROOT_UI_TEXT_RTL;
    if (rtl)
      return child_rect(first.x - widget->split_divider_size, widget->bounds.y,
                        std::min(widget->split_divider_size,
                                 first.x - widget->bounds.x),
                        widget->bounds.height);
    return child_rect(first.x + first.width, widget->bounds.y,
                      std::min(widget->split_divider_size,
                               widget->bounds.x + widget->bounds.width -
                                   first.x - first.width),
                      widget->bounds.height);
  }
  return child_rect(widget->bounds.x, first.y + first.height,
                    widget->bounds.width,
                    std::min(widget->split_divider_size,
                             widget->bounds.y + widget->bounds.height -
                                 first.y - first.height));
}

void stage_layout_internal(plainroot_ui_widget* widget,
                           const plainroot_ui_rect_v1& allocation, Stage& staged) {
  if (!widget->presence_visible && !widget->presence_transition_animating) {
    stage_hidden(widget, allocation, staged);
    return;
  }
  const auto [margin_left, margin_top, margin_right, margin_bottom] =
      styled_margins_internal(widget);
  auto bounds = child_rect(
      allocation.x + margin_left, allocation.y + margin_top,
      allocation.width - margin_left - margin_right,
      allocation.height - margin_top - margin_bottom);
  if (widget->parent && (widget->icon_button || widget->fab_button)) {
    const auto preferred = natural_size_internal(widget);
    const float width = std::clamp(preferred.width - margin_left - margin_right, 0.0F, bounds.width);
    const float height = std::clamp(preferred.height - margin_top - margin_bottom, 0.0F, bounds.height);
    bounds = child_rect(bounds.x + (bounds.width - width) * 0.5F,
                        bounds.y + (bounds.height - height) * 0.5F, width, height);
  }
  staged.emplace_back(widget, bounds);
  if (widget->role == PLAINROOT_UI_WIDGET_SCROLL_AREA) {
    const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                     PLAINROOT_UI_TEXT_RTL;
    const bool vertical_only = widget->vertical_scroll_only;
    const bool horizontal_only = widget->horizontal_scroll_only;
    bool horizontal_scrollbar = false;
    bool vertical_scrollbar = false;
    if (widget->children.empty()) {
      widget->viewport_bounds = bounds;
      widget->content_bounds = bounds;
      return;
    }
    const bool fixed = widget->fixed_content_width > 0.0F;
    Size size = fixed ? Size{widget->fixed_content_width, widget->fixed_content_height}
                      : natural_size_internal(widget->children.front());
    const Size logical = size;
    widget->content_scale = fixed ? widget->fixed_content_scale : 1.0F;
    if (fixed) {
      const bool fit = widget->content_scale == 0.0F;
      if (fit)
        widget->content_scale = bounds.width > 0.0F && bounds.height > 0.0F
            ? std::min({1.0F, bounds.width / size.width, bounds.height / size.height})
            : 1.0F;
      size.width *= widget->content_scale;
      size.height *= widget->content_scale;
      if (fit) {
        size.width = std::min(size.width, bounds.width);
        size.height = std::min(size.height, bounds.height);
      }
    }
    const bool reflow_width = !fixed && needs_width_aware_height(widget->children.front());
    const auto width_for_viewport = [&](float viewport_width) {
      if (fixed) return size.width;
      if (vertical_only) return viewport_width;
      const float required_width = reflow_width && !horizontal_only && !widget->code_block
          ? minimum_reflow_width_internal(widget->children.front()) : size.width;
      return std::max(viewport_width, required_width);
    };
    for (size_t pass = 0; pass < 3; ++pass) {
      const float viewport_width = std::max(
          0.0F, bounds.width -
                    (vertical_scrollbar ?
                         plainroot::ui::widgets::kScrollBarSize : 0.0F));
      const float viewport_height = std::max(
          0.0F, bounds.height -
                    (horizontal_scrollbar ?
                         plainroot::ui::widgets::kScrollBarSize : 0.0F));
      const float content_width = width_for_viewport(viewport_width);
      if (!fixed && (vertical_only || horizontal_only || reflow_width))
        size.height = wrap_height_for_width_internal(
            widget->children.front(), content_width);
      const bool next_horizontal = !vertical_only &&
                                   content_width > viewport_width;
      const bool next_vertical = !horizontal_only &&
                                 size.height > viewport_height;
      if (next_horizontal == horizontal_scrollbar &&
          next_vertical == vertical_scrollbar)
        break;
      horizontal_scrollbar = next_horizontal;
      vertical_scrollbar = next_vertical;
    }
    widget->viewport_bounds = child_rect(
        bounds.x + (rtl && vertical_scrollbar
                        ? plainroot::ui::widgets::kScrollBarSize : 0.0F),
        bounds.y,
        std::max(0.0F, bounds.width -
                           (vertical_scrollbar ?
                                plainroot::ui::widgets::kScrollBarSize : 0.0F)),
        std::max(0.0F, bounds.height -
                           (horizontal_scrollbar ?
                                plainroot::ui::widgets::kScrollBarSize : 0.0F)));
    const float content_width = width_for_viewport(widget->viewport_bounds.width);
    const float content_height = fixed ? size.height
        : std::max(widget->viewport_bounds.height, size.height);
    widget->content_bounds = bounds;
    widget->content_bounds.width = content_width;
    widget->content_bounds.height = content_height;
    const float horizontal_max_scroll = std::max(
        0.0F, content_width - widget->viewport_bounds.width);
    widget->scroll_x = widget->scroll_to_horizontal_end ? horizontal_max_scroll
        : std::clamp(widget->scroll_x, 0.0F, horizontal_max_scroll);
    widget->scroll_y = std::clamp(widget->scroll_y, 0.0F,
        std::max(0.0F, content_height - widget->viewport_bounds.height));
    widget->laid_out_scroll_x = widget->scroll_x;
    widget->laid_out_scroll_y = widget->scroll_y;
    const float centering = std::max(0.0F, widget->viewport_bounds.width - content_width) * 0.5F;
    const float content_x = widget->viewport_bounds.x + centering +
        (rtl ? widget->scroll_x - horizontal_max_scroll : -widget->scroll_x);
    stage_layout_internal(widget->children.front(),
        child_rect(content_x,
                   widget->viewport_bounds.y - widget->scroll_y,
                   fixed ? logical.width : content_width,
                   fixed ? logical.height : content_height),
        staged);
    return;
  }
  if ((widget->role == PLAINROOT_UI_WIDGET_CALLOUT ||
       widget->role == PLAINROOT_UI_WIDGET_CARD) &&
      !widget->children.empty()) {
    const float pad_left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, widget->padding_left);
    const float pad_top = plainroot::ui::widgets::styled_padding_internal(
        widget, 1, widget->padding_top);
    const float pad_right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, widget->padding_right);
    const float pad_bottom = plainroot::ui::widgets::styled_padding_internal(
        widget, 3, widget->padding_bottom);
    const auto inner = child_rect(bounds.x + pad_left, bounds.y + pad_top,
        bounds.width - pad_left - pad_right,
        bounds.height - pad_top - pad_bottom);
    std::vector<plainroot_ui_linear_item_v1> items(widget->children.size());
    std::vector<plainroot_ui_rect_v1> outputs(widget->children.size());
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const Size size = plainroot::ui::widgets::natural_size_internal(
          widget->children[index]);
      const auto* child = widget->children[index];
      items[index].struct_size = sizeof(items[index]);
      items[index].minimum_size = 0.0F;
      items[index].preferred_size =
          needs_width_aware_height(child)
              ? plainroot::ui::widgets::wrap_height_for_width_internal(
                    child, inner.width)
              : size.height;
      items[index].flex_weight = child->flex_weight;
      outputs[index].struct_size = sizeof(outputs[index]);
    }
    const auto result = plainroot_ui_layout_linear_v1(
        PLAINROOT_UI_AXIS_VERTICAL,
        plainroot::ui::widgets::styled_gap_internal(widget, widget->spacing),
        &inner, items.data(),
        items.size(), outputs.data());
    if (result != PLAINROOT_UI_RESULT_OK) throw result;
    for (size_t index = 0; index < widget->children.size(); ++index)
      plainroot::ui::widgets::stage_layout_internal(widget->children[index],
                                                  outputs[index], staged);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_SNACKBAR &&
      !widget->children.empty()) {
    const float left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, widget->padding_left);
    const float top = plainroot::ui::widgets::styled_padding_internal(
        widget, 1, widget->padding_top);
    const float right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, widget->padding_right);
    const float bottom = plainroot::ui::widgets::styled_padding_internal(
        widget, 3, widget->padding_bottom);
    const auto inner = child_rect(bounds.x + left, bounds.y + top,
        std::max(0.0F, bounds.width - left - right),
        std::max(0.0F, bounds.height - top - bottom));
    std::vector<plainroot_ui_linear_item_v1> items(widget->children.size());
    std::vector<plainroot_ui_rect_v1> outputs(widget->children.size());
    const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                     PLAINROOT_UI_TEXT_RTL;
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const size_t child_index = rtl ? widget->children.size() - index - 1
                                     : index;
      const Size size = plainroot::ui::widgets::natural_size_internal(
          widget->children[child_index]);
      items[index].struct_size = sizeof(items[index]);
      items[index].minimum_size = 0.0F;
      items[index].preferred_size = size.width;
      items[index].flex_weight =
          widget->children[child_index]->flex_weight;
      outputs[index].struct_size = sizeof(outputs[index]);
    }
    const auto result = plainroot_ui_layout_linear_v1(
        PLAINROOT_UI_AXIS_HORIZONTAL,
        plainroot::ui::widgets::styled_gap_internal(widget, widget->spacing),
        &inner, items.data(), items.size(), outputs.data());
    if (result != PLAINROOT_UI_RESULT_OK)
      throw result;
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const size_t child_index = rtl ? widget->children.size() - index - 1
                                     : index;
      plainroot::ui::widgets::stage_layout_internal(
          widget->children[child_index], outputs[index], staged);
    }
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_DISCLOSURE) {
    const bool header_action_visible =
        plainroot::ui::widgets::disclosure_header_action_visible_internal(
            widget);
    const float title_height = widget->text_metrics.ascent +
                               widget->text_metrics.descent;
    const Size action_size = header_action_visible
        ? plainroot::ui::widgets::natural_size_internal(
              widget->disclosure_header_action)
        : Size{};
    const float header_content_height = std::max(title_height, action_size.height);
    const float header_gap = plainroot::ui::widgets::styled_gap_internal(
        widget, widget->spacing);
    const float header_vertical_padding =
        header_action_visible ? header_gap : 0.0F;
    const float header_height =
        header_content_height + header_gap + header_vertical_padding;
    if (widget->disclosure_header_action != nullptr) {
      if (!header_action_visible) {
        stage_hidden(widget->disclosure_header_action,
                     child_rect(bounds.x, bounds.y, 0.0F, 0.0F), staged);
      } else {
        const bool rtl =
            plainroot::ui::widgets::text_direction_internal(widget) ==
            PLAINROOT_UI_TEXT_RTL;
        const float action_width = std::min(
            action_size.width, std::max(0.0F, bounds.width - header_gap));
        const float action_height = std::min(action_size.height,
                                             header_content_height);
        const float action_x = rtl
            ? bounds.x + header_gap
            : bounds.x + bounds.width - header_gap - action_width;
        const float action_y = bounds.y + header_vertical_padding +
            (header_content_height - action_height) * 0.5F;
        plainroot::ui::widgets::stage_layout_internal(
            widget->disclosure_header_action,
            child_rect(action_x, action_y, action_width, action_height), staged);
      }
    }
    const float body_x = bounds.x + widget->owner->theme.font_size * 1.4F;
    const float body_width = std::max(0.0F, bounds.width -
        widget->owner->theme.font_size * 1.4F);
    float y = bounds.y + header_height;
    for (auto* child : widget->children) {
      if (child == widget->disclosure_header_action) continue;
      if (!widget->expanded) {
        stage_hidden(child, child_rect(body_x, y, 0.0F, 0.0F), staged);
        continue;
      }
      const Size size = plainroot::ui::widgets::natural_size_internal(child);
      const float height =
          needs_width_aware_height(child)
              ? plainroot::ui::widgets::wrap_height_for_width_internal(
                    child, body_width)
              : size.height;
      const auto child_bounds = child_rect(body_x, y, body_width, height);
      plainroot::ui::widgets::stage_layout_internal(child, child_bounds, staged);
      y += height + plainroot::ui::widgets::styled_gap_internal(
          widget, widget->spacing);
    }
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_DROPDOWN) {
    if (!widget->dropdown_open)
      for (auto* option : widget->children)
        stage_hidden(option, child_rect(bounds.x, bounds.y, 0.0F, 0.0F), staged);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_MENU) {
    for (auto* child : widget->children)
      stage_hidden(child, child_rect(bounds.x, bounds.y, 0.0F, 0.0F), staged);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER) {
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const bool active = index == widget->active_index ||
          (widget->has_outgoing_view &&
           index == widget->outgoing_view_index);
      const auto child_bounds = child_rect(
          bounds.x, bounds.y, active ? bounds.width : 0.0F,
          active ? bounds.height : 0.0F);
      if (active)
        stage_layout_internal(widget->children[index], child_bounds, staged);
      else
        stage_hidden(widget->children[index], child_bounds, staged);
    }
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_TAB) {
    if (!widget->children.empty())
      stage_layout_internal(widget->children.front(), bounds, staged);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_TABS) {
    const float header = std::min(bounds.height,
        tabs_header_height_internal(widget));
    const auto page_bounds = child_rect(bounds.x, bounds.y + header,
                                        bounds.width, bounds.height - header);
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const bool active = index == widget->active_index ||
          (widget->has_outgoing_view &&
           index == widget->outgoing_view_index);
      if (active) {
        stage_layout_internal(widget->children[index], page_bounds, staged);
      } else {
        stage_hidden(widget->children[index],
                     child_rect(bounds.x, bounds.y + header, 0.0F, 0.0F),
                     staged);
      }
    }
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_PADDING &&
      !widget->children.empty()) {
    const float pad_left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, widget->padding_left);
    const float pad_top = plainroot::ui::widgets::styled_padding_internal(
        widget, 1, widget->padding_top);
    const float pad_right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, widget->padding_right);
    const float pad_bottom = plainroot::ui::widgets::styled_padding_internal(
        widget, 3, widget->padding_bottom);
    stage_layout_internal(widget->children.front(),
        child_rect(bounds.x + pad_left, bounds.y + pad_top,
                   bounds.width - pad_left - pad_right,
                   bounds.height - pad_top - pad_bottom),
        staged);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_ALIGNMENT &&
      !widget->children.empty()) {
    auto* child = widget->children.front();
    const Size size = natural_size_internal(child);
    const float width = widget->horizontal_alignment == PLAINROOT_UI_ALIGN_STRETCH
        ? bounds.width : std::min(size.width, bounds.width);
    const float preferred_height = needs_width_aware_height(child)
        ? wrap_height_for_width_internal(child, width)
        : size.height;
    const float height = widget->vertical_alignment == PLAINROOT_UI_ALIGN_STRETCH
        ? bounds.height : std::min(preferred_height, bounds.height);
    uint32_t horizontal_alignment = widget->horizontal_alignment;
    if (plainroot::ui::widgets::text_direction_internal(widget) ==
        PLAINROOT_UI_TEXT_RTL) {
      if (horizontal_alignment == PLAINROOT_UI_ALIGN_START)
        horizontal_alignment = PLAINROOT_UI_ALIGN_END;
      else if (horizontal_alignment == PLAINROOT_UI_ALIGN_END)
        horizontal_alignment = PLAINROOT_UI_ALIGN_START;
    }
    stage_layout_internal(child,
        child_rect(aligned_origin(bounds.x, bounds.width, width,
                                  horizontal_alignment),
                   aligned_origin(bounds.y, bounds.height, height,
                                  widget->vertical_alignment), width, height),
        staged);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_OVERLAY) {
    for (auto* child : widget->children)
      stage_layout_internal(child, bounds, staged);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_GRID) {
    stage_grid(widget, bounds, staged);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_WRAP ||
      (widget->role == PLAINROOT_UI_WIDGET_PAGINATION &&
       bounds.width < natural_size_internal(widget).width)) {
    stage_wrap(widget, bounds, staged);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_TOOLBAR) {
    const float left = styled_padding_internal(widget, 0, widget->padding_left);
    const float top = styled_padding_internal(widget, 1, widget->padding_top);
    const float right = styled_padding_internal(widget, 2, widget->padding_right);
    const float bottom = styled_padding_internal(widget, 3, widget->padding_bottom);
    stage_wrap(widget, child_rect(bounds.x + left, bounds.y + top,
        bounds.width - left - right, bounds.height - top - bottom), staged);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_LIST_ITEM) {
    if (widget->children.empty()) return;
    const float left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, widget->padding_left);
    const float top = plainroot::ui::widgets::styled_padding_internal(
        widget, 1, widget->padding_top);
    const float right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, widget->padding_right);
    const float bottom = plainroot::ui::widgets::styled_padding_internal(
        widget, 3, widget->padding_bottom);
    const auto content = child_rect(bounds.x + left, bounds.y + top,
        std::max(0.0F, bounds.width - left - right),
        std::max(0.0F, bounds.height - top - bottom));
    std::vector<plainroot_ui_linear_item_v1> items(widget->children.size());
    std::vector<plainroot_ui_rect_v1> outputs(widget->children.size());
    const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                     PLAINROOT_UI_TEXT_RTL;
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const size_t child_index = rtl ? widget->children.size() - index - 1 : index;
      const Size size = natural_size_internal(widget->children[child_index]);
      items[index].struct_size = sizeof(items[index]);
      items[index].minimum_size = 0.0F;
      items[index].preferred_size = size.width;
      items[index].flex_weight = widget->children[child_index]->flex_weight;
      outputs[index].struct_size = sizeof(outputs[index]);
    }
    if (plainroot_ui_layout_linear_v1(
            PLAINROOT_UI_AXIS_HORIZONTAL,
            plainroot::ui::widgets::styled_gap_internal(widget, widget->spacing),
            &content, items.data(), items.size(), outputs.data()) !=
        PLAINROOT_UI_RESULT_OK)
      throw PLAINROOT_UI_RESULT_INSUFFICIENT_SPACE;
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const size_t child_index = rtl ? widget->children.size() - index - 1 : index;
      auto child_bounds = outputs[index];
      const auto* child = widget->children[child_index];
      const float child_height = needs_width_aware_height(child)
          ? plainroot::ui::widgets::wrap_height_for_width_internal(
                child, child_bounds.width)
          : plainroot::ui::widgets::natural_size_internal(child).height;
      child_bounds.height = std::min(content.height, child_height);
      child_bounds.y = widget->list_item_variant ==
                               PLAINROOT_UI_LIST_ITEM_THREE_LINE
          ? content.y
          : content.y + std::max(0.0F,
                (content.height - child_bounds.height) * 0.5F);
      plainroot::ui::widgets::stage_layout_internal(
          widget->children[child_index], child_bounds, staged);
    }
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_SPLIT_PANE) {
    stage_split_pane(widget, bounds, staged);
    return;
  }
  if (widget->centered_row) {
    const auto regions = centered_row_bounds_internal(widget, bounds);
    for (size_t index = 0; index < widget->children.size(); ++index)
      stage_layout_internal(widget->children[index], regions[index], staged);
    return;
  }
  if (!is_container(widget) || widget->children.empty()) return;

  std::vector<plainroot_ui_linear_item_v1> items(widget->children.size());
  std::vector<plainroot_ui_rect_v1> outputs(widget->children.size());
  const uint32_t axis =
      plainroot::ui::widgets::layout_axis_for_width_internal(widget,
                                                              bounds.width);
  const bool mirror_horizontal =
      axis == PLAINROOT_UI_AXIS_HORIZONTAL &&
      plainroot::ui::widgets::text_direction_internal(widget) ==
          PLAINROOT_UI_TEXT_RTL;
  std::vector<plainroot_ui_widget*> visible_children;
  visible_children.reserve(widget->children.size());
  for (auto* child : widget->children) {
    if (child->presence_visible || child->presence_transition_animating) {
      visible_children.push_back(child);
    } else {
      stage_hidden(child, child_rect(bounds.x, bounds.y, 0.0F, 0.0F), staged);
    }
  }
  if (visible_children.empty()) return;
  for (size_t index = 0; index < visible_children.size(); ++index) {
    const Size size = natural_size_internal(visible_children[index]);
    items[index].struct_size = sizeof(items[index]);
    items[index].preferred_size = axis == PLAINROOT_UI_AXIS_HORIZONTAL
        ? size.width
        : (needs_width_aware_height(visible_children[index])
               ? wrap_height_for_width_internal(visible_children[index],
                                                bounds.width)
               : size.height);
    items[index].minimum_size = widget->adaptive_axis_fit &&
                                     axis == PLAINROOT_UI_AXIS_HORIZONTAL
        ? adaptive_child_minimum_width_internal(visible_children[index], size.width)
        : 0.0F;
    items[index].flex_weight = visible_children[index]->flex_weight;
    outputs[index].struct_size = sizeof(outputs[index]);
  }
  const auto result = plainroot_ui_layout_linear_v1(
      axis, plainroot::ui::widgets::styled_gap_internal(
                        widget, widget->spacing),
      &bounds, items.data(), visible_children.size(),
      outputs.data());
  if (result != PLAINROOT_UI_RESULT_OK) throw result;
  for (size_t index = 0; index < visible_children.size(); ++index) {
    auto child_bounds = outputs[index];
    if (mirror_horizontal)
      child_bounds.x = bounds.x + bounds.width -
          (child_bounds.x - bounds.x) - child_bounds.width;
    stage_layout_internal(visible_children[index], child_bounds, staged);
  }
}

}  // namespace plainroot::ui::widgets

namespace {

constexpr float kCompactTypographyMaxWidth = 600.0F;

plainroot_ui_result_v1 rebuild_compact_label_layouts(
    plainroot_ui_context* context) {
  struct Replacement {
    plainroot_ui_widget* widget;
    plainroot_render_text_layout* layout;
    plainroot_render_text_metrics_v1 metrics;
  };
  struct Cleanup {
    std::vector<Replacement>& replacements;
    ~Cleanup() {
      for (const auto& replacement : replacements)
        if (replacement.layout != nullptr)
          plainroot_render_text_layout_destroy(replacement.layout);
    }
  };

  try {
    std::vector<Replacement> replacements;
    replacements.reserve(context->widgets.size());
    Cleanup cleanup{replacements};
    for (const auto& owned : context->widgets) {
      auto* widget = owned.get();
      if (widget->role != PLAINROOT_UI_WIDGET_LABEL) continue;
      Replacement replacement{};
      replacement.widget = widget;
      replacement.metrics.struct_size = sizeof(replacement.metrics);
      const auto result = plainroot::ui::widgets::make_text_layout(
          context, widget->text, context->text_context, &replacement.layout,
          &replacement.metrics,
          plainroot::ui::widgets::text_direction_internal(widget),
          plainroot::ui::widgets::effective_label_text_scale_internal(widget),
          plainroot::ui::widgets::effective_label_font_weight_internal(widget),
          plainroot::ui::widgets::effective_label_letter_spacing_internal(widget),
          plainroot::ui::widgets::effective_label_line_height_internal(widget));
      if (result != PLAINROOT_UI_RESULT_OK) return result;
      replacements.push_back(replacement);
    }

    for (auto& replacement : replacements) {
      auto* widget = replacement.widget;
      plainroot_render_text_layout_destroy(widget->text_layout);
      plainroot_render_text_layout_destroy(widget->ellipsis_layout);
      widget->text_layout = replacement.layout;
      widget->text_metrics = replacement.metrics;
      widget->display_metrics = replacement.metrics;
      widget->text_layout_direction =
          plainroot::ui::widgets::text_direction_internal(widget);
      widget->ellipsis_layout = nullptr;
      widget->ellipsis_source_layout = nullptr;
      widget->ellipsis_width = -1.0F;
      replacement.layout = nullptr;
    }
    plainroot::ui::widgets::mark_dirty(context);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

}  // namespace

extern "C" plainroot_ui_result_v1 plainroot_ui_context_layout_v1(
    plainroot_ui_context* context, const plainroot_ui_rect_v1* bounds) {
  if (context == nullptr || !plainroot::ui::internal::valid_rect(bounds) ||
      context->root == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    using plainroot::ui::widgets::accessible_widget_geometry;
    auto* focused = context->focused;
    const bool keep_scroll_focus = context->has_layout && focused != nullptr &&
        !context->pointer_modality && context->modal_root == nullptr &&
        context->open_menu == nullptr && context->open_dropdown == nullptr &&
        (bounds->width != context->logical_viewport_width ||
         bounds->height != context->logical_viewport_height) &&
        accessible_widget_geometry(focused).showing;
    context->logical_viewport_width = bounds->width;
    context->logical_viewport_height = bounds->height;
    context->has_logical_viewport = true;
    const bool compact_typography =
        bounds->width < kCompactTypographyMaxWidth;
    struct TypographyUpdate {
      plainroot_ui_widget* widget = nullptr;
      uint32_t previous = 0;
      uint32_t replacement = 0;
    };
    std::vector<TypographyUpdate> typography_updates;
    typography_updates.reserve(context->widgets.size());
    for (const auto& owned : context->widgets) {
      auto* widget = owned.get();
      if (widget->role != PLAINROOT_UI_WIDGET_LABEL) continue;
      const uint32_t replacement =
          plainroot::ui::widgets::stylesheet_typography_internal(widget);
      if (replacement != widget->css_label_typography)
        typography_updates.push_back(
            {widget, widget->css_label_typography, replacement});
    }
    const bool compact_changed =
        context->compact_typography != compact_typography;
    if (compact_changed || !typography_updates.empty()) {
      const bool previous_compact = context->compact_typography;
      context->compact_typography = compact_typography;
      for (const auto& update : typography_updates)
        update.widget->css_label_typography = update.replacement;
      const auto result = rebuild_compact_label_layouts(context);
      if (result != PLAINROOT_UI_RESULT_OK) {
        context->compact_typography = previous_compact;
        for (const auto& update : typography_updates)
          update.widget->css_label_typography = update.previous;
        return result;
      }
    }
    const auto resolve_responsive_views = [&] {
      plainroot::ui::widgets::resolve_responsive_views_internal(
          context, context->root, bounds->width, bounds->height);
      if (context->modal_root != nullptr && context->modal_root != context->root)
        plainroot::ui::widgets::resolve_responsive_views_internal(
            context, context->modal_root, bounds->width, bounds->height);
    };
    resolve_responsive_views();
    // A cancel handler can change the tree, so run it before staging geometry.
    if (plainroot::ui::widgets::cancel_hidden_rubber_band_internal(context)) {
      if (context->root == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      resolve_responsive_views();
    }
    plainroot::ui::widgets::update_style_opacity_targets_internal(context);
    plainroot_ui_layout_stage staged;
    staged.reserve(context->widgets.size());
    plainroot::ui::widgets::stage_layout_internal(context->root, *bounds, staged);
    if (keep_scroll_focus && context->focused == focused &&
        std::any_of(staged.begin(), staged.end(), [focused](const auto& entry) {
          return entry.first == focused && entry.second.width > 0.0F &&
                 entry.second.height > 0.0F;
        })) {
      for (const auto& [widget, rect] : staged) widget->bounds = rect;
      // Reflow can move a visible keyboard target past the retained scroll offset.
      if (!accessible_widget_geometry(focused).showing &&
          plainroot::ui::widgets::scroll_area_keep_visible_internal(context, focused)) {
        staged.clear();
        plainroot::ui::widgets::stage_layout_internal(context->root, *bounds, staged);
      }
    }
    if (context->open_menu != nullptr && context->open_menu->menu_open) {
      auto* anchored_menu = context->open_menu;
      while (anchored_menu->menu_parent != nullptr)
        anchored_menu = anchored_menu->menu_parent;
      auto* anchor = anchored_menu->menu_anchor;
      if (anchor != nullptr) {
        const auto anchor_stage = std::find_if(
            staged.begin(), staged.end(), [anchor](const auto& entry) {
              return entry.first == anchor;
            });
        const auto& anchor_bounds = anchor_stage == staged.end()
            ? anchor->bounds : anchor_stage->second;
        constexpr float kPopupViewportInset = 8.0F;
        const float inset_x = std::min(kPopupViewportInset, bounds->width * 0.5F);
        const float inset_y = std::min(kPopupViewportInset, bounds->height * 0.5F);
        float visible_left = std::max(anchor_bounds.x, bounds->x + inset_x);
        float visible_top = std::max(anchor_bounds.y, bounds->y + inset_y);
        float visible_right = std::min(
            anchor_bounds.x + anchor_bounds.width,
            bounds->x + bounds->width - inset_x);
        float visible_bottom = std::min(
            anchor_bounds.y + anchor_bounds.height,
            bounds->y + bounds->height - inset_y);
        for (auto* ancestor = anchor->parent; ancestor != nullptr;
             ancestor = ancestor->parent) {
          if (ancestor->role != PLAINROOT_UI_WIDGET_SCROLL_AREA) continue;
          visible_left = std::max(visible_left, ancestor->viewport_bounds.x);
          visible_top = std::max(visible_top, ancestor->viewport_bounds.y);
          visible_right = std::min(
              visible_right,
              ancestor->viewport_bounds.x + ancestor->viewport_bounds.width);
          visible_bottom = std::min(
              visible_bottom,
              ancestor->viewport_bounds.y + ancestor->viewport_bounds.height);
        }
        const bool anchor_is_in_root = [&] {
          for (auto* widget = anchor; widget != nullptr;
               widget = widget->parent)
            if (widget == context->root) return true;
          return false;
        }();
        const bool anchor_was_staged = anchor_stage != staged.end();
        if ((anchor_is_in_root && !anchor_was_staged) ||
            visible_right <= visible_left || visible_bottom <= visible_top)
          plainroot::ui::widgets::menu_close_internal(context, true);
      }
    }
    if (context->open_menu != nullptr && context->open_menu->menu_open) {
      constexpr float kPopupViewportInset = 8.0F;
      const float inset_x = std::min(kPopupViewportInset, bounds->width * 0.5F);
      const float inset_y = std::min(kPopupViewportInset, bounds->height * 0.5F);
      const float safe_x = bounds->x + inset_x;
      const float safe_y = bounds->y + inset_y;
      const float safe_width = std::max(0.0F, bounds->width - 2.0F * inset_x);
      const float safe_height = std::max(0.0F, bounds->height - 2.0F * inset_y);
      const float safe_right = safe_x + safe_width;
      const float safe_bottom = safe_y + safe_height;
      std::vector<plainroot_ui_widget*> menu_chain;
      for (auto* menu = context->open_menu; menu != nullptr;
           menu = menu->menu_parent)
        menu_chain.push_back(menu);
      std::reverse(menu_chain.begin(), menu_chain.end());
      for (auto* menu : menu_chain) {
        float desired_width = 192.0F;
        float desired_height = 0.0F;
        for (const auto* item : menu->children) {
          const auto size = plainroot::ui::widgets::natural_size_internal(item);
          desired_width = std::max(desired_width, size.width + 32.0F);
          desired_height += size.height;
        }
        const float width = std::min(desired_width, safe_width);
        float height = std::min(desired_height, safe_height);
        if (menu->menu_max_height > 0.0F)
          height = std::min(height, menu->menu_max_height);
        float x = safe_x;
        float y = safe_y;
        const bool rtl = plainroot::ui::widgets::text_direction_internal(menu) ==
                         PLAINROOT_UI_TEXT_RTL;
        if (menu->menu_parent_item != nullptr) {
          const auto anchor_rect = std::find_if(
              staged.begin(), staged.end(), [menu](const auto& entry) {
                return entry.first == menu->menu_parent_item;
              });
          const auto& anchor = anchor_rect == staged.end()
              ? menu->menu_parent_item->bounds : anchor_rect->second;
          auto *parent_menu = menu->menu_parent;
          const float right_x = parent_menu->bounds.x +
                                parent_menu->bounds.width;
          const float left_x = parent_menu->bounds.x - width;
          const bool right_fits = right_x >= safe_x &&
                                  right_x + width <= safe_right;
          const bool left_fits = left_x >= safe_x &&
                                 left_x + width <= safe_right;
          const bool prefer_left = rtl;
          if ((prefer_left && left_fits) || (!prefer_left && right_fits)) {
            x = prefer_left ? left_x : right_x;
            y = anchor.y;
          } else if (prefer_left ? right_fits : left_fits) {
            x = prefer_left ? right_x : left_x;
            y = anchor.y;
          } else {
            // Cascading panels cannot share a narrow viewport without covering
            // their parent. Stack the child menu above or below it instead.
            const float below = std::max(
                0.0F, safe_bottom -
                          (parent_menu->bounds.y + parent_menu->bounds.height));
            const float above = std::max(
                0.0F, parent_menu->bounds.y - safe_y);
            if (below >= above) {
              y = parent_menu->bounds.y + parent_menu->bounds.height;
              height = std::min(height, below);
            } else {
              height = std::min(height, above);
              y = parent_menu->bounds.y - height;
            }
            // A nearly full-height parent can leave no separate slot. Keep a
            // usable child popup in the viewport as the final fallback.
            if (height <= 0.0F) {
              height = std::min(desired_height, safe_height);
              y = safe_y;
            }
            x = std::clamp(parent_menu->bounds.x, safe_x,
                           std::max(safe_x, safe_right - width));
          }
        } else if (menu->menu_has_pointer_position) {
          x = menu->menu_pointer_x;
          y = menu->menu_pointer_y;
        } else if (menu->menu_anchor != nullptr) {
          const auto anchor_rect = std::find_if(
              staged.begin(), staged.end(), [menu](const auto& entry) {
                return entry.first == menu->menu_anchor;
              });
          const auto& anchor = anchor_rect == staged.end()
              ? menu->menu_anchor->bounds : anchor_rect->second;
          const float preferred_x = rtl
              ? anchor.x + anchor.width - width : anchor.x;
          const bool preferred_fits = preferred_x >= safe_x &&
              preferred_x + width <= safe_right;
          if (preferred_fits) {
            x = preferred_x;
          } else {
            const float flipped_x = rtl
                ? anchor.x + anchor.width : anchor.x - width;
            const bool flipped_fits = flipped_x >= safe_x &&
                flipped_x + width <= safe_right;
            // Keep an anchored popup attached to its trigger when the normal
            // logical alignment would overflow the viewport. Clamp only when
            // neither side has enough room for the full menu.
            x = flipped_fits ? flipped_x : preferred_x;
          }
          const float below_space = std::max(
              0.0F, safe_bottom - (anchor.y + anchor.height));
          const float above_space = std::max(0.0F, anchor.y - safe_y);
          if (height <= below_space) {
            y = anchor.y + anchor.height;
          } else if (height <= above_space) {
            y = anchor.y - height;
          } else if (below_space >= above_space) {
            height = std::min(height, below_space);
            y = anchor.y + anchor.height;
          } else {
            height = std::min(height, above_space);
            y = anchor.y - height;
          }
        }
        x = std::clamp(x, safe_x, std::max(safe_x, safe_right - width));
        y = std::clamp(y, safe_y, std::max(safe_y, safe_bottom - height));
        menu->bounds = child_rect(x, y, width, height);
        const bool scrollable = desired_height > height;
        const float scrollbar_gutter = scrollable ? 12.0F : 0.0F;
        const float item_x = x + 8.0F + (rtl ? scrollbar_gutter : 0.0F);
        const float item_width = std::max(
            0.0F, width - 16.0F - scrollbar_gutter);
        stage_popup_rows(menu, menu->bounds, desired_height, item_x, item_width, staged);
      }
    }
    if (context->snackbar_widget != nullptr) {
      auto *snackbar = context->snackbar_widget;
      const Size preferred =
          plainroot::ui::widgets::natural_size_internal(snackbar);
      const float max_width = std::max(0.0F, bounds->width - 32.0F);
      const float width = std::min(
          max_width, std::min(560.0F, std::max(288.0F, preferred.width)));
      const float height = std::min(
          bounds->height, std::max(48.0F, preferred.height));
      const float x = bounds->x + (bounds->width - width) * 0.5F;
      const float y = std::max(bounds->y,
          bounds->y + bounds->height - height - 24.0F);
      plainroot::ui::widgets::stage_layout_internal(
          snackbar, child_rect(x, y, width, height), staged);
    }
    plainroot_ui_rect_v1 modal_panel{};
    if (context->modal_root != nullptr) {
      const bool is_sheet = context->modal_sheet_edge != 0;
      const bool compact_sheet = is_sheet && bounds->width < 600.0F;
      if (context->modal_sheet_adaptive && !context->modal_sheet_dragging)
        context->modal_sheet_edge = compact_sheet
            ? PLAINROOT_UI_SHEET_BOTTOM : PLAINROOT_UI_SHEET_END;
      const float margin = is_sheet
          ? (compact_sheet ? 0.0F
             : bounds->width < 840.0F ? 24.0F : 32.0F)
          : std::min(
                plainroot::ui::widgets::spacing_token_internal(
                    context, PLAINROOT_UI_SPACE_2),
                plainroot::ui::widgets::spacing_token_internal(
                    context, PLAINROOT_UI_SPACE_4));
      const float padding = is_sheet
          ? (compact_sheet ? 24.0F : 32.0F)
          : plainroot::ui::widgets::spacing_token_internal(
                context, PLAINROOT_UI_SPACE_4);
      const float available_width = std::max(0.0F, bounds->width - 2.0F * margin);
      const float available_height = std::max(0.0F, bounds->height - 2.0F * margin);
      const Size preferred = plainroot::ui::widgets::natural_size_internal(
          context->modal_root);
      const bool bottom_sheet =
          context->modal_sheet_edge == PLAINROOT_UI_SHEET_BOTTOM;
      const bool end_sheet = context->modal_sheet_edge == PLAINROOT_UI_SHEET_END;
      const bool start_sheet = context->modal_sheet_edge == PLAINROOT_UI_SHEET_START;
      const float preferred_sheet_width = bottom_sheet ? 640.0F : 420.0F;
      const float wanted_width = context->modal_options.width > 0.0F
          ? context->modal_options.width
          : (is_sheet
                 ? std::min(preferred_sheet_width, available_width)
                 : preferred.width + 2.0F * padding);
      modal_panel.struct_size = sizeof(modal_panel);
      modal_panel.width = std::min(wanted_width, available_width);
      const float inset_x = std::min(padding, modal_panel.width * 0.5F);
      const float wanted_height = context->modal_options.height > 0.0F
          ? context->modal_options.height
          : plainroot::ui::widgets::wrap_height_for_width_internal(
                context->modal_root,
                modal_panel.width - 2.0F * inset_x) + 2.0F * padding;
      modal_panel.height = std::min(wanted_height, available_height);
      const bool rtl = context->text_direction == PLAINROOT_UI_TEXT_RTL;
      if (bottom_sheet) {
        modal_panel.x = bounds->x + (bounds->width - modal_panel.width) * 0.5F;
        modal_panel.y = bounds->y + bounds->height - margin - modal_panel.height;
      } else if (end_sheet || start_sheet) {
        const bool at_left = end_sheet ? rtl : !rtl;
        modal_panel.x = at_left ? bounds->x + margin
                            : bounds->x + bounds->width - margin - modal_panel.width;
        modal_panel.y = bounds->y + margin;
        if (context->modal_options.height == 0.0F)
          modal_panel.height = available_height;
      } else {
        modal_panel.x = bounds->x + (bounds->width - modal_panel.width) * 0.5F;
        modal_panel.y = bounds->y + (bounds->height - modal_panel.height) * 0.5F;
      }
      const float inset_y = std::min(padding, modal_panel.height * 0.5F);
      const size_t modal_stage_start = staged.size();
      plainroot::ui::widgets::stage_layout_internal(context->modal_root,
          child_rect(modal_panel.x + inset_x, modal_panel.y + inset_y,
                     modal_panel.width - 2.0F * inset_x,
                     modal_panel.height - 2.0F * inset_y), staged);
      if (context->modal_sheet_edge != 0 &&
          (context->modal_sheet_animating || context->modal_sheet_dragging)) {
        const float progress = std::clamp(
            context->modal_sheet_transition.progress, 0.0F, 1.0F);
        const float extent = context->modal_sheet_edge == PLAINROOT_UI_SHEET_BOTTOM
            ? modal_panel.height : modal_panel.width;
        const float travel = extent + (context->modal_sheet_dragging ? 0.0F : margin);
        const float offset = (1.0F - progress) * travel;
        const float offset_x = end_sheet || start_sheet
            ? ((end_sheet ? rtl : !rtl) ? -offset : offset)
            : 0.0F;
        const float offset_y = context->modal_sheet_edge == PLAINROOT_UI_SHEET_BOTTOM
            ? offset
            : 0.0F;
        modal_panel.x += offset_x;
        modal_panel.y += offset_y;
        for (size_t index = modal_stage_start; index < staged.size(); ++index) {
          auto& [widget, rect] = staged[index];
          const float layout_x = rect.x;
          const float layout_y = rect.y;
          rect.x += offset_x;
          rect.y += offset_y;
          // Scroll viewport geometry is stored separately from staged bounds.
          // Keep it aligned for clipping, scrollbar rendering, and hit testing;
          // skip hidden areas whose cached geometry was not laid out this pass.
          if (widget->role == PLAINROOT_UI_WIDGET_SCROLL_AREA &&
              widget->content_bounds.x == layout_x &&
              widget->content_bounds.y == layout_y) {
            widget->viewport_bounds.x += offset_x;
            widget->viewport_bounds.y += offset_y;
            widget->content_bounds.x += offset_x;
            widget->content_bounds.y += offset_y;
          }
        }
      }
      context->modal_sheet_handle_bounds = {};
      if (context->modal_sheet_edge != 0 &&
          context->modal_sheet_drag_enabled) {
        constexpr float handle_length = 40.0F;
        if (bottom_sheet) {
          /* Keep the grab handle's hit region above the content inset. */
          context->modal_sheet_handle_bounds = {
              sizeof(plainroot_ui_rect_v1),
              modal_panel.x + (modal_panel.width - handle_length) * 0.5F,
              modal_panel.y + 4.0F, handle_length, 16.0F};
        } else {
          const bool at_left = end_sheet ? rtl : !rtl;
          const float x = at_left
              ? modal_panel.x + modal_panel.width - 24.0F
              : modal_panel.x;
          context->modal_sheet_handle_bounds = {
              sizeof(plainroot_ui_rect_v1), x,
              modal_panel.y + (modal_panel.height - handle_length) * 0.5F,
              24.0F, handle_length};
        }
      }
    }
    for (const auto& [widget, rect] : staged) widget->bounds = rect;
    for (const auto& [widget, rect] : staged) {
      if (widget->role == PLAINROOT_UI_WIDGET_TEXT_FIELD)
        plainroot::ui::widgets::update_text_field_scroll_internal(widget);
      if (widget->role != PLAINROOT_UI_WIDGET_TEXT_AREA) continue;
      const auto result = plainroot::ui::widgets::reflow_text_area_internal(widget);
      if (result != PLAINROOT_UI_RESULT_OK) return result;
    }
    if (auto* dropdown = context->open_dropdown) {
      const size_t start = staged.size();
      if (std::none_of(staged.begin(), staged.end(), [dropdown](const auto& entry) {
            return entry.first == dropdown;
          }))
        (void)plainroot_ui_dropdown_set_open_v1(dropdown, 0);
      else
        stage_dropdown_popup(dropdown, *bounds, staged);
      for (size_t i = start; i < staged.size(); ++i)
        staged[i].first->bounds = staged[i].second;
    }
    for (const auto& [widget, rect] : staged) {
      if (widget->role != PLAINROOT_UI_WIDGET_LABEL &&
          widget->role != PLAINROOT_UI_WIDGET_DROPDOWN)
        continue;
      float available_width = rect.width;
      if (widget->role == PLAINROOT_UI_WIDGET_DROPDOWN) {
        const float outline = context->focused == widget
            ? std::max(2.0F, context->theme.focus_width) : 0.0F;
        const float pad_left =
            plainroot::ui::widgets::styled_padding_internal(
                widget, 0, plainroot::ui::widgets::spacing_token_internal(
                    context, PLAINROOT_UI_SPACE_4));
        const float pad_right =
            plainroot::ui::widgets::styled_padding_internal(
                widget, 2, plainroot::ui::widgets::spacing_token_internal(
                    context, PLAINROOT_UI_SPACE_4));
        available_width = std::max(0.0F, rect.width - 2.0F * outline -
            pad_left - pad_right -
            plainroot::ui::widgets::kDropdownIndicatorReserve);
      }
      const auto result =
          plainroot::ui::widgets::update_label_ellipsis_internal(
              widget, available_width);
      if (result != PLAINROOT_UI_RESULT_OK) return result;
    }
    for (const auto& [widget, rect] : staged) {
      if (widget->role != PLAINROOT_UI_WIDGET_TABS ||
          widget->children.empty())
        continue;
      const float tab_width = rect.width /
          static_cast<float>(widget->children.size());
      const float label_width = std::max(0.0F, tab_width - 32.0F);
      for (auto* tab : widget->children) {
        const auto result =
            plainroot::ui::widgets::update_label_ellipsis_internal(
                tab, label_width);
        if (result != PLAINROOT_UI_RESULT_OK) return result;
      }
    }
    for (const auto& [widget, rect] : staged) {
      if (widget->role != PLAINROOT_UI_WIDGET_RICH_TEXT || rect.width <= 0.0F)
        continue;
      const auto result =
          plainroot::ui::widgets::rebuild_rich_text_internal(widget, rect.width);
      if (result != PLAINROOT_UI_RESULT_OK) return result;
    }
    context->modal_panel_bounds = modal_panel;
    context->laid_out = true;
    context->has_layout = true;
    if (context->theme.reduced_motion == 0U &&
        context->theme.motion_scale > 0.0F) {
      if (context->modal_sheet_animating)
        context->has_active_animations = true;
      for (const auto& owned : context->widgets) {
        if (owned->role == PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR &&
            !owned->progress_determinate && !owned->progress_paused &&
            owned->bounds.width > 0.0F &&
            owned->bounds.height > 0.0F) {
          context->has_active_animations = true;
          break;
        }
      }
    }
    return PLAINROOT_UI_RESULT_OK;
  } catch (plainroot_ui_result_v1 result) {
    return result;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }
}
