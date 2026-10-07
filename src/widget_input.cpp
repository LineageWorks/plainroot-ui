#include "widgets_internal.hpp"
#include "widget_rich_text_internal.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <vector>

namespace {

bool contains(const lattice_ui_rect_v1& bounds, float x, float y) {
  return x >= bounds.x && y >= bounds.y && x < bounds.x + bounds.width &&
         y < bounds.y + bounds.height;
}

bool focusable(const lattice_ui_widget* widget) {
  return widget->role == LATTICE_UI_WIDGET_BUTTON ||
         widget->role == LATTICE_UI_WIDGET_SPLIT_BUTTON ||
         widget->role == LATTICE_UI_WIDGET_TEXT_FIELD ||
         widget->role == LATTICE_UI_WIDGET_TEXT_AREA ||
         widget->role == LATTICE_UI_WIDGET_CHECKBOX ||
         widget->role == LATTICE_UI_WIDGET_SWITCH ||
         widget->role == LATTICE_UI_WIDGET_SLIDER ||
         widget->role == LATTICE_UI_WIDGET_NUMBER_STEPPER ||
         widget->role == LATTICE_UI_WIDGET_DROPDOWN ||
         widget->role == LATTICE_UI_WIDGET_LINK ||
         widget->role == LATTICE_UI_WIDGET_DISCLOSURE ||
         widget->role == LATTICE_UI_WIDGET_RADIO_BUTTON ||
         widget->role == LATTICE_UI_WIDGET_BUTTON_GROUP_OPTION ||
         widget->role == LATTICE_UI_WIDGET_LIST_BOX_OPTION ||
         widget->role == LATTICE_UI_WIDGET_SPLIT_PANE ||
         widget->role == LATTICE_UI_WIDGET_TABS;
}

struct FocusTarget {
  lattice_ui_widget* widget = nullptr;
  size_t link_run = static_cast<size_t>(-1);
};

bool on_split_divider(const lattice_ui_widget* widget, float x, float y) {
  if (widget == nullptr || widget->role != LATTICE_UI_WIDGET_SPLIT_PANE ||
      widget->children.size() != 2)
    return false;
  const auto divider =
      lattice::ui::widgets::split_divider_bounds_internal(widget);
  const bool horizontal = widget->axis == LATTICE_UI_AXIS_HORIZONTAL;
  const float center = horizontal ? divider.x + divider.width * 0.5F
                                  : divider.y + divider.height * 0.5F;
  const float coordinate = horizontal ? x : y;
  return coordinate >= center - 5.0F && coordinate <= center + 5.0F &&
         (horizontal ? y >= divider.y && y <= divider.y + divider.height
                     : x >= divider.x && x <= divider.x + divider.width);
}

void set_split_from_pointer(lattice_ui_widget* widget, float x, float y) {
  if (widget == nullptr || widget->role != LATTICE_UI_WIDGET_SPLIT_PANE)
    return;
  const bool horizontal = widget->axis == LATTICE_UI_AXIS_HORIZONTAL;
  const float extent = horizontal ? widget->bounds.width : widget->bounds.height;
  const float origin = horizontal ? widget->bounds.x : widget->bounds.y;
  const float pointer = horizontal ? x : y;
  const float available = std::max(1.0F, extent - widget->split_divider_size);
  const float next = (pointer - origin - widget->split_divider_size * 0.5F) /
                     available;
  (void)lattice_ui_split_pane_set_ratio_v1(widget, next);
}

lattice_ui_widget* hit_test(lattice_ui_widget* widget, float x, float y) {
  if (widget == nullptr || !widget->enabled ||
      !contains(widget->bounds, x, y)) return nullptr;
  if (lattice::ui::widgets::tabs_header_contains_internal(widget, x, y))
    return widget;
  if (on_split_divider(widget, x, y)) return widget;
  if (widget->role == LATTICE_UI_WIDGET_TEXT_AREA &&
      x >= widget->bounds.x + widget->bounds.width - 14.0F &&
      lattice::ui::widgets::text_area_thumb_height_internal(widget) > 0.0F)
    return widget;
  if (widget->role == LATTICE_UI_WIDGET_SCROLL_AREA &&
      y >= widget->viewport_bounds.y + widget->viewport_bounds.height &&
      lattice::ui::widgets::scroll_area_thumb_width_internal(widget) > 0.0F)
    return widget;
  if (widget->role == LATTICE_UI_WIDGET_SCROLL_AREA &&
      x >= widget->viewport_bounds.x + widget->viewport_bounds.width &&
      lattice::ui::widgets::scroll_area_thumb_height_internal(widget) > 0.0F)
    return widget;
  if (widget->role == LATTICE_UI_WIDGET_SCROLL_AREA &&
      !lattice::ui::widgets::scroll_area_viewport_contains_internal(
          widget, x, y))
    return nullptr;
  if (widget->role == LATTICE_UI_WIDGET_VIEW_SWITCHER ||
      widget->role == LATTICE_UI_WIDGET_TABS) {
    if (widget->active_index < widget->children.size())
      return hit_test(widget->children[widget->active_index], x, y);
  } else {
    for (auto child = widget->children.rbegin();
         child != widget->children.rend(); ++child) {
      if (auto* hit = hit_test(*child, x, y)) return hit;
    }
  }
  if (widget->role == LATTICE_UI_WIDGET_LABEL && widget->parent != nullptr &&
      widget->parent->role == LATTICE_UI_WIDGET_FORM_FIELD) {
    for (auto* sibling : widget->parent->children)
      if (focusable(sibling)) return sibling;
  }
  return focusable(widget) || widget->role == LATTICE_UI_WIDGET_RICH_TEXT
      ? widget : nullptr;
}

lattice_ui_widget* hover_test(lattice_ui_widget* widget, float x, float y) {
  if (widget == nullptr || !widget->enabled ||
      !contains(widget->bounds, x, y))
    return nullptr;
  if (lattice::ui::widgets::tabs_header_contains_internal(widget, x, y) ||
      on_split_divider(widget, x, y))
    return widget;
  if (widget->role == LATTICE_UI_WIDGET_TEXT_AREA &&
      x >= widget->bounds.x + widget->bounds.width - 14.0F &&
      lattice::ui::widgets::text_area_thumb_height_internal(widget) > 0.0F)
    return widget;
  if (widget->role == LATTICE_UI_WIDGET_SCROLL_AREA &&
      y >= widget->viewport_bounds.y + widget->viewport_bounds.height &&
      lattice::ui::widgets::scroll_area_thumb_width_internal(widget) > 0.0F)
    return widget;
  if (widget->role == LATTICE_UI_WIDGET_SCROLL_AREA &&
      x >= widget->viewport_bounds.x + widget->viewport_bounds.width &&
      lattice::ui::widgets::scroll_area_thumb_height_internal(widget) > 0.0F)
    return widget;
  if (widget->role == LATTICE_UI_WIDGET_SCROLL_AREA &&
      !lattice::ui::widgets::scroll_area_viewport_contains_internal(
          widget, x, y))
    return nullptr;
  if (widget->role == LATTICE_UI_WIDGET_VIEW_SWITCHER ||
      widget->role == LATTICE_UI_WIDGET_TABS) {
    if (widget->active_index < widget->children.size()) {
      if (auto* child = hover_test(widget->children[widget->active_index], x, y))
        return child;
    }
  } else {
    for (auto child = widget->children.rbegin();
         child != widget->children.rend(); ++child) {
      if (auto* hit = hover_test(*child, x, y)) return hit;
    }
  }
  return widget;
}

void update_hover(lattice_ui_context* context, float x, float y) {
  auto* previous = context->hovered;
  if (context->modal_root != nullptr &&
      !contains(context->modal_panel_bounds, x, y)) {
    context->hovered = nullptr;
  } else {
    auto* root = context->modal_root == nullptr ? context->root
                                                : context->modal_root;
    auto* option = lattice::ui::widgets::dropdown_hit_option_internal(root, x, y);
    context->hovered = option == nullptr ? hover_test(root, x, y) : option;
  }
  if (context->hovered != previous)
    lattice::ui::widgets::mark_dirty(context);
}

void collect_focusable(lattice_ui_widget* widget,
                       std::vector<FocusTarget>& output) {
  if (widget == nullptr || !widget->enabled) return;
  if (widget->role == LATTICE_UI_WIDGET_RADIO_GROUP ||
      widget->role == LATTICE_UI_WIDGET_BUTTON_GROUP ||
      widget->role == LATTICE_UI_WIDGET_LIST_BOX) {
    auto selected = std::find_if(widget->children.begin(), widget->children.end(),
        [widget](const lattice_ui_widget* option) {
          return widget->has_selected_value &&
                 option->radio_value == widget->selected_value;
        });
    if (selected == widget->children.end() && !widget->children.empty())
      selected = widget->children.begin();
    if (selected != widget->children.end()) output.push_back({*selected});
    return;
  }
  if (widget->role == LATTICE_UI_WIDGET_RICH_TEXT) {
    bool has_links = false;
    for (size_t index = 0; index < widget->rich_text_runs.size(); ++index) {
      const auto& run = widget->rich_text_runs[index];
      if (run.activated != nullptr && !run.link_uri.empty()) {
        output.push_back({widget, index});
        has_links = true;
      }
    }
    if (!has_links) output.push_back({widget});
    return;
  }
  if (focusable(widget)) output.push_back({widget});
  if (widget->role == LATTICE_UI_WIDGET_DISCLOSURE && !widget->expanded)
    return;
  if (widget->role == LATTICE_UI_WIDGET_DROPDOWN) return;
  if (widget->role == LATTICE_UI_WIDGET_VIEW_SWITCHER ||
      widget->role == LATTICE_UI_WIDGET_TABS) {
    if (widget->active_index < widget->children.size())
      collect_focusable(widget->children[widget->active_index], output);
    return;
  }
  for (auto* child : widget->children) collect_focusable(child, output);
}

void focus_next(lattice_ui_context* context, bool backwards) {
  std::vector<FocusTarget> focusables;
  collect_focusable(context->modal_root == nullptr ? context->root
                                                    : context->modal_root,
                    focusables);
  if (focusables.empty()) {
    context->focused = nullptr;
    context->focused_link_run = static_cast<size_t>(-1);
    return;
  }
  auto current = std::find_if(focusables.begin(), focusables.end(),
      [context](const FocusTarget& target) {
        return target.widget == context->focused &&
               target.link_run == context->focused_link_run;
      });
  if (current == focusables.end()) {
    const auto& target = backwards ? focusables.back() : focusables.front();
    context->focused = target.widget;
    context->focused_link_run = target.link_run;
    if (target.link_run != static_cast<size_t>(-1))
      target.widget->active_link_run = target.link_run;
    lattice::ui::widgets::scroll_area_keep_visible_internal(
        context, context->focused);
    return;
  }
  const auto index = static_cast<size_t>(current - focusables.begin());
  const auto next = backwards
                        ? (index + focusables.size() - 1) % focusables.size()
                        : (index + 1) % focusables.size();
  const auto& target = focusables[next];
  context->focused = target.widget;
  context->focused_link_run = target.link_run;
  if (target.link_run != static_cast<size_t>(-1))
    target.widget->active_link_run = target.link_run;
  lattice::ui::widgets::scroll_area_keep_visible_internal(
      context, context->focused);
}

size_t previous_character(const std::string& text, size_t position) {
  if (position == 0) return 0;
  --position;
  while (position > 0 &&
         (static_cast<unsigned char>(text[position]) & 0xC0u) == 0x80u)
    --position;
  return position;
}

size_t next_character(const std::string& text, size_t position) {
  if (position >= text.size()) return text.size();
  ++position;
  while (position < text.size() &&
         (static_cast<unsigned char>(text[position]) & 0xC0u) == 0x80u)
    ++position;
  return position;
}

size_t cursor_in_line(const lattice_ui_widget* field,
                      lattice_render_text_layout* layout, size_t line_start,
                      size_t line_length, float x) {
  if (field->owner->text_direction == LATTICE_UI_TEXT_RTL || layout == nullptr)
    return line_start + line_length;
  const uint32_t horizontal_padding =
      field->role == LATTICE_UI_WIDGET_TEXT_AREA ? LATTICE_UI_SPACE_2
                                                : LATTICE_UI_SPACE_4;
  const float local_x = x - field->bounds.x -
      lattice::ui::widgets::styled_padding_internal(
          field, 0, lattice::ui::widgets::spacing_token_internal(
                       field->owner, horizontal_padding));
  const size_t count = lattice_render_text_layout_glyph_count(layout);
  if (count == 0 || local_x <= 0.0F) return line_start;
  float nearest = std::numeric_limits<float>::max();
  size_t result = 0;
  float right_edge = 0.0F;
  for (size_t index = 0; index < count; ++index) {
    lattice_render_text_glyph_v1 glyph{};
    glyph.struct_size = sizeof(glyph);
    if (!lattice_render_text_layout_glyph_v1(layout, index, &glyph))
      continue;
    const float midpoint = glyph.x + glyph.advance_x * 0.5F;
    const float distance = std::abs(local_x - midpoint);
    if (distance < nearest) {
      nearest = distance;
      const size_t cluster = line_start + glyph.cluster;
      result = local_x <= midpoint ? cluster
                                   : next_character(field->text, cluster);
    }
    right_edge = std::max(right_edge, glyph.x + glyph.advance_x);
  }
  return local_x >= right_edge ? line_start + line_length : result;
}

size_t cursor_from_x(const lattice_ui_widget* field, float x) {
  if (field->field_mode == 2 && field->display_layout != nullptr) {
    const float local_x = x - field->bounds.x -
        lattice::ui::widgets::styled_padding_internal(
            field, 0, lattice::ui::widgets::spacing_token_internal(
                          field->owner, LATTICE_UI_SPACE_4));
    const size_t glyph_count =
        lattice_render_text_layout_glyph_count(field->display_layout);
    std::vector<size_t> byte_positions{0};
    for (size_t index = 0; index < field->text.size();
         index = next_character(field->text, index))
      byte_positions.push_back(next_character(field->text, index));
    float nearest = std::numeric_limits<float>::max();
    size_t result = 0;
    float right_edge = 0.0F;
    for (size_t index = 0; index < glyph_count; ++index) {
      lattice_render_text_glyph_v1 glyph{};
      glyph.struct_size = sizeof(glyph);
      if (!lattice_render_text_layout_glyph_v1(field->display_layout, index,
                                                &glyph))
        continue;
      const float midpoint = glyph.x + glyph.advance_x * 0.5F;
      const size_t character = std::min(
          static_cast<size_t>(glyph.cluster / 3),
                                        byte_positions.size() - 2);
      if (std::abs(local_x - midpoint) < nearest) {
        nearest = std::abs(local_x - midpoint);
        result = byte_positions[character + (local_x > midpoint ? 1 : 0)];
      }
      right_edge = std::max(right_edge, glyph.x + glyph.advance_x);
    }
    if (local_x >= right_edge) return field->text.size();
    return result;
  }
  return cursor_in_line(field, field->text_layout, 0, field->text.size(), x);
}

size_t cursor_from_xy(const lattice_ui_widget* field, float x, float y) {
  if (field->role == LATTICE_UI_WIDGET_RICH_TEXT)
    return lattice::ui::widgets::rich_text_cursor_from_xy_internal(
        field, x, y);
  if (field->role != LATTICE_UI_WIDGET_TEXT_AREA || field->text_lines.empty())
    return cursor_from_x(field, x);
  const float pad = lattice::ui::widgets::styled_padding_internal(
      field, 1, lattice::ui::widgets::spacing_token_internal(
                    field->owner, LATTICE_UI_SPACE_2));
  const auto& first = field->text_lines.front();
  const float line_height = std::max(
      1.0F, first.metrics.ascent + first.metrics.descent + first.metrics.line_gap);
  const float relative_y = std::max(0.0F, y - field->bounds.y - pad);
  const size_t row = std::min(
      static_cast<size_t>(relative_y / line_height),
      std::max<size_t>(1, field->visible_lines) - 1);
  const size_t line_index = std::min(
      field->first_visible_line + row,
      field->text_lines.size() - 1);
  const auto& line = field->text_lines[line_index];
  return cursor_in_line(field, line.layout, line.start, line.length, x);
}

size_t line_index_for_cursor(const lattice_ui_widget* widget, size_t cursor);

size_t line_at_y(const lattice_ui_widget* widget, float y) {
  if (widget->text_lines.empty()) return 0;
  const auto& first = widget->text_lines.front();
  const float pad = lattice::ui::widgets::styled_padding_internal(
      widget, 1, lattice::ui::widgets::spacing_token_internal(
                     widget->owner, LATTICE_UI_SPACE_2));
  const float line_height = std::max(
      1.0F, first.metrics.ascent + first.metrics.descent + first.metrics.line_gap);
  const float relative_y = std::max(0.0F, y - widget->bounds.y - pad);
  const size_t row = std::min(
      static_cast<size_t>(relative_y / line_height),
      std::max<size_t>(1, widget->visible_lines) - 1);
  return std::min(widget->first_visible_line + row,
                  widget->text_lines.size() - 1);
}

void auto_scroll_text_area(lattice_ui_widget* widget, float y) {
  if (widget->text_lines.size() <= widget->visible_lines) return;
  const float pad_top = lattice::ui::widgets::styled_padding_internal(
      widget, 1, lattice::ui::widgets::spacing_token_internal(
                     widget->owner, LATTICE_UI_SPACE_2));
  const float pad_bottom = lattice::ui::widgets::styled_padding_internal(
      widget, 3, lattice::ui::widgets::spacing_token_internal(
                     widget->owner, LATTICE_UI_SPACE_2));
  if (y < widget->bounds.y + pad_top && widget->first_visible_line > 0) {
    --widget->first_visible_line;
  } else if (y > widget->bounds.y + widget->bounds.height - pad_bottom &&
             widget->first_visible_line + widget->visible_lines <
                 widget->text_lines.size()) {
    ++widget->first_visible_line;
  }
}

void line_bounds(const lattice_ui_widget* widget, size_t line_index,
                 size_t* begin, size_t* end) {
  if (widget->text_lines.empty()) {
    *begin = *end = 0;
    return;
  }
  line_index = std::min(line_index, widget->text_lines.size() - 1);
  const auto& line = widget->text_lines[line_index];
  *begin = line.start;
  *end = line.start + line.length;
  if (line_index + 1 < widget->text_lines.size()) ++*end;
}

size_t line_index_for_cursor(const lattice_ui_widget* widget, size_t cursor) {
  for (size_t index = 0; index < widget->text_lines.size(); ++index) {
    const auto& line = widget->text_lines[index];
    if (cursor <= line.start + line.length ||
        index + 1 == widget->text_lines.size())
      return index;
  }
  return widget->text_lines.empty() ? 0 : widget->text_lines.size() - 1;
}

size_t cursor_in_line_column(const lattice_ui_widget* widget,
                             const lattice_ui_text_line& line,
                             size_t column) {
  size_t cursor = line.start;
  const size_t end = line.start + line.length;
  while (column != 0 && cursor < end) {
    cursor = next_character(widget->text, cursor);
    --column;
  }
  return cursor;
}

void move_text_area_vertical(lattice_ui_widget* widget, bool down,
                             bool extend_selection) {
  const size_t current_index = line_index_for_cursor(widget, widget->cursor);
  if ((down && current_index + 1 >= widget->text_lines.size()) ||
      (!down && current_index == 0))
    return;
  const auto& current = widget->text_lines[current_index];
  const size_t target_index = down ? current_index + 1 : current_index - 1;
  size_t column = 0;
  for (size_t position = current.start;
       position < std::min(widget->cursor, current.start + current.length);
       position = next_character(widget->text, position))
    ++column;
  widget->cursor = cursor_in_line_column(widget, widget->text_lines[target_index],
                                          column);
  if (!extend_selection) widget->selection_anchor = widget->cursor;
}

bool word_character(const std::string& text, size_t position) {
  const auto first = static_cast<unsigned char>(text[position]);
  if (first < 0x80u)
    return std::isalnum(first) != 0 || first == '_';

  uint32_t codepoint = 0;
  if ((first & 0xE0u) == 0xC0u) {
    codepoint = first & 0x1Fu;
    codepoint = (codepoint << 6) |
        (static_cast<unsigned char>(text[position + 1]) & 0x3Fu);
  } else if ((first & 0xF0u) == 0xE0u) {
    codepoint = first & 0x0Fu;
    codepoint = (codepoint << 6) |
        (static_cast<unsigned char>(text[position + 1]) & 0x3Fu);
    codepoint = (codepoint << 6) |
        (static_cast<unsigned char>(text[position + 2]) & 0x3Fu);
  } else {
    codepoint = first & 0x07u;
    codepoint = (codepoint << 6) |
        (static_cast<unsigned char>(text[position + 1]) & 0x3Fu);
    codepoint = (codepoint << 6) |
        (static_cast<unsigned char>(text[position + 2]) & 0x3Fu);
    codepoint = (codepoint << 6) |
        (static_cast<unsigned char>(text[position + 3]) & 0x3Fu);
  }
  const bool punctuation_or_space =
      codepoint == 0x00A0u || codepoint == 0x1680u ||
      (codepoint >= 0x2000u && codepoint <= 0x206Fu) ||
      (codepoint >= 0x2E00u && codepoint <= 0x2E7Fu) ||
      (codepoint >= 0x3000u && codepoint <= 0x303Fu) ||
      (codepoint >= 0xFE10u && codepoint <= 0xFE1Fu) ||
      (codepoint >= 0xFE30u && codepoint <= 0xFE4Fu) ||
      (codepoint >= 0xFF01u && codepoint <= 0xFF0Fu) ||
      (codepoint >= 0xFF1Au && codepoint <= 0xFF20u) ||
      (codepoint >= 0xFF3Bu && codepoint <= 0xFF40u) ||
      (codepoint >= 0xFF5Bu && codepoint <= 0xFF65u);
  return !punctuation_or_space;
}

void word_bounds(const std::string& text, size_t position, size_t* begin_out,
                 size_t* end_out) {
  if (text.empty()) {
    *begin_out = *end_out = 0;
    return;
  }
  position = std::min(position, text.size());
  if (position == text.size()) position = previous_character(text, position);
  while (position > 0 &&
         (static_cast<unsigned char>(text[position]) & 0xC0u) == 0x80u)
    --position;
  if (position > 0 && !word_character(text, position) &&
      word_character(text, previous_character(text, position)))
    position = previous_character(text, position);

  size_t begin = position;
  size_t end = next_character(text, begin);
  if (word_character(text, begin)) {
    while (begin > 0) {
      const size_t previous = previous_character(text, begin);
      if (!word_character(text, previous)) break;
      begin = previous;
    }
    while (end < text.size() && word_character(text, end))
      end = next_character(text, end);
  }
  *begin_out = begin;
  *end_out = end;
}

void select_word(lattice_ui_widget* field, size_t position) {
  size_t begin = 0;
  size_t end = 0;
  word_bounds(field->text, position, &begin, &end);
  field->selection_anchor = begin;
  field->cursor = end;
}

void extend_word_selection(lattice_ui_widget* field, float x, float y,
                           size_t original_start, size_t original_end) {
  size_t hovered_start = 0;
  size_t hovered_end = 0;
  word_bounds(field->text, cursor_from_xy(field, x, y), &hovered_start,
              &hovered_end);
  if (hovered_start >= original_end) {
    field->selection_anchor = original_start;
    field->cursor = hovered_end;
  } else if (hovered_end <= original_start) {
    field->selection_anchor = original_end;
    field->cursor = hovered_start;
  } else {
    field->selection_anchor = original_start;
    field->cursor = original_end;
  }
}

void erase_selection(lattice_ui_widget* field) {
  const size_t begin = std::min(field->cursor, field->selection_anchor);
  const size_t end = std::max(field->cursor, field->selection_anchor);
  if (begin != end) field->text.erase(begin, end - begin);
  field->cursor = field->selection_anchor = begin;
}

