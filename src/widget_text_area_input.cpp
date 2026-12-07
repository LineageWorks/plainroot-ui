#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "widget_text_area_internal.hpp"

namespace plainroot::ui::widgets {
namespace {

float line_origin_x(const plainroot_ui_widget* widget,
                    const plainroot_ui_text_line& line) {
  const auto* context = widget->owner;
  const bool rtl = text_direction_internal(widget) == PLAINROOT_UI_TEXT_RTL;
  const float outline = context != nullptr && context->focused == widget
                            ? std::max(2.0F, context->theme.focus_width)
                            : 0.0F;
  const float area_x = widget->bounds.x + outline;
  const float area_width =
      std::max(0.0F, widget->bounds.width - 2.0F * outline);
  const float left =
      styled_padding_internal(
          widget, 0, spacing_token_internal(context, PLAINROOT_UI_SPACE_2)) +
      (rtl ? kTextAreaScrollBarGutter : 0.0F);
  const float right = styled_padding_internal(
      widget, 2, spacing_token_internal(context, PLAINROOT_UI_SPACE_2)) +
      (rtl ? 0.0F : kTextAreaScrollBarGutter);
  const float line_number_gutter =
      text_area_line_number_gutter_width_internal(widget);
  const float content_left = left + (rtl ? 0.0F : line_number_gutter);
  const float content_right = right + (rtl ? line_number_gutter : 0.0F);
  return rtl ? area_x + content_left +
                   std::max(0.0F,
                            area_width - content_left - content_right -
                                line.metrics.advance_x)
             : area_x + content_left;
}

bool exact_stop_index(const plainroot_ui_text_line& line, size_t offset,
                      uint32_t affinity, size_t* visual_index) {
  const auto& indices = line.logical_caret_stop_indices;
  const auto& stops = line.visual_caret_stops;
  auto found = std::lower_bound(
      indices.begin(), indices.end(), std::pair{offset, affinity},
      [&stops](size_t index, const auto& key) {
        const auto& stop = stops[index];
        return std::pair<size_t, uint32_t>{stop.utf8_offset, stop.affinity} <
               key;
      });
  if (found == indices.end()) return false;
  const auto& stop = stops[*found];
  if (stop.utf8_offset != offset || stop.affinity != affinity) return false;
  *visual_index = *found;
  return true;
}

size_t line_index_for_cursor(const plainroot_ui_widget* widget, size_t cursor,
                             uint32_t affinity) {
  const auto& lines = widget->text_lines;
  const auto after = std::upper_bound(lines.begin(), lines.end(), cursor,
      [](size_t offset, const auto& line) { return offset < line.start; });
  if (after == lines.begin()) return 0;
  size_t index = static_cast<size_t>(after - lines.begin() - 1);
  if (lines[index].continuation && cursor == lines[index].start &&
      affinity == PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING)
    --index;
  return index;
}

uint32_t row_affinity(const plainroot_ui_text_line& line, size_t offset,
                      uint32_t affinity) {
  if (offset == 0 && line.continuation)
    return PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
  if (offset == line.length && line.soft_end)
    return PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING;
  return affinity;
}

bool set_cursor_from_x(plainroot_ui_text_line* line, float x,
                       size_t* local_offset, uint32_t* affinity) {
  if (line == nullptr || local_offset == nullptr || affinity == nullptr)
    return false;
  plainroot_render_text_caret_stop_v1 stop{};
  stop.struct_size = sizeof(stop);
  if (!plainroot_render_text_layout_hit_test_v1(line->layout, x, &stop))
    return false;
  const size_t display_offset = std::min<size_t>(
      stop.utf8_offset, text_line_display_length_internal(*line));
  *local_offset = std::min(
      text_line_display_to_source_internal(*line, display_offset),
      line->length);
  *affinity = row_affinity(*line, *local_offset, stop.affinity);
  return true;
}

bool current_visual_stop(plainroot_ui_text_line* line, size_t byte_offset,
                         uint32_t affinity, size_t* visual_index) {
  if (!ensure_text_line_caret_map_internal(line)) return false;
  const size_t local = byte_offset <= line->start
                           ? 0
                           : std::min(byte_offset - line->start, line->length);
  if (exact_stop_index(*line, local, affinity, visual_index)) return true;
  plainroot_render_text_caret_stop_v1 stop{};
  stop.struct_size = sizeof(stop);
  if (!text_line_caret_stop_internal(line, local, affinity, &stop))
    return false;
  return exact_stop_index(*line, stop.utf8_offset, stop.affinity, visual_index);
}

}  // namespace

size_t text_area_cursor_from_xy_internal(plainroot_ui_widget* widget, float x,
                                         float y, uint32_t* affinity) {
  if (widget == nullptr || widget->text_lines.empty()) {
    if (affinity != nullptr)
      *affinity = PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
    return 0;
  }
  const float pad_top = styled_padding_internal(
      widget, 1, spacing_token_internal(widget->owner, PLAINROOT_UI_SPACE_2));
  const auto& first = widget->text_lines.front();
  const float line_height =
      std::max(1.0F, first.metrics.ascent + first.metrics.descent +
                         first.metrics.line_gap);
  const float relative_y = std::max(0.0F, y - widget->bounds.y - pad_top);
  const size_t row = std::min(static_cast<size_t>(relative_y / line_height),
                              text_area_visible_rows_internal(widget) - 1);
  const size_t line_index =
      std::min(widget->first_visible_line + row, widget->text_lines.size() - 1);
  auto& line = widget->text_lines[line_index];
  size_t local_offset = 0;
  uint32_t local_affinity = PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
  if (!set_cursor_from_x(&line, x - line_origin_x(widget, line), &local_offset,
                         &local_affinity)) {
    local_offset = 0;
  }
  if (affinity != nullptr) *affinity = local_affinity;
  return line.start + local_offset;
}

size_t text_area_line_at_y_internal(const plainroot_ui_widget* widget,
                                    float y) {
  if (widget == nullptr || widget->text_lines.empty()) return 0;
  const float pad = styled_padding_internal(
      widget, 1, spacing_token_internal(widget->owner, PLAINROOT_UI_SPACE_2));
  const auto& first = widget->text_lines.front();
  const float line_height =
      std::max(1.0F, first.metrics.ascent + first.metrics.descent +
                         first.metrics.line_gap);
  const float relative_y = std::max(0.0F, y - widget->bounds.y - pad);
  const size_t row = std::min(static_cast<size_t>(relative_y / line_height),
                              text_area_visible_rows_internal(widget) - 1);
  return std::min(widget->first_visible_line + row,
                  widget->text_lines.size() - 1);
}

void text_area_auto_scroll_internal(plainroot_ui_widget* widget, float y) {
  if (widget == nullptr || widget->text_lines.size() <= widget->visible_lines)
    return;
  const float pad_top = styled_padding_internal(
      widget, 1, spacing_token_internal(widget->owner, PLAINROOT_UI_SPACE_2));
  const float pad_bottom = styled_padding_internal(
      widget, 3, spacing_token_internal(widget->owner, PLAINROOT_UI_SPACE_2));
  if (y < widget->bounds.y + pad_top && widget->first_visible_line > 0) {
    --widget->first_visible_line;
  } else if (y > widget->bounds.y + widget->bounds.height - pad_bottom &&
             widget->first_visible_line + text_area_visible_rows_internal(widget) <
                 widget->text_lines.size()) {
    ++widget->first_visible_line;
  }
}

void text_area_line_bounds_internal(const plainroot_ui_widget* widget,
                                    size_t line_index, size_t* begin,
                                    size_t* end) {
  if (begin == nullptr || end == nullptr) return;
  if (widget == nullptr || widget->text_lines.empty()) {
    *begin = *end = 0;
    return;
  }
  line_index = std::min(line_index, widget->text_lines.size() - 1);
  const auto& line = widget->text_lines[line_index];
  *begin = line.start;
  *end = line.start + line.length;
  if (*end < widget->text.size() && widget->text[*end] == '\n') ++*end;
}

size_t text_area_line_index_for_cursor_internal(
    const plainroot_ui_widget* widget, size_t cursor) {
  if (widget == nullptr || widget->text_lines.empty()) return 0;
  return line_index_for_cursor(widget, cursor, widget->cursor_affinity);
}

void text_area_move_horizontal_internal(plainroot_ui_widget* widget, bool right,
                                        bool extend_selection) {
  if (widget == nullptr || widget->text_lines.empty()) return;
  const size_t line_index = text_area_line_index_for_cursor_internal(widget, widget->cursor);
  auto& line = widget->text_lines[line_index];
  const bool rtl = line.direction == PLAINROOT_UI_TEXT_RTL;
  if (!extend_selection && widget->cursor != widget->selection_anchor) {
    const bool choose_logical_end = right != rtl;
    const size_t begin = std::min(widget->cursor, widget->selection_anchor);
    const size_t end = std::max(widget->cursor, widget->selection_anchor);
    const size_t target = choose_logical_end ? end : begin;
    const uint32_t affinity = target == widget->cursor
                                  ? widget->cursor_affinity
                                  : widget->selection_anchor_affinity;
    widget->cursor = target;
    widget->cursor_affinity = affinity;
    widget->selection_anchor = widget->cursor;
    widget->selection_anchor_affinity = widget->cursor_affinity;
    widget->text_area_preferred_caret_x_valid = false;
    return;
  }

  size_t visual_index = 0;
  if (!current_visual_stop(&line, widget->cursor, widget->cursor_affinity,
                           &visual_index))
    return;

  const auto& stops = line.visual_caret_stops;
  if ((right && visual_index + 1 < stops.size()) ||
      (!right && visual_index > 0)) {
    visual_index = right ? visual_index + 1 : visual_index - 1;
    const auto& stop = stops[visual_index];
    widget->cursor = line.start + stop.utf8_offset;
    widget->cursor_affinity = row_affinity(line, stop.utf8_offset, stop.affinity);
  } else {
    const bool logical_forward = right != rtl;
    const size_t target_index =
        logical_forward
            ? line_index + 1
            : (line_index == 0 ? widget->text_lines.size() : line_index - 1);
    if (target_index >= widget->text_lines.size()) return;
    auto& target = widget->text_lines[target_index];
    const size_t target_offset = logical_forward ? 0 : target.length;
    const uint32_t target_affinity =
        logical_forward ? PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING
                        : PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING;
    plainroot_render_text_caret_stop_v1 stop{};
    stop.struct_size = sizeof(stop);
    if (!text_line_caret_stop_internal(&target, target_offset, target_affinity,
                                       &stop))
      return;
    widget->cursor = target.start + stop.utf8_offset;
    widget->cursor_affinity = row_affinity(target, stop.utf8_offset, stop.affinity);
  }
  if (!extend_selection) {
    widget->selection_anchor = widget->cursor;
    widget->selection_anchor_affinity = widget->cursor_affinity;
  }
  widget->text_area_preferred_caret_x_valid = false;
}

void text_area_move_vertical_internal(plainroot_ui_widget* widget, bool down,
                                      bool extend_selection, size_t rows) {
  if (widget == nullptr || widget->text_lines.empty()) return;
  const size_t current_index = text_area_line_index_for_cursor_internal(widget, widget->cursor);
  const size_t last_index = widget->text_lines.size() - 1;
  const size_t target_index = down
      ? current_index + std::min(rows, last_index - current_index)
      : current_index - std::min(rows, current_index);
  if (target_index == current_index) return;
  auto& current = widget->text_lines[current_index];
  auto& target = widget->text_lines[target_index];
  plainroot_render_text_caret_stop_v1 current_stop{};
  current_stop.struct_size = sizeof(current_stop);
  if (!text_line_caret_stop_internal(&current, widget->cursor - current.start,
                                     widget->cursor_affinity, &current_stop))
    return;

  if (!widget->text_area_preferred_caret_x_valid) {
    widget->text_area_preferred_caret_x =
        line_origin_x(widget, current) + current_stop.x;
    widget->text_area_preferred_caret_x_valid = true;
  }
  size_t target_local = 0;
  uint32_t target_affinity = PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
  const float local_x =
      widget->text_area_preferred_caret_x - line_origin_x(widget, target);
  if (!set_cursor_from_x(&target, local_x, &target_local, &target_affinity))
    return;
  const size_t target_cursor = target.start + target_local;
  const bool selection_changed = target_cursor != widget->cursor ||
      (!extend_selection && target_cursor != widget->selection_anchor);
  widget->cursor = target_cursor;
  widget->cursor_affinity = target_affinity;
  if (!extend_selection) {
    widget->selection_anchor = widget->cursor;
    widget->selection_anchor_affinity = widget->cursor_affinity;
  }
  // A moved caret also needs publishing when no layout change occurred.
  if (selection_changed)
    queue_accessibility_change_internal(widget->owner, widget->accessibility_id,
                                        PLAINROOT_UI_ACCESSIBILITY_CHANGE_VALUE);
}

size_t text_area_previous_grapheme_internal(plainroot_ui_widget* widget) {
  if (widget == nullptr || widget->text_lines.empty()) return 0;
  const size_t line_index = line_index_for_cursor(
      widget, widget->cursor, PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING);
  auto& line = widget->text_lines[line_index];
  if (!ensure_text_line_caret_map_internal(&line)) return widget->cursor;
  const size_t local = widget->cursor <= line.start
                           ? 0
                           : std::min(widget->cursor - line.start, line.length);
  const auto& indices = line.logical_caret_stop_indices;
  const auto& stops = line.visual_caret_stops;
  auto first_not_before =
      std::lower_bound(indices.begin(), indices.end(), local,
                       [&stops](size_t index, size_t offset) {
                         return stops[index].utf8_offset < offset;
                       });
  if (first_not_before != indices.begin()) {
    const size_t previous_offset = stops[*(first_not_before - 1)].utf8_offset;
    return line.start + previous_offset;
  }
  if (line_index > 0 && widget->cursor == line.start) return widget->cursor - 1;
  return widget->cursor;
}

size_t text_area_next_grapheme_internal(plainroot_ui_widget* widget) {
  if (widget == nullptr || widget->text_lines.empty()) return 0;
  const size_t line_index = line_index_for_cursor(
      widget, widget->cursor, PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING);
  auto& line = widget->text_lines[line_index];
  if (!ensure_text_line_caret_map_internal(&line)) return widget->cursor;
  const size_t local = widget->cursor <= line.start
                           ? 0
                           : std::min(widget->cursor - line.start, line.length);
  const auto& indices = line.logical_caret_stop_indices;
  const auto& stops = line.visual_caret_stops;
  auto first_after =
      std::upper_bound(indices.begin(), indices.end(), local,
                       [&stops](size_t offset, size_t index) {
                         return offset < stops[index].utf8_offset;
                       });
  if (first_after != indices.end())
    return line.start + stops[*first_after].utf8_offset;
  if (line_index + 1 < widget->text_lines.size() &&
      widget->cursor == line.start + line.length)
    return widget->cursor + 1;
  return widget->cursor;
}

void text_area_reset_preferred_x_internal(plainroot_ui_widget* widget) {
  if (widget != nullptr) widget->text_area_preferred_caret_x_valid = false;
}

bool text_area_scroll_rows_internal(plainroot_ui_widget* widget, int32_t rows) {
  const auto visible = text_area_visible_rows_internal(widget);
  const auto total = widget->text_lines.size();
  const auto maximum = total > visible ? total - visible : 0;
  const auto next = static_cast<size_t>(std::clamp(
      static_cast<int64_t>(widget->first_visible_line) + rows,
      int64_t{0}, static_cast<int64_t>(maximum)));
  if (next == widget->first_visible_line) return false;
  widget->first_visible_line = next;
  mark_dirty(widget->owner);
  return true;
}

}  // namespace plainroot::ui::widgets
