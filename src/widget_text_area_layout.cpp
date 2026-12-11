#include "widget_text_area_internal.hpp"
#include "widget_text_area_parallel_layout.hpp"
#include "widget_text_area_summary_equality.hpp"
#include "widget_text_area_visual_paragraph_worker.hpp"
#include "widgets_internal.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <utility>

namespace {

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

void destroy_lines(std::vector<plainroot_ui_text_line>& lines) noexcept {
  for (const auto& line : lines)
    plainroot_render_text_layout_destroy(line.layout);
  lines.clear();
}

bool text_area_profile_enabled() noexcept {
  const auto enabled = [](const char* name) {
    const char* value = std::getenv(name);
    return value != nullptr && value[0] != '\0' && value[0] != '0';
  };
  return enabled("PLAINROOT_PROFILE_TEXT_AREA") ||
         enabled("PLAINROOT_PROFILE_RENDER");
}

}  // namespace

namespace plainroot::ui::widgets {

namespace {

plainroot_ui_result_v1 set_text_area_owned_internal(
    plainroot_ui_widget* widget, std::string owned_text, bool force_rebuild) {
  if (widget->text != owned_text && widget->owner != nullptr &&
      widget->owner->visual_paragraph_worker != nullptr)
    widget->owner->visual_paragraph_worker->cancel_widget(
        widget->accessibility_id);
  if (force_rebuild) {
    reset_text_area_line_number_layouts_internal(widget);
    widget->text_area_column_advance = 0;
  }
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

      for (size_t index = 0; index < widget->text_lines.size(); ++index) {
        const auto& line = widget->text_lines[index];
        if (line.layout == nullptr || line.start > widget->text.size() ||
            line.length >= widget->text.size() - line.start)
          break;
        const size_t newline = line.start + line.length;
        if (newline + 1 > prefix) break;
        if (widget->text[newline] == '\n') reused_prefix = index + 1;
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
        if (line.layout == nullptr || line.continuation || line.start < old_suffix_start ||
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
    std::vector<TextLineRange> line_ranges;
    line_ranges.reserve(region_newlines + 1);
    if (!has_reused_suffix || rebuild_start < rebuild_end) {
      size_t line_start = rebuild_start;
      for (;;) {
        const size_t newline = owned_text.find('\n', line_start);
        const bool newline_in_region =
            newline != std::string::npos && newline < rebuild_end;
        const size_t line_end = newline_in_region ? newline : rebuild_end;
        line_ranges.push_back({line_start, line_end - line_start});
        if (!newline_in_region) break;
        line_start = newline + 1;
        if (line_start < rebuild_end) continue;
        if (line_start == rebuild_end && !has_reused_suffix)
          line_ranges.push_back({line_start, 0});
        break;
      }
    }
    const bool profile_text_area =
        owned_text.size() >= 1024 && text_area_profile_enabled();
    const auto append_started = std::chrono::steady_clock::now();
    auto layout_result = append_text_area_line_layouts(
        widget, owned_text, line_ranges, rebuilt_lines);
    if (layout_result == PLAINROOT_UI_RESULT_OK)
      layout_result = wrap_text_area_lines(widget, owned_text, rebuilt_lines);
    if (profile_text_area) {
      const double append_ms = std::chrono::duration<double, std::milli>(
          std::chrono::steady_clock::now() - append_started).count();
      std::fprintf(stderr,
                   "plainroot-ui-profile op=text-area-layout bytes=%zu "
                   "line_ranges=%zu shaped_lines=%zu append_ms=%.3f\n",
                   owned_text.size(), line_ranges.size(), rebuilt_lines.size(),
                   append_ms);
    }
    if (layout_result != PLAINROOT_UI_RESULT_OK) {
      destroy_lines(rebuilt_lines);
      return layout_result;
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

    size_t logical_number = 0;
    for (auto& line : next_lines) {
      line.continuation = line.start > 0 && owned_text[line.start - 1] != '\n';
      const size_t end = line.start + line.length;
      line.soft_end = end < owned_text.size() && owned_text[end] != '\n';
      if (!line.continuation) ++logical_number;
      line.logical_number = logical_number;
    }
    if (widget->text_area_line_numbers)
      reset_text_area_line_number_layouts_internal(widget);
    destroy_lines(widget->text_lines);
    if (!widget->text_area_color_ranges.empty() && widget->text != owned_text)
      widget->text_area_color_ranges.clear();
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
    if (widget->text != text)
      widget->text_area_paragraph_summaries.clear();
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
  if (widget->text != text)
    widget->text_area_paragraph_summaries.clear();
  return set_text_area_owned_internal(widget, std::move(text), force_rebuild);
}

plainroot_ui_result_v1 set_text_area_with_paragraph_summaries_internal(
    plainroot_ui_widget* widget, std::string&& text,
    const plainroot_ui_text_area_paragraph_summary_v2* summaries,
    size_t summary_count,
    const plainroot_ui_text_area_paragraph_summary_v3* identities,
    const plainroot_ui_text_area_paragraph_summary_v4* source_runs,
    const plainroot_ui_text_area_paragraph_summary_v5* source_edges) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_TEXT_AREA ||
      (summary_count != 0 && summaries == nullptr) ||
      summary_count > text.size() + 1)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  const bool profile_text_area =
      text.size() >= 1024 && text_area_profile_enabled();
  const auto profile_started = std::chrono::steady_clock::now();
  std::size_t profile_visual_run_count = 0;
  std::size_t profile_shaping_context_bytes = 0;
  try {
    std::vector<plainroot_ui_text_area_paragraph_summary_data> next_summaries;
    next_summaries.reserve(summary_count);
    uint64_t previous_line_start = 0;
    for (size_t index = 0; index < summary_count; ++index) {
      const auto& input = summaries[index];
      const auto* identity =
          identities == nullptr ? nullptr : &identities[index];
      const auto* source_run_summary =
          source_runs == nullptr ? nullptr : &source_runs[index];
      const auto* source_edge_summary =
          source_edges == nullptr ? nullptr : &source_edges[index];
      const auto& summary = input.summary;
      if (input.struct_size != sizeof(input) ||
          (identity != nullptr &&
           (identity->struct_size != sizeof(*identity) ||
            identity->reserved != 0 || identity->document_id == 0 ||
            identity->document_revision == 0)) ||
          summary.struct_size != sizeof(summary) ||
          summary.line_start_utf8_byte > text.size() ||
          (index != 0 &&
           summary.line_start_utf8_byte <= previous_line_start) ||
          (summary.line_start_utf8_byte != 0 &&
           text[static_cast<size_t>(summary.line_start_utf8_byte) - 1] !=
               '\n'))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      if (source_run_summary != nullptr &&
          (source_run_summary->struct_size != sizeof(*source_run_summary) ||
           source_run_summary->reserved != 0))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      if (source_edge_summary != nullptr &&
          (source_edge_summary->struct_size != sizeof(*source_edge_summary) ||
           source_edge_summary->reserved != 0 ||
           source_edge_summary->has_preceding_level > 1 ||
           source_edge_summary->has_following_level > 1 ||
           (source_edge_summary->has_preceding_level == 0 &&
            source_edge_summary->preceding_resolved_level != 0) ||
           (source_edge_summary->has_following_level == 0 &&
            source_edge_summary->following_resolved_level != 0) ||
           (source_edge_summary->has_preceding_level != 0 &&
            source_edge_summary->preceding_resolved_level > 125) ||
           (source_edge_summary->has_following_level != 0 &&
            source_edge_summary->following_resolved_level > 125)))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      if (identity != nullptr && index != 0 &&
          (identity->document_id != identities[0].document_id ||
           identity->document_revision !=
               identities[0].document_revision))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

      const size_t line_start =
          static_cast<size_t>(summary.line_start_utf8_byte);
      const size_t newline = text.find('\n', line_start);
      const size_t line_end =
          newline == std::string::npos ? text.size() : newline;
      const size_t line_length = line_end - line_start;
      uint64_t paragraph_byte_length = 0;
      uint64_t source_slice_byte_offset = 0;
      if (line_length == 0)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      if (summary.kind ==
          PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_ASCII_V1) {
        const auto& paragraph = summary.paragraph.ascii;
        if (paragraph.struct_size != sizeof(paragraph) ||
            paragraph.kind !=
                PLAINROOT_RENDER_TEXT_ASCII_SUMMARY_SIMPLE_LTR_V1 ||
            paragraph.paragraph_byte_length == 0 ||
            paragraph.source_slice_byte_offset >
                paragraph.paragraph_byte_length ||
            line_length > paragraph.paragraph_byte_length -
                              paragraph.source_slice_byte_offset)
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      } else if (summary.kind ==
                 PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_UNIFORM_V1) {
        const auto& paragraph = summary.paragraph.uniform;
        if (paragraph.struct_size != sizeof(paragraph) ||
            paragraph.kind !=
                PLAINROOT_RENDER_TEXT_UNIFORM_PARAGRAPH_SUMMARY_V1 ||
            (paragraph.direction != PLAINROOT_RENDER_TEXT_LTR &&
             paragraph.direction != PLAINROOT_RENDER_TEXT_RTL) ||
            paragraph.script_tag == 0 ||
            paragraph.paragraph_byte_length == 0 ||
            paragraph.source_slice_byte_offset >
                paragraph.paragraph_byte_length ||
            line_length > paragraph.paragraph_byte_length -
                              paragraph.source_slice_byte_offset ||
            paragraph.codepoint_count == 0 ||
            paragraph.codepoint_count >
                PLAINROOT_UI_TEXT_AREA_UNIFORM_CODEPOINT_LIMIT_V1 ||
            paragraph.codepoint_count > paragraph.paragraph_byte_length)
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
        uint32_t previous_codepoint = 0;
        for (uint32_t cp_index = 0;
             cp_index < paragraph.codepoint_count; ++cp_index) {
          const uint32_t codepoint = paragraph.codepoints[cp_index];
          if (codepoint > 0x10ffff ||
              (codepoint >= 0xd800 && codepoint <= 0xdfff) ||
              (cp_index != 0 && codepoint <= previous_codepoint))
            return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
          previous_codepoint = codepoint;
        }
        paragraph_byte_length = paragraph.paragraph_byte_length;
        source_slice_byte_offset = paragraph.source_slice_byte_offset;
      } else if (summary.kind ==
                 PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_V1) {
        const auto& paragraph = summary.paragraph.direction;
        if (paragraph.struct_size != sizeof(paragraph) ||
            (paragraph.direction != PLAINROOT_UI_TEXT_LTR &&
             paragraph.direction != PLAINROOT_UI_TEXT_RTL) ||
            paragraph.paragraph_byte_length == 0 ||
            paragraph.source_slice_byte_offset >
                paragraph.paragraph_byte_length ||
            line_length > paragraph.paragraph_byte_length -
                              paragraph.source_slice_byte_offset)
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
        paragraph_byte_length = paragraph.paragraph_byte_length;
        source_slice_byte_offset = paragraph.source_slice_byte_offset;
      } else if (summary.kind ==
                 PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_LOCAL_BIDI_V1) {
        const auto& paragraph = summary.paragraph.direction;
        if (paragraph.struct_size != sizeof(paragraph) ||
            (paragraph.direction != PLAINROOT_UI_TEXT_LTR &&
             paragraph.direction != PLAINROOT_UI_TEXT_RTL) ||
            paragraph.paragraph_byte_length == 0 ||
            paragraph.source_slice_byte_offset >
                paragraph.paragraph_byte_length ||
            line_length > paragraph.paragraph_byte_length -
                              paragraph.source_slice_byte_offset)
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
        paragraph_byte_length = paragraph.paragraph_byte_length;
        source_slice_byte_offset = paragraph.source_slice_byte_offset;
      } else if (summary.kind ==
                 PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_COMPLETE_CONTEXT_V1) {
        const auto& paragraph = summary.paragraph.direction;
        if (paragraph.struct_size != sizeof(paragraph) ||
            paragraph.direction > PLAINROOT_UI_TEXT_RTL ||
            paragraph.paragraph_byte_length == 0 ||
            paragraph.source_slice_byte_offset >
                paragraph.paragraph_byte_length ||
            line_length > paragraph.paragraph_byte_length -
                              paragraph.source_slice_byte_offset)
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
        paragraph_byte_length = paragraph.paragraph_byte_length;
        source_slice_byte_offset = paragraph.source_slice_byte_offset;
      } else if (summary.kind ==
                 PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_BIDI_SOURCE_WINDOW_V1) {
        const auto& paragraph = summary.paragraph.direction;
        if (paragraph.struct_size != sizeof(paragraph) ||
            (paragraph.direction != PLAINROOT_UI_TEXT_LTR &&
             paragraph.direction != PLAINROOT_UI_TEXT_RTL) ||
            paragraph.paragraph_byte_length == 0 ||
            paragraph.source_slice_byte_offset >
                paragraph.paragraph_byte_length ||
            line_length > paragraph.paragraph_byte_length -
                              paragraph.source_slice_byte_offset ||
            source_run_summary == nullptr ||
            source_run_summary->source_window_byte_offset !=
                paragraph.source_slice_byte_offset ||
            source_run_summary->visual_runs == nullptr ||
            source_run_summary->visual_run_count == 0 ||
            source_run_summary->visual_run_count > line_length ||
            source_run_summary->output_budget_bytes == 0 ||
            source_run_summary->output_budget_bytes >
                PLAINROOT_RENDER_TEXT_BIDI_SOURCE_LAYOUT_MAX_OUTPUT_BYTES_V1)
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
        paragraph_byte_length = paragraph.paragraph_byte_length;
        source_slice_byte_offset = paragraph.source_slice_byte_offset;
      } else {
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      }
      if (source_run_summary != nullptr &&
          summary.kind !=
              PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_BIDI_SOURCE_WINDOW_V1 &&
          (source_run_summary->source_window_byte_offset != 0 ||
           source_run_summary->visual_runs != nullptr ||
           source_run_summary->visual_run_count != 0 ||
           source_run_summary->output_budget_bytes != 0))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      if (source_edge_summary != nullptr &&
          summary.kind !=
              PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_BIDI_SOURCE_WINDOW_V1 &&
          (source_edge_summary->has_preceding_level != 0 ||
           source_edge_summary->preceding_resolved_level != 0 ||
           source_edge_summary->has_following_level != 0 ||
           source_edge_summary->following_resolved_level != 0))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      if (summary.kind ==
              PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_BIDI_SOURCE_WINDOW_V1 &&
          source_run_summary == nullptr)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      if (input.shaping_context_utf8_length == 0) {
        if (summary.kind ==
                PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_COMPLETE_CONTEXT_V1 ||
            input.shaping_context_utf8 != nullptr ||
            input.shaping_context_item_offset != 0)
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      } else {
        if ((summary.kind !=
                 PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_UNIFORM_V1 &&
             summary.kind !=
                 PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_V1 &&
             summary.kind !=
                 PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_LOCAL_BIDI_V1 &&
             summary.kind !=
                 PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_BIDI_SOURCE_WINDOW_V1 &&
             summary.kind !=
                 PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_COMPLETE_CONTEXT_V1) ||
            input.shaping_context_utf8 == nullptr ||
            input.shaping_context_utf8_length >
                (summary.kind ==
                         PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_COMPLETE_CONTEXT_V1
                     ? PLAINROOT_RENDER_TEXT_COMPLETE_PARAGRAPH_MAX_BYTES_V1
                     : PLAINROOT_RENDER_TEXT_SHAPING_CONTEXT_MAX_BYTES_V1) ||
            input.shaping_context_item_offset >
                input.shaping_context_utf8_length ||
            line_length > input.shaping_context_utf8_length -
                              input.shaping_context_item_offset ||
            input.shaping_context_item_offset > source_slice_byte_offset ||
            line_length > paragraph_byte_length -
                              source_slice_byte_offset ||
            input.shaping_context_utf8_length -
                    input.shaping_context_item_offset - line_length >
                paragraph_byte_length - source_slice_byte_offset -
                    line_length ||
            std::string_view(
                input.shaping_context_utf8 +
                    input.shaping_context_item_offset,
                line_length) !=
                std::string_view(text.data() + line_start, line_length))
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
        if (summary.kind ==
                PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_COMPLETE_CONTEXT_V1 &&
            (input.shaping_context_utf8_length != paragraph_byte_length ||
             input.shaping_context_item_offset != source_slice_byte_offset ||
             (identity != nullptr &&
              identity->paragraph_document_byte_base >
                  UINT64_MAX - paragraph_byte_length)))
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      }
      previous_line_start = summary.line_start_utf8_byte;
      plainroot_ui_text_area_paragraph_summary_data stored;
      stored.summary = summary;
      stored.shaping_context_item_offset =
          input.shaping_context_item_offset;
      stored.shaping_context_is_complete_paragraph =
          summary.kind ==
          PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_COMPLETE_CONTEXT_V1;
      if (identity != nullptr) {
        stored.document_id = identity->document_id;
        stored.document_revision = identity->document_revision;
        stored.paragraph_document_byte_base =
            identity->paragraph_document_byte_base;
      }
      if (source_run_summary != nullptr) {
        profile_visual_run_count += source_run_summary->visual_run_count;
        stored.source_window_byte_offset =
            source_run_summary->source_window_byte_offset;
        stored.source_visual_output_budget_bytes =
            source_run_summary->output_budget_bytes;
        stored.source_visual_runs.reserve(
            source_run_summary->visual_run_count);
        const std::uint64_t window_end = source_slice_byte_offset + line_length;
        for (size_t run_index = 0;
             run_index < source_run_summary->visual_run_count; ++run_index) {
          const auto& run = source_run_summary->visual_runs[run_index];
          if (run.struct_size != sizeof(run) || run.resolved_level > 125 ||
              (run.direction != PLAINROOT_RENDER_TEXT_LTR &&
               run.direction != PLAINROOT_RENDER_TEXT_RTL) ||
              ((run.resolved_level & 1U) != 0) !=
                  (run.direction == PLAINROOT_RENDER_TEXT_RTL) ||
              run.byte_start < source_slice_byte_offset ||
              run.byte_end > window_end || run.byte_start >= run.byte_end)
            return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
          stored.source_visual_runs.push_back(run);
        }
      }
      if (source_edge_summary != nullptr) {
        stored.source_has_preceding_level =
            source_edge_summary->has_preceding_level;
        stored.source_preceding_resolved_level =
            source_edge_summary->preceding_resolved_level;
        stored.source_has_following_level =
            source_edge_summary->has_following_level;
        stored.source_following_resolved_level =
            source_edge_summary->following_resolved_level;
      }
      profile_shaping_context_bytes +=
          input.shaping_context_utf8_length;
      if (input.shaping_context_utf8_length != 0) {
        bool reused_paragraph = false;
        if (identity != nullptr &&
            stored.shaping_context_is_complete_paragraph) {
          const auto previous = std::find_if(
              widget->text_area_paragraph_summaries.begin(),
              widget->text_area_paragraph_summaries.end(),
              [&](const plainroot_ui_text_area_paragraph_summary_data& item) {
                return item.shaping_context_is_complete_paragraph &&
                       item.document_id == stored.document_id &&
                       item.document_revision == stored.document_revision &&
                       item.paragraph_document_byte_base ==
                           stored.paragraph_document_byte_base &&
                       item.complete_paragraph_utf8 != nullptr &&
                       item.complete_paragraph_utf8->size() ==
                           input.shaping_context_utf8_length;
              });
          if (previous != widget->text_area_paragraph_summaries.end()) {
            stored.complete_paragraph_utf8 =
                previous->complete_paragraph_utf8;
            stored.visual_paragraph_cache =
                previous->visual_paragraph_cache;
            reused_paragraph = true;
          }
        }
        if (stored.shaping_context_is_complete_paragraph &&
            identity != nullptr) {
          if (!reused_paragraph)
            stored.complete_paragraph_utf8 =
                std::make_shared<const std::string>(
                    input.shaping_context_utf8,
                    input.shaping_context_utf8_length);
        } else {
          stored.shaping_context_utf8.assign(
              input.shaping_context_utf8,
              input.shaping_context_utf8_length);
        }
      }
      next_summaries.push_back(std::move(stored));
    }

    if (widget->owner != nullptr &&
        widget->owner->visual_paragraph_worker != nullptr) {
      if (identities != nullptr && summary_count != 0) {
        widget->owner->visual_paragraph_worker->
            discard_stale_document_state(
                widget->accessibility_id, identities[0].document_id,
                identities[0].document_revision);
      } else {
        widget->owner->visual_paragraph_worker->cancel_widget(
            widget->accessibility_id);
      }
    }

    if (widget->text == text &&
        text_area_paragraph_summaries_equal_internal(
            widget->text_area_paragraph_summaries, next_summaries)) {
      mark_dirty(widget->owner);
      if (profile_text_area) {
        const auto finished = std::chrono::steady_clock::now();
        const double total_ms = std::chrono::duration<double, std::milli>(
            finished - profile_started).count();
        std::fprintf(stderr,
                     "plainroot-ui-profile op=text-area-summary bytes=%zu "
                     "summaries=%zu visual_runs=%zu "
                     "shaping_context_bytes=%zu layout_ms=0.000 "
                     "total_ms=%.3f result=%u layout_reused=1\n",
                     widget->text.size(), summary_count,
                     profile_visual_run_count, profile_shaping_context_bytes,
                     total_ms,
                     static_cast<unsigned>(PLAINROOT_UI_RESULT_OK));
      }
      return PLAINROOT_UI_RESULT_OK;
    }

    auto previous_summaries =
        std::move(widget->text_area_paragraph_summaries);
    widget->text_area_paragraph_summaries = std::move(next_summaries);
    const auto text_layout_started = std::chrono::steady_clock::now();
    const auto result =
        set_text_area_owned_internal(widget, std::move(text), true);
    if (profile_text_area) {
      const auto finished = std::chrono::steady_clock::now();
      const double layout_ms = std::chrono::duration<double, std::milli>(
          finished - text_layout_started).count();
      const double total_ms = std::chrono::duration<double, std::milli>(
          finished - profile_started).count();
      std::fprintf(stderr,
                   "plainroot-ui-profile op=text-area-summary bytes=%zu "
                   "summaries=%zu visual_runs=%zu shaping_context_bytes=%zu "
                   "layout_ms=%.3f total_ms=%.3f result=%u "
                   "layout_reused=0\n",
                   widget->text.size(), summary_count,
                   profile_visual_run_count, profile_shaping_context_bytes,
                   layout_ms, total_ms, static_cast<unsigned>(result));
    }
    if (result != PLAINROOT_UI_RESULT_OK)
      widget->text_area_paragraph_summaries = std::move(previous_summaries);
    return result;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

TextAreaView text_area_view_internal(const plainroot_ui_widget* widget) {
  const auto* context = widget->owner;
  const bool rtl = text_direction_internal(widget) == PLAINROOT_UI_TEXT_RTL;
  const float padding = spacing_token_internal(context, PLAINROOT_UI_SPACE_2);
  const float outline = context->focused == widget
      ? std::max(2.0F, context->theme.focus_width) : 0.0F;
  auto area = widget->bounds;
  area.x += outline;
  area.y += outline;
  area.width = std::max(0.0F, area.width - 2.0F * outline);
  area.height = std::max(0.0F, area.height - 2.0F * outline);
  const float gutter = text_area_line_number_gutter_width_internal(widget);
  const float left = styled_padding_internal(widget, 0, padding) +
      (rtl ? kTextAreaScrollBarGutter : 0.0F);
  const float right = styled_padding_internal(widget, 2, padding) +
      (rtl ? 0.0F : kTextAreaScrollBarGutter);
  const float top = styled_padding_internal(widget, 1, padding);
  const float bottom = styled_padding_internal(widget, 3, padding);
  const float content_left = left + (rtl ? 0.0F : gutter);
  const float content_right = right + (rtl ? gutter : 0.0F);
  const plainroot_ui_rect_v1 text_clip{sizeof(text_clip), area.x + content_left,
      area.y + top, std::max(0.0F, area.width - content_left - content_right),
      std::max(0.0F, area.height - top - bottom)};
  const float line_number_x = rtl ? area.x + area.width - right - gutter
                                  : area.x + left;
  const auto& metrics = widget->text_lines.front().metrics;
  const float line_height = std::max(1.0F, metrics.ascent + metrics.descent + metrics.line_gap);
  const size_t first_line = std::min(widget->first_visible_line, widget->text_lines.size() - 1);
  const size_t last_line = std::min(widget->text_lines.size(),
                                  first_line + text_area_visible_rows_internal(widget));
  return {area, text_clip, outline, gutter, line_number_x, line_height,
          first_line, last_line, rtl};
}

size_t text_area_visible_rows_internal(const plainroot_ui_widget* widget) {
  size_t visible = std::max<size_t>(1, widget->visible_lines);
  if (!widget->text_lines.empty() && widget->bounds.height > 0.0F) {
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
  return visible;
}

plainroot_ui_result_v1 reflow_text_area_internal(plainroot_ui_widget* widget) {
  if (widget->bounds.width <= 0 || widget->bounds.height <= 0 ||
      widget->text_lines.empty()) return PLAINROOT_UI_RESULT_OK;
  const auto* context = widget->owner;
  const auto result = ensure_text_area_line_number_layouts_internal(widget);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  if (widget->text_area_wrap_column && widget->text_area_column_advance <= 0.0F) {
    plainroot_render_text_layout* layout = nullptr;
    plainroot_render_text_metrics_v1 metrics{};
    const auto measured = make_text_layout(
        widget->owner, "0", context->text_context, &layout, &metrics, PLAINROOT_UI_TEXT_LTR);
    plainroot_render_text_layout_destroy(layout);
    if (measured != PLAINROOT_UI_RESULT_OK) return measured;
    widget->text_area_column_advance = metrics.advance_x;
  }
  const float pad = spacing_token_internal(context, PLAINROOT_UI_SPACE_2);
  // Reserve the scrollbar and focus border so neither changes line breaks.
  const float outline = std::max(2.0F, context->theme.focus_width);
  const float available = std::max(1.0F, widget->bounds.width - 2.0F * outline -
      styled_padding_internal(widget, 0, pad) - styled_padding_internal(widget, 2, pad) -
      text_area_line_number_gutter_width_internal(widget) - kTextAreaScrollBarGutter);
  const float column = widget->text_area_wrap_column * widget->text_area_column_advance;
  const float width = column > 0.0F ? std::min(column, available) : available;
  if (width == widget->text_area_wrap_width) return PLAINROOT_UI_RESULT_OK;
  const auto previous_first = std::min(widget->first_visible_line, widget->text_lines.size() - 1);
  const auto first_byte = widget->text_lines[previous_first].start;
  const auto advance = widget->text_area_column_advance;
  const auto old_width = std::exchange(widget->text_area_wrap_width, width);
  const auto reflow = set_text_area_internal(widget, widget->text, true);
  widget->text_area_column_advance = advance;
  if (reflow != PLAINROOT_UI_RESULT_OK) {
    widget->text_area_wrap_width = old_width;
    return reflow;
  }
  widget->first_visible_line = text_area_line_index_for_cursor_internal(widget, first_byte);
  const size_t visible = text_area_visible_rows_internal(widget);
  const auto total = widget->text_lines.size();
  widget->first_visible_line = std::min(
      widget->first_visible_line, total > visible ? total - visible : 0);
  if (context->focused == widget) ensure_text_area_cursor_visible_internal(widget);
  text_area_reset_preferred_x_internal(widget);
  return PLAINROOT_UI_RESULT_OK;
}

void ensure_text_area_cursor_visible_internal(plainroot_ui_widget* widget) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_TEXT_AREA ||
      widget->text_lines.empty()) {
    if (widget != nullptr) widget->first_visible_line = 0;
    return;
  }
  const auto cursor_line = text_area_line_index_for_cursor_internal(widget, widget->cursor);
  const auto visible = text_area_visible_rows_internal(widget);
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