 lattice_ui_result_v1 update_field(lattice_ui_widget* field) {
  const auto result = lattice::ui::widgets::set_widget_text_internal(
      field, field->text);
  if (result != LATTICE_UI_RESULT_OK) return result;
  if (field->role == LATTICE_UI_WIDGET_TEXT_AREA)
    lattice::ui::widgets::ensure_text_area_cursor_visible_internal(field);
  if (field->value_changed != nullptr)
    field->value_changed(field->callback_data, field);
  return LATTICE_UI_RESULT_OK;
}

void activate(lattice_ui_widget* widget, bool secondary = false) {
  if (widget == nullptr) return;
  if (widget->role == LATTICE_UI_WIDGET_DROPDOWN) {
    (void)lattice_ui_dropdown_set_open_v1(widget,
                                          widget->dropdown_open ? 0u : 1u);
    return;
  }
  if (widget->role == LATTICE_UI_WIDGET_RICH_TEXT) {
    (void)lattice::ui::widgets::rich_text_activate_link_internal(
        widget, widget->active_link_run);
    return;
  }
  if (widget->role == LATTICE_UI_WIDGET_LINK) {
    if (widget->link_activated != nullptr)
      widget->link_activated(widget->callback_data, widget->link_uri.data(),
                             static_cast<uint32_t>(widget->link_uri.size()));
    return;
  }
  if (widget->role == LATTICE_UI_WIDGET_DISCLOSURE) {
    (void)lattice_ui_disclosure_set_expanded_v1(widget,
                                               widget->expanded ? 0u : 1u);
    return;
  }
  if (widget->role == LATTICE_UI_WIDGET_CHECKBOX ||
      widget->role == LATTICE_UI_WIDGET_SWITCH) {
    widget->checked = !widget->checked;
    lattice::ui::widgets::mark_dirty(widget->owner);
    if (widget->value_changed != nullptr)
      widget->value_changed(widget->callback_data, widget);
  } else if ((widget->role == LATTICE_UI_WIDGET_RADIO_BUTTON ||
              widget->role == LATTICE_UI_WIDGET_BUTTON_GROUP_OPTION ||
              widget->role == LATTICE_UI_WIDGET_LIST_BOX_OPTION) &&
             widget->parent != nullptr) {
    if (widget->parent->role == LATTICE_UI_WIDGET_DROPDOWN) {
      lattice::ui::widgets::dropdown_select_option_internal(widget);
      return;
    }
    auto* group = widget->parent;
    if (!group->has_selected_value ||
        group->selected_value != widget->radio_value) {
      group->selected_value = widget->radio_value;
      group->has_selected_value = true;
      lattice::ui::widgets::mark_dirty(group->owner);
      if (group->value_changed != nullptr)
        group->value_changed(group->callback_data, group);
    }
  } else if (widget->role == LATTICE_UI_WIDGET_BUTTON ||
             widget->role == LATTICE_UI_WIDGET_SPLIT_BUTTON) {
    auto callback = secondary ? widget->secondary_callback : widget->callback;
    if (callback != nullptr) callback(widget->callback_data, widget);
  }
}

void adjust_range(lattice_ui_widget* widget, double direction) {
  if (widget == nullptr ||
      (widget->role != LATTICE_UI_WIDGET_SLIDER &&
       widget->role != LATTICE_UI_WIDGET_NUMBER_STEPPER))
    return;
  const double step = widget->range_step > 0.0
                          ? widget->range_step
                          : (widget->range_maximum - widget->range_minimum) / 100.0;
  const double value = std::clamp(widget->range_value + direction * step,
                                  widget->range_minimum,
                                  widget->range_maximum);
  if (widget->role == LATTICE_UI_WIDGET_SLIDER)
    (void)lattice_ui_slider_set_value_v1(widget, value);
  else
    (void)lattice_ui_number_stepper_set_value_v1(widget, value);
}

void set_slider_from_pointer(lattice_ui_widget* widget, float x) {
  if (widget == nullptr || widget->role != LATTICE_UI_WIDGET_SLIDER) return;
  const double ratio = std::clamp(
      (static_cast<double>(x) - widget->bounds.x - 7.0) /
          std::max(1.0, static_cast<double>(widget->bounds.width) - 14.0),
      0.0, 1.0);
  (void)lattice_ui_slider_set_value_v1(
      widget, widget->range_minimum + ratio *
              (widget->range_maximum - widget->range_minimum));
}

void move_radio(lattice_ui_context* context, bool backwards) {
  auto* focused = context->focused;
  if (focused == nullptr ||
      (focused->role != LATTICE_UI_WIDGET_RADIO_BUTTON &&
       focused->role != LATTICE_UI_WIDGET_BUTTON_GROUP_OPTION &&
       focused->role != LATTICE_UI_WIDGET_LIST_BOX_OPTION) ||
      focused->parent == nullptr)
    return;
  const auto& options = focused->parent->children;
  const auto current = std::find(options.begin(), options.end(), focused);
  if (current == options.end() || options.empty()) return;
  const size_t index = static_cast<size_t>(current - options.begin());
  context->focused = options[backwards ? (index + options.size() - 1) % options.size()
                                       : (index + 1) % options.size()];
  activate(context->focused);
}

bool key_consumed_by_ui(const lattice_ui_context* context,
                        const lattice_ui_event_v1* event) {
  if (context == nullptr || event == nullptr ||
      event->type != LATTICE_UI_EVENT_KEY_DOWN)
    return false;
  const auto key = event->key;
  const auto* focused = context->focused;
  if (key == LATTICE_UI_KEY_TAB) return true;
  if (context->open_dropdown != nullptr &&
      (key == LATTICE_UI_KEY_ESCAPE || key == LATTICE_UI_KEY_ENTER ||
       key == LATTICE_UI_KEY_SPACE || key == LATTICE_UI_KEY_UP ||
       key == LATTICE_UI_KEY_DOWN || key == LATTICE_UI_KEY_LEFT ||
       key == LATTICE_UI_KEY_RIGHT))
    return true;
  if (focused != nullptr && focused->role == LATTICE_UI_WIDGET_TABS &&
      (key == LATTICE_UI_KEY_LEFT || key == LATTICE_UI_KEY_RIGHT))
    return true;
  if (focused != nullptr && focused->role == LATTICE_UI_WIDGET_RICH_TEXT &&
      (key == LATTICE_UI_KEY_ENTER || key == LATTICE_UI_KEY_SPACE ||
       key == LATTICE_UI_KEY_LEFT || key == LATTICE_UI_KEY_RIGHT ||
       key == LATTICE_UI_KEY_UP || key == LATTICE_UI_KEY_DOWN ||
       key == LATTICE_UI_KEY_HOME || key == LATTICE_UI_KEY_END ||
       key == LATTICE_UI_KEY_SELECT_ALL))
    return true;
  if (key == LATTICE_UI_KEY_ESCAPE)
    return context->modal_root != nullptr &&
           context->modal_options.dismiss_on_escape != 0;
  if ((key == LATTICE_UI_KEY_PAGE_UP || key == LATTICE_UI_KEY_PAGE_DOWN) &&
      focused != nullptr)
    return true;
  if (focused != nullptr && focused->role == LATTICE_UI_WIDGET_SPLIT_PANE) {
    const bool horizontal = focused->axis == LATTICE_UI_AXIS_HORIZONTAL;
    return horizontal ? key == LATTICE_UI_KEY_LEFT || key == LATTICE_UI_KEY_RIGHT
                      : key == LATTICE_UI_KEY_UP || key == LATTICE_UI_KEY_DOWN;
  }
  if (focused != nullptr && focused->role == LATTICE_UI_WIDGET_SPLIT_BUTTON &&
      key == LATTICE_UI_KEY_DOWN)
    return true;
  if (focused != nullptr && focused->role != LATTICE_UI_WIDGET_TEXT_FIELD &&
      focused->role != LATTICE_UI_WIDGET_TEXT_AREA &&
      focused->role != LATTICE_UI_WIDGET_LINK &&
      (key == LATTICE_UI_KEY_ENTER || key == LATTICE_UI_KEY_SPACE))
    return true;
  if (focused != nullptr && focused->role == LATTICE_UI_WIDGET_LINK &&
      key == LATTICE_UI_KEY_ENTER)
    return true;
  if (focused != nullptr && focused->role == LATTICE_UI_WIDGET_TEXT_AREA &&
      (key == LATTICE_UI_KEY_UP || key == LATTICE_UI_KEY_DOWN))
    return true;
  if (focused != nullptr &&
      (focused->role == LATTICE_UI_WIDGET_RADIO_BUTTON ||
       focused->role == LATTICE_UI_WIDGET_BUTTON_GROUP_OPTION ||
       focused->role == LATTICE_UI_WIDGET_LIST_BOX_OPTION) &&
      (key == LATTICE_UI_KEY_UP || key == LATTICE_UI_KEY_DOWN ||
       key == LATTICE_UI_KEY_LEFT || key == LATTICE_UI_KEY_RIGHT))
    return true;
  if (focused != nullptr &&
      (focused->role == LATTICE_UI_WIDGET_SLIDER ||
       focused->role == LATTICE_UI_WIDGET_NUMBER_STEPPER) &&
      (key == LATTICE_UI_KEY_UP || key == LATTICE_UI_KEY_DOWN ||
       key == LATTICE_UI_KEY_LEFT || key == LATTICE_UI_KEY_RIGHT))
    return true;
  if (focused != nullptr &&
      (focused->role == LATTICE_UI_WIDGET_TEXT_FIELD ||
       focused->role == LATTICE_UI_WIDGET_TEXT_AREA)) {
    const bool alt_or_super =
        (event->modifiers & (LATTICE_UI_MODIFIER_ALT |
                             LATTICE_UI_MODIFIER_SUPER)) != 0;
    if (key == LATTICE_UI_KEY_PASTE || key == LATTICE_UI_KEY_BACKSPACE ||
        key == LATTICE_UI_KEY_DELETE || key == LATTICE_UI_KEY_LEFT ||
        key == LATTICE_UI_KEY_RIGHT || key == LATTICE_UI_KEY_HOME ||
        key == LATTICE_UI_KEY_END || key == LATTICE_UI_KEY_SELECT_ALL)
      return true;
    if (key == LATTICE_UI_KEY_SPACE && !alt_or_super &&
        (event->modifiers & LATTICE_UI_MODIFIER_CONTROL) == 0)
      return true;
    if (key == LATTICE_UI_KEY_ENTER &&
        focused->role == LATTICE_UI_WIDGET_TEXT_AREA && !alt_or_super &&
        (event->modifiers & LATTICE_UI_MODIFIER_CONTROL) == 0)
      return true;
  }
  return false;
}

}  // namespace

