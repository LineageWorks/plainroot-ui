#include "widget_text_area_internal.hpp"
#include "widgets_internal.hpp"

#include <algorithm>
#include <cmath>
#include <new>
#include <type_traits>
#include <utility>

namespace {

constexpr size_t kTextAreaTabColumns = 4;

static_assert(std::is_nothrow_move_constructible_v<plainroot_ui_text_line>);

size_t common_prefix_length(const std::string& old_text,
                            const std::string& new_text) noexcept {
  const size_t limit = std::min(old_text.size(), new_text.size());
  size_t prefix = 0;
  while (prefix < limit && old_text[prefix] == new_text[prefix]) ++prefix;
  return prefix;
}

size_t common_suffix_length(const std::string& old_text,
                            const std::string& new_text,
                            size_t prefix) noexcept {
  size_t suffix = 0;
  while (suffix < old_text.size() - prefix &&
         suffix < new_text.size() - prefix &&
         old_text[old_text.size() - suffix - 1] ==
             new_text[new_text.size() - suffix - 1])
    ++suffix;
  return suffix;
}

plainroot_ui_result_v1 append_line_layout(
    plainroot_ui_widget* widget, const std::string& text, size_t start,
    size_t length, std::vector<plainroot_ui_text_line>& lines) {
  plainroot_ui_text_line line{};
  line.start = start;
  line.length = length;
  line.metrics.struct_size = sizeof(line.metrics);
  line.source_to_display.resize(length + 1);
  line.display_to_source.push_back(0);
  line.display_source_boundary.push_back(true);
  size_t column = 0;
  for (size_t source = 0; source < length;) {
    const auto byte = static_cast<unsigned char>(text[start + source]);
    if (byte == '\t') {
      const size_t spaces = kTextAreaTabColumns - column % kTextAreaTabColumns;
      const size_t display_start = line.display_text.size();
      line.source_to_display[source] = display_start;
      line.display_text.append(spaces, ' ');
      for (size_t offset = 1; offset <= spaces; ++offset) {
        const bool after_tab = offset * 2 > spaces;
        line.display_to_source.push_back(after_tab ? source + 1 : source);
        line.display_source_boundary.push_back(offset == spaces);
      }
      ++source;
      line.source_to_display[source] = line.display_text.size();
      column += spaces;
      continue;
    }

    size_t byte_count = 1;
    if ((byte & 0xE0u) == 0xC0u) byte_count = 2;
    else if ((byte & 0xF0u) == 0xE0u) byte_count = 3;
    else if ((byte & 0xF8u) == 0xF0u) byte_count = 4;
    byte_count = std::min(byte_count, length - source);
    const size_t display_start = line.display_text.size();
    line.source_to_display[source] = display_start;
    line.display_text.append(text, start + source, byte_count);
    for (size_t offset = 1; offset <= byte_count; ++offset) {
      line.display_to_source.push_back(source + offset);
      line.display_source_boundary.push_back(offset == byte_count);
      line.source_to_display[source + offset] = display_start + offset;
    }
    ++column;
    source += byte_count;
  }
  const auto result = plainroot::ui::widgets::make_text_layout(
      widget->owner, line.display_text, widget->owner->text_context, &line.layout,
      &line.metrics);
  if (result != PLAINROOT_UI_RESULT_OK) {
    plainroot_render_text_layout_destroy(line.layout);
    return result;
  }
  lines.push_back(std::move(line));
  return PLAINROOT_UI_RESULT_OK;
}

void destroy_lines(std::vector<plainroot_ui_text_line>& lines) noexcept {
  for (const auto& line : lines)
    plainroot_render_text_layout_destroy(line.layout);
  lines.clear();
}

}  // namespace

namespace plainroot::ui::widgets {

namespace {

plainroot_ui_result_v1 set_text_area_owned_internal(
    plainroot_ui_widget* widget, std::string owned_text, bool force_rebuild) {
  if (force_rebuild)
    reset_text_area_line_number_layouts_internal(widget);
  std::vector<plainroot_ui_text_line> rebuilt_lines;
  try {
    size_t reused_prefix = 0;
    size_t suffix_first = widget->text_lines.size();
    size_t old_suffix_start = widget->text.size();
    size_t new_suffix_start = owned_text.size();

    if (!force_rebuild && !widget->text_lines.empty() &&
        widget->text == owned_text) {
      mark_dirty(widget->owner);
      return PLAINROOT_UI_RESULT_OK;
    }

    if (!force_rebuild && !widget->text_lines.empty()) {
      const size_t prefix = common_prefix_length(widget->text, owned_text);
      const size_t suffix =
          common_suffix_length(widget->text, owned_text, prefix);
      old_suffix_start = widget->text.size() - suffix;
      new_suffix_start = owned_text.size() - suffix;

      while (reused_prefix < widget->text_lines.size()) {
        const auto& line = widget->text_lines[reused_prefix];
        if (line.layout == nullptr || line.start > widget->text.size() ||
            line.length >= widget->text.size() - line.start)
          break;
        const size_t newline = line.start + line.length;
        if (widget->text[newline] != '\n' || newline + 1 > prefix) break;
        ++reused_prefix;
      }

      const auto first_candidate = std::lower_bound(
          widget->text_lines.begin() +
              static_cast<std::ptrdiff_t>(reused_prefix),
          widget->text_lines.end(), old_suffix_start,
          [](const plainroot_ui_text_line& line, size_t offset) {
            return line.start < offset;
          });
      for (size_t index = static_cast<size_t>(
               first_candidate - widget->text_lines.begin());
           index < widget->text_lines.size(); ++index) {
        const auto& line = widget->text_lines[index];
        if (line.layout == nullptr || line.start < old_suffix_start ||
            line.start > widget->text.size())
          continue;
        const size_t mapped_start =
            new_suffix_start + (line.start - old_suffix_start);
        if (mapped_start <= owned_text.size() &&
            (mapped_start == 0 || owned_text[mapped_start - 1] == '\n')) {
          suffix_first = index;
          break;
        }
      }
    }

    const size_t reused_suffix = widget->text_lines.size() - suffix_first;
    const bool has_reused_suffix = reused_suffix != 0;
    const size_t rebuild_start = reused_prefix == 0
        ? 0
        : widget->text_lines[reused_prefix - 1].start +
              widget->text_lines[reused_prefix - 1].length + 1;
    const size_t rebuild_end = has_reused_suffix
        ? new_suffix_start +
              (widget->text_lines[suffix_first].start - old_suffix_start)
        : owned_text.size();
    if (rebuild_start > rebuild_end || rebuild_end > owned_text.size())
      return PLAINROOT_UI_RESULT_INTERNAL_ERROR;

    const size_t region_newlines = static_cast<size_t>(std::count(
        owned_text.begin() + static_cast<std::ptrdiff_t>(rebuild_start),
        owned_text.begin() + static_cast<std::ptrdiff_t>(rebuild_end), '\n'));
    rebuilt_lines.reserve(region_newlines + 1);
    if (!has_reused_suffix || rebuild_start < rebuild_end) {
      size_t line_start = rebuild_start;
      for (;;) {
        const size_t newline = owned_text.find('\n', line_start);
        const bool newline_in_region =
            newline != std::string::npos && newline < rebuild_end;
        const size_t line_end = newline_in_region ? newline : rebuild_end;
        const auto result = append_line_layout(
            widget, owned_text, line_start, line_end - line_start,
            rebuilt_lines);
        if (result != PLAINROOT_UI_RESULT_OK) {
          destroy_lines(rebuilt_lines);
          return result;
        }
        if (!newline_in_region) break;
        line_start = newline + 1;
        if (line_start < rebuild_end) continue;
        if (line_start == rebuild_end && !has_reused_suffix) {
          const auto trailing_result = append_line_layout(
              widget, owned_text, line_start, 0, rebuilt_lines);
          if (trailing_result != PLAINROOT_UI_RESULT_OK) {
            destroy_lines(rebuilt_lines);
            return trailing_result;
          }
        }
        break;
      }
    }

    std::vector<plainroot_ui_text_line> next_lines;
    next_lines.reserve(reused_prefix + rebuilt_lines.size() + reused_suffix);
    const auto retain_line = [&](size_t old_index, size_t new_start) {
      auto& old_line = widget->text_lines[old_index];
      old_line.start = new_start;
      auto retained_line = std::move(old_line);
      old_line.layout = nullptr;
      next_lines.push_back(std::move(retained_line));
    };
    for (size_t index = 0; index < reused_prefix; ++index) {
      retain_line(index, widget->text_lines[index].start);
    }
    for (auto& line : rebuilt_lines)
      next_lines.push_back(std::move(line));
    for (size_t offset = 0; offset < reused_suffix; ++offset) {
      const size_t old_index = suffix_first + offset;
      const size_t mapped_start =
          new_suffix_start +
          (widget->text_lines[old_index].start - old_suffix_start);
      retain_line(old_index, mapped_start);
    }

    destroy_lines(widget->text_lines);
    widget->text.swap(owned_text);
    widget->text_lines = std::move(next_lines);
    widget->text_layout = nullptr;
    if (!widget->text_lines.empty())
      widget->text_metrics = widget->text_lines.front().metrics;
    mark_dirty(widget->owner);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    destroy_lines(rebuilt_lines);
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    destroy_lines(rebuilt_lines);
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

}  // namespace

plainroot_ui_result_v1 set_text_area_internal(plainroot_ui_widget* widget,
                                              const std::string& text,
                                              bool force_rebuild) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_TEXT_AREA)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    return set_text_area_owned_internal(widget, std::string(text),
                                        force_rebuild);
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

plainroot_ui_result_v1 set_text_area_internal(plainroot_ui_widget* widget,
                                              std::string&& text,
                                              bool force_rebuild) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_TEXT_AREA)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return set_text_area_owned_internal(widget, std::move(text), force_rebuild);
}