extern "C" lattice_ui_result_v1 lattice_ui_context_handle_event_v1(
    lattice_ui_context* context, const lattice_ui_event_v1* event) {
  if (context == nullptr || event == nullptr ||
      event->struct_size < sizeof(*event) ||
      event->type < LATTICE_UI_EVENT_POINTER_DOWN ||
      event->type > LATTICE_UI_EVENT_POINTER_MOVE)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  if (event->type == LATTICE_UI_EVENT_FOCUS_LOST) {
    context->focused = nullptr;
    context->focused_link_run = static_cast<size_t>(-1);
    context->pressed = nullptr;
    context->pressed_link_run = static_cast<size_t>(-1);
    context->text_selection_dragging = false;
    context->text_drag_mode = 0;
    context->text_click_count = 0;
    context->last_text_click_widget = nullptr;
    context->scroll_drag_widget = nullptr;
    context->scroll_drag_horizontal = false;
    context->hovered = nullptr;
    context->dropdown_dismissed_on_pointer_down = false;
    if (context->open_dropdown != nullptr)
      (void)lattice_ui_dropdown_set_open_v1(context->open_dropdown, 0);
    lattice::ui::widgets::mark_dirty(context);
    return LATTICE_UI_RESULT_OK;
  }
  if (context->root == nullptr || !context->has_layout)
    return LATTICE_UI_RESULT_INSUFFICIENT_SPACE;

  try {
    switch (event->type) {
      case LATTICE_UI_EVENT_POINTER_DOWN: {
        if (!std::isfinite(event->x) || !std::isfinite(event->y))
          return LATTICE_UI_RESULT_INVALID_ARGUMENT;
        update_hover(context, event->x, event->y);
        if (context->modal_root != nullptr &&
            !contains(context->modal_panel_bounds, event->x, event->y)) {
          context->focused = nullptr;
          context->pressed = nullptr;
          if (context->modal_options.dismiss_on_backdrop != 0)
            return lattice::ui::widgets::dismiss_modal(
                context, LATTICE_UI_MODAL_DISMISS_BACKDROP);
          return LATTICE_UI_RESULT_OK;
        }
        if (context->open_dropdown != nullptr &&
            !lattice::ui::widgets::dropdown_contains_point_internal(
                context->open_dropdown, event->x, event->y)) {
          context->dropdown_dismissed_on_pointer_down = true;
          context->pressed = nullptr;
          return LATTICE_UI_RESULT_OK;
        }
        context->dropdown_dismissed_on_pointer_down = false;
        auto* hit = context->modal_root == nullptr ? context->root
                                                   : context->modal_root;
        auto* option_hit = lattice::ui::widgets::dropdown_hit_option_internal(
            hit, event->x, event->y);
        if (option_hit != nullptr) hit = option_hit;
        else hit = hit_test(hit, event->x, event->y);
        if (hit == nullptr || hit->role != LATTICE_UI_WIDGET_SCROLL_AREA) {
          context->focused = hit;
          context->focused_link_run = static_cast<size_t>(-1);
          if (hit != nullptr && hit->role == LATTICE_UI_WIDGET_RICH_TEXT) {
            const auto link =
                lattice::ui::widgets::rich_text_link_at_internal(
                    hit, event->x, event->y);
            if (link != static_cast<size_t>(-1)) {
              context->focused_link_run = link;
              hit->active_link_run = link;
            }
          }
        }
        if (hit != nullptr && hit->role == LATTICE_UI_WIDGET_SCROLL_AREA) {
          const float horizontal_thumb_width =
              lattice::ui::widgets::scroll_area_thumb_width_internal(hit);
          if (horizontal_thumb_width > 0.0F &&
              event->y >= hit->viewport_bounds.y +
                              hit->viewport_bounds.height &&
              event->x < hit->viewport_bounds.x +
                             hit->viewport_bounds.width) {
            const float thumb_left =
                lattice::ui::widgets::scroll_area_thumb_left_internal(hit);
            context->scroll_drag_widget = hit;
            context->scroll_drag_horizontal = true;
            context->scroll_drag_grab_offset =
                event->x >= thumb_left &&
                        event->x <= thumb_left + horizontal_thumb_width
                    ? event->x - thumb_left : horizontal_thumb_width * 0.5F;
            lattice::ui::widgets::scroll_area_set_from_pointer_internal(
                context, event->x, event->y);
          } else if (event->x >= hit->viewport_bounds.x +
                                   hit->viewport_bounds.width &&
              event->y < hit->viewport_bounds.y +
                             hit->viewport_bounds.height &&
              lattice::ui::widgets::scroll_area_thumb_height_internal(hit) >
                  0.0F) {
            const float thumb_top =
                lattice::ui::widgets::scroll_area_thumb_top_internal(hit);
            const float thumb_height =
                lattice::ui::widgets::scroll_area_thumb_height_internal(hit);
            context->scroll_drag_widget = hit;
            context->scroll_drag_horizontal = false;
            context->scroll_drag_grab_offset =
                event->y >= thumb_top && event->y <= thumb_top + thumb_height
                    ? event->y - thumb_top
                    : thumb_height * 0.5F;
            lattice::ui::widgets::scroll_area_set_from_pointer_internal(
                context, event->x, event->y);
          }
        }
        if (hit != nullptr && hit->role == LATTICE_UI_WIDGET_TEXT_AREA &&
            event->x >= hit->bounds.x + hit->bounds.width - 14.0F) {
          const float thumb_height =
              lattice::ui::widgets::text_area_thumb_height_internal(hit);
          if (thumb_height > 0.0F) {
            const float thumb_top =
                lattice::ui::widgets::text_area_thumb_top_internal(hit);
            context->scroll_drag_widget = hit;
            context->scroll_drag_horizontal = false;
            context->scroll_drag_grab_offset =
                event->y >= thumb_top && event->y <= thumb_top + thumb_height
                    ? event->y - thumb_top
                    : thumb_height * 0.5F;
            lattice::ui::widgets::scroll_area_set_from_pointer_internal(
                context, event->x, event->y);
          }
        }
        context->pressed = hit;
        context->pressed_link_run =
            hit != nullptr && hit->role == LATTICE_UI_WIDGET_RICH_TEXT
                ? lattice::ui::widgets::rich_text_link_at_internal(
                      hit, event->x, event->y)
                : static_cast<size_t>(-1);
        if (hit != nullptr && hit->role == LATTICE_UI_WIDGET_SPLIT_PANE)
          set_split_from_pointer(hit, event->x, event->y);
        set_slider_from_pointer(hit, event->x);
        context->text_selection_dragging =
            context->scroll_drag_widget == nullptr &&
            hit != nullptr &&
            (hit->role == LATTICE_UI_WIDGET_TEXT_FIELD ||
             hit->role == LATTICE_UI_WIDGET_TEXT_AREA ||
             hit->role == LATTICE_UI_WIDGET_RICH_TEXT);
        if (context->text_selection_dragging) {
          hit->cursor = hit->selection_anchor =
              cursor_from_xy(hit, event->x, event->y);
          const auto now = std::chrono::steady_clock::now();
          const auto elapsed = now - context->last_text_click_time;
          const bool is_consecutive_click =
              context->last_text_click_widget == hit &&
              elapsed <= std::chrono::milliseconds(500) &&
              std::abs(event->x - context->last_text_click_x) <= 8.0F &&
              std::abs(event->y - context->last_text_click_y) <= 8.0F;
          context->text_click_count = is_consecutive_click
              ? context->text_click_count + 1
              : 1;
          if (context->text_click_count > 3) context->text_click_count = 1;
          context->text_drag_mode = 1;
          if (context->text_click_count == 2) {
            select_word(hit, hit->cursor);
            context->text_drag_mode = 2;
            word_bounds(hit->text, hit->cursor, &context->text_drag_word_start,
                        &context->text_drag_word_end);
          } else if (context->text_click_count == 3) {
            context->text_drag_mode = 3;
            if (hit->role == LATTICE_UI_WIDGET_TEXT_AREA) {
              context->text_drag_line_index = line_at_y(hit, event->y);
              line_bounds(hit, context->text_drag_line_index,
                          &context->text_drag_line_start,
                          &context->text_drag_line_end);
            } else {
              context->text_drag_line_index = 0;
              context->text_drag_line_start = 0;
              context->text_drag_line_end = hit->text.size();
            }
            hit->selection_anchor = context->text_drag_line_start;
            hit->cursor = context->text_drag_line_end;
          }
          context->last_text_click_widget = hit;
          context->last_text_click_x = event->x;
          context->last_text_click_y = event->y;
          context->last_text_click_time = now;
        } else {
          context->last_text_click_widget = nullptr;
          context->text_click_count = 0;
          context->text_drag_mode = 0;
        }
        return LATTICE_UI_RESULT_OK;
      }
      case LATTICE_UI_EVENT_POINTER_UP: {
        if (!std::isfinite(event->x) || !std::isfinite(event->y))
          return LATTICE_UI_RESULT_INVALID_ARGUMENT;
        update_hover(context, event->x, event->y);
        if (context->dropdown_dismissed_on_pointer_down) {
          context->dropdown_dismissed_on_pointer_down = false;
          if (context->open_dropdown != nullptr)
            (void)lattice_ui_dropdown_set_open_v1(context->open_dropdown, 0);
          return LATTICE_UI_RESULT_OK;
        }
        auto* hit = context->modal_root == nullptr ? context->root
                                                   : context->modal_root;
        auto* option_hit = lattice::ui::widgets::dropdown_hit_option_internal(
            hit, event->x, event->y);
        if (option_hit != nullptr) hit = option_hit;
        else hit = hit_test(hit, event->x, event->y);
        auto* activated = context->pressed == hit ? hit : nullptr;
        const bool activate_secondary = activated != nullptr &&
            activated->role == LATTICE_UI_WIDGET_SPLIT_BUTTON &&
            event->x >= activated->bounds.x + activated->bounds.width -
                            std::max(24.0F,
                                lattice::ui::widgets::spacing_token_internal(
                                    activated->owner, LATTICE_UI_SPACE_6));
        const size_t pressed_link_run = context->pressed_link_run;
        context->pressed = nullptr;
        context->pressed_link_run = static_cast<size_t>(-1);
        context->scroll_drag_widget = nullptr;
        context->scroll_drag_horizontal = false;
        context->text_selection_dragging = false;
        if (activated != nullptr &&
            activated->role == LATTICE_UI_WIDGET_NUMBER_STEPPER) {
          const double direction = event->x < activated->bounds.x +
                  activated->bounds.width * 0.5F ? -1.0 : 1.0;
          adjust_range(activated, direction);
        } else if (activated != nullptr &&
                   activated->role == LATTICE_UI_WIDGET_TABS) {
          lattice::ui::widgets::tabs_select_pointer_internal(activated,
                                                              event->x);
        } else if (activated != nullptr &&
                   activated->role == LATTICE_UI_WIDGET_RICH_TEXT) {
          const auto link =
              lattice::ui::widgets::rich_text_link_at_internal(
                  activated, event->x, event->y);
          if (link != static_cast<size_t>(-1) && link == pressed_link_run)
            (void)lattice::ui::widgets::rich_text_activate_link_internal(
                activated, link);
        } else {
          activate(activated, activate_secondary);
        }
        return LATTICE_UI_RESULT_OK;
      }
      case LATTICE_UI_EVENT_POINTER_MOVE:
        if (!std::isfinite(event->x) || !std::isfinite(event->y))
          return LATTICE_UI_RESULT_INVALID_ARGUMENT;
        update_hover(context, event->x, event->y);
        lattice::ui::widgets::mark_dirty(context);
        if (context->pressed != nullptr &&
            context->pressed->role == LATTICE_UI_WIDGET_SLIDER)
          set_slider_from_pointer(context->pressed, event->x);
        if (context->pressed != nullptr &&
            context->pressed->role == LATTICE_UI_WIDGET_SPLIT_PANE)
          set_split_from_pointer(context->pressed, event->x, event->y);
        if (context->scroll_drag_widget != nullptr)
          lattice::ui::widgets::scroll_area_set_from_pointer_internal(
              context, event->x, event->y);
        if (context->text_selection_dragging && context->focused != nullptr &&
            (context->focused->role == LATTICE_UI_WIDGET_TEXT_FIELD ||
             context->focused->role == LATTICE_UI_WIDGET_TEXT_AREA ||
             context->focused->role == LATTICE_UI_WIDGET_RICH_TEXT)) {
          if (context->focused->role == LATTICE_UI_WIDGET_TEXT_AREA)
            auto_scroll_text_area(context->focused, event->y);
          if (context->text_drag_mode == 2) {
            extend_word_selection(
                context->focused, event->x, event->y,
                context->text_drag_word_start, context->text_drag_word_end);
          } else if (context->text_drag_mode == 3 &&
                     context->focused->role == LATTICE_UI_WIDGET_TEXT_AREA) {
            const size_t hover_line = line_at_y(context->focused, event->y);
            size_t hover_start = 0;
            size_t hover_end = 0;
            line_bounds(context->focused, hover_line, &hover_start, &hover_end);
            if (hover_line < context->text_drag_line_index) {
              context->focused->selection_anchor = context->text_drag_line_end;
              context->focused->cursor = hover_start;
            } else {
              context->focused->selection_anchor = context->text_drag_line_start;
              context->focused->cursor = hover_end;
            }
          } else if (context->text_drag_mode == 3) {
            context->focused->selection_anchor = 0;
            context->focused->cursor = context->focused->text.size();
          } else {
            context->focused->cursor = cursor_from_xy(
                context->focused, event->x, event->y);
          }
          lattice::ui::widgets::mark_dirty(context);
        }
        return LATTICE_UI_RESULT_OK;
      case LATTICE_UI_EVENT_KEY_DOWN: {
        auto* focused = context->focused;
        if (event->key == LATTICE_UI_KEY_TAB) {
          if (focused != nullptr && focused->parent != nullptr &&
              focused->parent->role == LATTICE_UI_WIDGET_DROPDOWN &&
              context->open_dropdown == focused->parent)
            (void)lattice_ui_dropdown_set_open_v1(focused->parent, 0);
          focus_next(context, (event->modifiers & LATTICE_UI_MODIFIER_SHIFT) != 0);
          return LATTICE_UI_RESULT_OK;
        }
        if (lattice::ui::widgets::dropdown_handle_key_internal(
                context, event->key))
          return LATTICE_UI_RESULT_OK;
        if (focused != nullptr &&
            focused->role == LATTICE_UI_WIDGET_RICH_TEXT &&
            (event->key == LATTICE_UI_KEY_ENTER ||
             event->key == LATTICE_UI_KEY_SPACE ||
             event->key == LATTICE_UI_KEY_LEFT ||
             event->key == LATTICE_UI_KEY_RIGHT ||
             event->key == LATTICE_UI_KEY_UP ||
             event->key == LATTICE_UI_KEY_DOWN ||
             event->key == LATTICE_UI_KEY_HOME ||
             event->key == LATTICE_UI_KEY_END ||
             event->key == LATTICE_UI_KEY_SELECT_ALL)) {
          const bool shift =
              (event->modifiers & LATTICE_UI_MODIFIER_SHIFT) != 0;
          if (event->key == LATTICE_UI_KEY_ENTER) {
            if (context->focused_link_run != static_cast<size_t>(-1))
              (void)lattice::ui::widgets::rich_text_activate_link_internal(
                  focused, context->focused_link_run);
          } else if (event->key == LATTICE_UI_KEY_LEFT) {
            focused->cursor = context->text_direction == LATTICE_UI_TEXT_RTL
                ? next_character(focused->text, focused->cursor)
                : previous_character(focused->text, focused->cursor);
            if (!shift) focused->selection_anchor = focused->cursor;
          } else if (event->key == LATTICE_UI_KEY_RIGHT) {
            focused->cursor = context->text_direction == LATTICE_UI_TEXT_RTL
                ? previous_character(focused->text, focused->cursor)
                : next_character(focused->text, focused->cursor);
            if (!shift) focused->selection_anchor = focused->cursor;
          } else if (event->key == LATTICE_UI_KEY_HOME ||
                     event->key == LATTICE_UI_KEY_END) {
            size_t begin = 0;
            size_t end = 0;
            const size_t line =
                lattice::ui::widgets::rich_text_line_index_internal(
                    focused, focused->cursor);
            lattice::ui::widgets::rich_text_line_bounds_internal(
                focused, line, &begin, &end);
            focused->cursor = event->key == LATTICE_UI_KEY_HOME ? begin : end;
            if (!shift) focused->selection_anchor = focused->cursor;
          } else if (event->key == LATTICE_UI_KEY_UP ||
                     event->key == LATTICE_UI_KEY_DOWN) {
            size_t begin = 0;
            size_t end = 0;
            size_t line =
                lattice::ui::widgets::rich_text_line_index_internal(
                    focused, focused->cursor);
            if (event->key == LATTICE_UI_KEY_UP && line > 0) --line;
            else if (event->key == LATTICE_UI_KEY_DOWN &&
                     line + 1 < focused->paragraph_metrics.line_count)
              ++line;
            lattice::ui::widgets::rich_text_line_bounds_internal(
                focused, line, &begin, &end);
            focused->cursor = std::clamp(focused->cursor, begin, end);
            if (!shift) focused->selection_anchor = focused->cursor;
          } else if (event->key == LATTICE_UI_KEY_SELECT_ALL) {
            focused->selection_anchor = 0;
            focused->cursor = focused->text.size();
          }
          lattice::ui::widgets::mark_dirty(context);
          return LATTICE_UI_RESULT_OK;
        }
        if (focused != nullptr && focused->role == LATTICE_UI_WIDGET_TABS &&
            (event->key == LATTICE_UI_KEY_LEFT ||
             event->key == LATTICE_UI_KEY_RIGHT) &&
            !focused->children.empty()) {
          const uint32_t count = static_cast<uint32_t>(focused->children.size());
          const uint32_t next = event->key == LATTICE_UI_KEY_LEFT
              ? (focused->active_index + count - 1) % count
              : (focused->active_index + 1) % count;
          lattice::ui::widgets::view_switch_set_active_internal(focused, next);
          return LATTICE_UI_RESULT_OK;
        }
        if (event->key == LATTICE_UI_KEY_ESCAPE) {
          if (context->modal_root != nullptr &&
              context->modal_options.dismiss_on_escape != 0)
            return lattice::ui::widgets::dismiss_modal(
                context, LATTICE_UI_MODAL_DISMISS_ESCAPE);
        } else if (event->key == LATTICE_UI_KEY_PAGE_UP &&
                   context->focused != nullptr) {
          lattice::ui::widgets::scroll_area_page_internal(
              context, context->focused, -1.0F);
        } else if (event->key == LATTICE_UI_KEY_PAGE_DOWN &&
                   context->focused != nullptr) {
          lattice::ui::widgets::scroll_area_page_internal(
              context, context->focused, 1.0F);
        } else if (focused != nullptr &&
                   focused->role == LATTICE_UI_WIDGET_SPLIT_PANE) {
          const bool horizontal = focused->axis == LATTICE_UI_AXIS_HORIZONTAL;
          const bool decrease = horizontal
              ? event->key == LATTICE_UI_KEY_LEFT
              : event->key == LATTICE_UI_KEY_UP;
          const bool increase = horizontal
              ? event->key == LATTICE_UI_KEY_RIGHT
              : event->key == LATTICE_UI_KEY_DOWN;
          if (decrease || increase)
            (void)lattice_ui_split_pane_set_ratio_v1(
                focused, focused->split_ratio + (increase ? 0.02F : -0.02F));
        } else if ((event->key == LATTICE_UI_KEY_ENTER ||
                    event->key == LATTICE_UI_KEY_SPACE) &&
                   focused != nullptr &&
                   focused->role != LATTICE_UI_WIDGET_TEXT_FIELD &&
                   focused->role != LATTICE_UI_WIDGET_TEXT_AREA &&
                   focused->role != LATTICE_UI_WIDGET_LINK) {
          activate(focused);
        } else if (event->key == LATTICE_UI_KEY_DOWN && focused != nullptr &&
                   focused->role == LATTICE_UI_WIDGET_SPLIT_BUTTON) {
          activate(focused, true);
        } else if (event->key == LATTICE_UI_KEY_ENTER && focused != nullptr &&
                   focused->role == LATTICE_UI_WIDGET_LINK) {
          activate(focused);
        } else if (focused != nullptr &&
                   focused->role == LATTICE_UI_WIDGET_TEXT_AREA &&
                   (event->key == LATTICE_UI_KEY_UP ||
                    event->key == LATTICE_UI_KEY_DOWN)) {
          move_text_area_vertical(
              focused, event->key == LATTICE_UI_KEY_DOWN,
              (event->modifiers & LATTICE_UI_MODIFIER_SHIFT) != 0);
          lattice::ui::widgets::ensure_text_area_cursor_visible_internal(
              focused);
        } else if (focused != nullptr &&
                   (focused->role == LATTICE_UI_WIDGET_RADIO_BUTTON ||
                    focused->role == LATTICE_UI_WIDGET_BUTTON_GROUP_OPTION ||
                    focused->role == LATTICE_UI_WIDGET_LIST_BOX_OPTION) &&
                   (event->key == LATTICE_UI_KEY_UP ||
                    event->key == LATTICE_UI_KEY_LEFT)) {
          move_radio(context, true);
        } else if (focused != nullptr &&
                   (focused->role == LATTICE_UI_WIDGET_RADIO_BUTTON ||
                    focused->role == LATTICE_UI_WIDGET_BUTTON_GROUP_OPTION ||
                    focused->role == LATTICE_UI_WIDGET_LIST_BOX_OPTION) &&
                   (event->key == LATTICE_UI_KEY_DOWN ||
                    event->key == LATTICE_UI_KEY_RIGHT)) {
          move_radio(context, false);
        } else if (focused != nullptr &&
                   (focused->role == LATTICE_UI_WIDGET_SLIDER ||
                    focused->role == LATTICE_UI_WIDGET_NUMBER_STEPPER) &&
                   (event->key == LATTICE_UI_KEY_UP ||
                    event->key == LATTICE_UI_KEY_RIGHT)) {
          adjust_range(focused, 1.0);
        } else if (focused != nullptr &&
                   (focused->role == LATTICE_UI_WIDGET_SLIDER ||
                    focused->role == LATTICE_UI_WIDGET_NUMBER_STEPPER) &&
                   (event->key == LATTICE_UI_KEY_DOWN ||
                    event->key == LATTICE_UI_KEY_LEFT)) {
          adjust_range(focused, -1.0);
        } else if (focused != nullptr &&
                   (focused->role == LATTICE_UI_WIDGET_TEXT_FIELD ||
                    focused->role == LATTICE_UI_WIDGET_TEXT_AREA)) {
          const bool shift = (event->modifiers & LATTICE_UI_MODIFIER_SHIFT) != 0;
          switch (event->key) {
            case LATTICE_UI_KEY_ENTER:
              if (focused->role == LATTICE_UI_WIDGET_TEXT_AREA &&
                  (event->modifiers & (LATTICE_UI_MODIFIER_CONTROL |
                                       LATTICE_UI_MODIFIER_ALT |
                                       LATTICE_UI_MODIFIER_SUPER)) == 0)
                (void)lattice_ui_context_insert_text_v1(context, "\n", 1);
              break;
            case LATTICE_UI_KEY_SPACE:
              if ((event->modifiers & (LATTICE_UI_MODIFIER_CONTROL |
                                       LATTICE_UI_MODIFIER_ALT |
                                       LATTICE_UI_MODIFIER_SUPER)) == 0)
                (void)lattice_ui_context_insert_text_v1(context, " ", 1);
              break;
            case LATTICE_UI_KEY_BACKSPACE:
              if (focused->cursor != focused->selection_anchor) {
                erase_selection(focused);
                if (const auto result = update_field(focused);
                    result != LATTICE_UI_RESULT_OK)
                  return result;
              } else if (focused->cursor > 0) {
                const auto previous = previous_character(focused->text,
                                                         focused->cursor);
                focused->text.erase(previous, focused->cursor - previous);
                focused->cursor = focused->selection_anchor = previous;
                if (const auto result = update_field(focused);
                    result != LATTICE_UI_RESULT_OK)
                  return result;
              }
              break;
            case LATTICE_UI_KEY_DELETE:
              if (focused->cursor != focused->selection_anchor) {
                erase_selection(focused);
                if (const auto result = update_field(focused);
                    result != LATTICE_UI_RESULT_OK)
                  return result;
              } else if (focused->cursor < focused->text.size()) {
                const auto next = next_character(focused->text, focused->cursor);
                focused->text.erase(focused->cursor, next - focused->cursor);
                focused->selection_anchor = focused->cursor;
                if (const auto result = update_field(focused);
                    result != LATTICE_UI_RESULT_OK)
                  return result;
              }
              break;
            case LATTICE_UI_KEY_LEFT:
              focused->cursor = previous_character(focused->text,
                                                   focused->cursor);
              if (!shift) focused->selection_anchor = focused->cursor;
              break;
            case LATTICE_UI_KEY_RIGHT:
              focused->cursor = next_character(focused->text, focused->cursor);
              if (!shift) focused->selection_anchor = focused->cursor;
              break;
            case LATTICE_UI_KEY_HOME:
              if (focused->role == LATTICE_UI_WIDGET_TEXT_AREA) {
                const size_t index =
                    line_index_for_cursor(focused, focused->cursor);
                focused->cursor = focused->text_lines[index].start;
              } else {
                focused->cursor = 0;
              }
              if (!shift) focused->selection_anchor = focused->cursor;
              if (focused->role == LATTICE_UI_WIDGET_TEXT_AREA)
                lattice::ui::widgets::ensure_text_area_cursor_visible_internal(
                    focused);
              break;
            case LATTICE_UI_KEY_END:
              if (focused->role == LATTICE_UI_WIDGET_TEXT_AREA) {
                const size_t index =
                    line_index_for_cursor(focused, focused->cursor);
                const auto& line = focused->text_lines[index];
                focused->cursor = line.start + line.length;
              } else {
                focused->cursor = focused->text.size();
              }
              if (!shift) focused->selection_anchor = focused->cursor;
              if (focused->role == LATTICE_UI_WIDGET_TEXT_AREA)
                lattice::ui::widgets::ensure_text_area_cursor_visible_internal(
                    focused);
              break;
            case LATTICE_UI_KEY_SELECT_ALL:
              focused->selection_anchor = 0;
              focused->cursor = focused->text.size();
              break;
            case LATTICE_UI_KEY_PASTE:
              /* Reserved for the toolkit clipboard path. Consuming it here
               * prevents application shortcuts from hijacking Ctrl+V while
               * an editable control owns focus. */
              break;
            default: break;
          }
        } else if (event->key != LATTICE_UI_KEY_ENTER &&
                   event->key != LATTICE_UI_KEY_ESCAPE &&
                   event->key != LATTICE_UI_KEY_SPACE &&
                   event->key != LATTICE_UI_KEY_LEFT &&
                   event->key != LATTICE_UI_KEY_RIGHT &&
                   event->key != LATTICE_UI_KEY_UP &&
                   event->key != LATTICE_UI_KEY_DOWN &&
                   event->key != LATTICE_UI_KEY_BACKSPACE &&
                   event->key != LATTICE_UI_KEY_DELETE &&
                   event->key != LATTICE_UI_KEY_HOME &&
                   event->key != LATTICE_UI_KEY_END &&
                   event->key != LATTICE_UI_KEY_SELECT_ALL &&
                   event->key != LATTICE_UI_KEY_PAGE_UP &&
                   event->key != LATTICE_UI_KEY_PAGE_DOWN &&
                   event->key != LATTICE_UI_KEY_PASTE) {
          return LATTICE_UI_RESULT_INVALID_ARGUMENT;
        }
        return LATTICE_UI_RESULT_OK;
      }
      default: return LATTICE_UI_RESULT_INVALID_ARGUMENT;
    }
  } catch (...) {
    return LATTICE_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" lattice_ui_result_v1 lattice_ui_context_handle_event_v2(
    lattice_ui_context* context, const lattice_ui_event_v1* event,
    uint8_t* handled) {
  if (handled == nullptr) return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *handled = 0;
  if (context == nullptr || event == nullptr ||
      event->struct_size < sizeof(*event) ||
      event->type < LATTICE_UI_EVENT_POINTER_DOWN ||
      event->type > LATTICE_UI_EVENT_POINTER_MOVE)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  const bool consumed = key_consumed_by_ui(context, event);
  const auto result = lattice_ui_context_handle_event_v1(context, event);
  if (result == LATTICE_UI_RESULT_INVALID_ARGUMENT &&
      event->type == LATTICE_UI_EVENT_KEY_DOWN)
    return LATTICE_UI_RESULT_OK;
  if (result == LATTICE_UI_RESULT_OK) *handled = consumed ? 1 : 0;
  return result;
}

extern "C" lattice_ui_result_v1 lattice_ui_context_has_modal_v1(
    const lattice_ui_context* context, uint8_t* is_open) {
  if (context == nullptr || is_open == nullptr)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *is_open = context->modal_root == nullptr ? 0 : 1;
  return LATTICE_UI_RESULT_OK;
}