void ensure_text_area_cursor_visible_internal(plainroot_ui_widget* widget) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_TEXT_AREA ||
      widget->text_lines.empty()) {
    if (widget != nullptr) widget->first_visible_line = 0;
    return;
  }
  size_t cursor_line = widget->text_lines.size() - 1;
  for (size_t index = 0; index < widget->text_lines.size(); ++index) {
    const auto& line = widget->text_lines[index];
    if (widget->cursor <= line.start + line.length ||
        index + 1 == widget->text_lines.size()) {
      cursor_line = index;
      break;
    }
  }
  size_t visible = std::max<size_t>(1, widget->visible_lines);
  if (widget->bounds.height > 0.0F) {
    const auto* context = widget->owner;
    const float inset_top = styled_padding_internal(
        widget, 1, spacing_token_internal(context, PLAINROOT_UI_SPACE_2));
    const float inset_bottom = styled_padding_internal(
        widget, 3, spacing_token_internal(context, PLAINROOT_UI_SPACE_2));
    const float outline = context != nullptr && context->focused == widget
        ? std::max(2.0F, context->theme.focus_width) : 0.0F;
    const auto& first = widget->text_lines.front();
    const float line_height = std::max(
        1.0F, first.metrics.ascent + first.metrics.descent +
                  first.metrics.line_gap);
    const float content_height = std::max(
        0.0F, widget->bounds.height - 2.0F * outline - inset_top -
                  inset_bottom);
    const size_t physically_visible = std::max<size_t>(
        1, static_cast<size_t>(std::floor(content_height / line_height)));
    visible = std::min(visible, physically_visible);
  }
  const size_t previous_first = widget->first_visible_line;
  if (cursor_line < widget->first_visible_line)
    widget->first_visible_line = cursor_line;
  else if (cursor_line >= widget->first_visible_line + visible)
    widget->first_visible_line = cursor_line - visible + 1;
  const size_t max_first = widget->text_lines.size() > visible
                               ? widget->text_lines.size() - visible
                               : 0;
  widget->first_visible_line = std::min(widget->first_visible_line, max_first);
  if (widget->first_visible_line != previous_first && widget->owner != nullptr)
    mark_dirty(widget->owner);
}

}  // namespace plainroot::ui::widgets
