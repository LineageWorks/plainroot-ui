#include "widget_text_area_parallel_layout.hpp"
#include "widget_text_area_visual_paragraph_cache.hpp"

#include <plainroot/ui/widgets.h>
#include <unicode/ubrk.h>
#include <unicode/utext.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <new>
#include <thread>
#include <type_traits>
#include <utility>

namespace {

constexpr size_t kTextAreaTabColumns = 4;
// Four complex rows can benefit from parallel shaping on smaller viewports.
constexpr size_t kParallelTextLayoutThresholdBytes = 4 * 1024;
constexpr size_t kMaximumParallelTextLayoutWorkers = 4;

bool text_area_profile_enabled() noexcept {
  const auto enabled = [](const char* name) {
    const char* value = std::getenv(name);
    return value != nullptr && value[0] != '\0' && value[0] != '0';
  };
  return enabled("PLAINROOT_PROFILE_TEXT_AREA") ||
         enabled("PLAINROOT_PROFILE_RENDER");
}

static_assert(std::is_nothrow_move_constructible_v<plainroot_ui_text_line>);

plainroot_ui_result_v1 append_line_layout(
    plainroot_ui_widget* widget, const std::string& text, size_t start,
    size_t length, plainroot_ui_text_line* output,
    const plainroot_ui_text_line* wrapped_paragraph = nullptr) {
  using Clock = std::chrono::steady_clock;
  const bool profile = length >= 1024 && text_area_profile_enabled();
  const auto line_started = profile ? Clock::now() : Clock::time_point{};
  double source_window_ms = 0.0;
  double fallback_layout_ms = 0.0;
  bool source_window_attempted = false;
  bool source_window_created = false;
  if (output == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot_ui_text_line line{};
  line.start = start;
  line.length = length;
  line.metrics.struct_size = sizeof(line.metrics);
  std::string_view layout_text(text.data() + start, length);
  const bool has_tabs = layout_text.find('\t') != std::string_view::npos;
  if (has_tabs) {
    line.source_to_display.resize(length + 1);
    line.display_to_source.reserve(length + 1);
    line.display_source_boundary.reserve(length + 1);
    line.display_text.reserve(length);
    line.display_to_source.push_back(0);
    line.display_source_boundary.push_back(true);
    size_t column = 0;
    for (size_t source = 0; source < length;) {
      const auto byte = static_cast<unsigned char>(text[start + source]);
      if (byte == '\t') {
        const size_t spaces =
            kTextAreaTabColumns - column % kTextAreaTabColumns;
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
    layout_text = line.display_text;
  }
  plainroot_ui_text_area_paragraph_summary_data* paragraph_summary =
      nullptr;
  const size_t paragraph_start = wrapped_paragraph ? wrapped_paragraph->start : start;
  const size_t wrap_offset = start - paragraph_start;
  const auto summary = std::lower_bound(
      widget->text_area_paragraph_summaries.begin(),
      widget->text_area_paragraph_summaries.end(), paragraph_start,
      [](const plainroot_ui_text_area_paragraph_summary_data& candidate,
         size_t line_start) {
        return candidate.summary.line_start_utf8_byte < line_start;
      });
  if (summary != widget->text_area_paragraph_summaries.end() &&
      summary->summary.line_start_utf8_byte == paragraph_start)
    paragraph_summary = &*summary;
  const plainroot_render_text_ascii_summary_v1* ascii_summary = nullptr;
  plainroot_render_text_uniform_paragraph_summary_v1 uniform_summary{};
  const plainroot_render_text_uniform_paragraph_summary_v1* uniform_pointer =
      nullptr;
  uint32_t line_direction = wrapped_paragraph
      ? wrapped_paragraph->direction : PLAINROOT_UI_TEXT_DIRECTION_INHERIT;
  const bool complete_paragraph_context =
      paragraph_summary != nullptr &&
      paragraph_summary->shaping_context_is_complete_paragraph;
  if (complete_paragraph_context) {
    line_direction = paragraph_summary->summary.paragraph.direction.direction;
  } else if (paragraph_summary != nullptr &&
             paragraph_summary->summary.kind ==
                 PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_ASCII_V1) {
    if (!wrapped_paragraph) ascii_summary = &paragraph_summary->summary.paragraph.ascii;
    line_direction = PLAINROOT_UI_TEXT_LTR;
  } else if (paragraph_summary != nullptr &&
             paragraph_summary->summary.kind ==
                 PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_UNIFORM_V1) {
    const auto& cached = paragraph_summary->summary.paragraph.uniform;
    uniform_summary.struct_size = sizeof(uniform_summary);
    uniform_summary.kind = cached.kind;
    uniform_summary.direction = cached.direction;
    uniform_summary.script_tag = cached.script_tag;
    uniform_summary.paragraph_byte_length = cached.paragraph_byte_length;
    uniform_summary.source_slice_byte_offset =
        cached.source_slice_byte_offset;
    uniform_summary.codepoints = cached.codepoints;
    uniform_summary.codepoint_count = cached.codepoint_count;
    if (!wrapped_paragraph) uniform_pointer = &uniform_summary;
    line_direction = cached.direction;
  } else if (paragraph_summary != nullptr &&
             paragraph_summary->summary.kind ==
                 PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_V1) {
    line_direction =
        paragraph_summary->summary.paragraph.direction.direction;
  } else if (paragraph_summary != nullptr &&
             paragraph_summary->summary.kind ==
                 PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_LOCAL_BIDI_V1) {
    line_direction =
        paragraph_summary->summary.paragraph.direction.direction;
  } else if (paragraph_summary != nullptr &&
             paragraph_summary->summary.kind ==
                 PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_BIDI_SOURCE_WINDOW_V1) {
    line_direction =
        paragraph_summary->summary.paragraph.direction.direction;
  }
  bool range_layout_created = false;
  if (complete_paragraph_context && !has_tabs &&
      paragraph_summary != nullptr) {
    const std::uint64_t source_offset =
        paragraph_summary->summary.paragraph.direction
            .source_slice_byte_offset + wrap_offset;
    range_layout_created =
        plainroot::ui::widgets::try_create_text_area_visual_paragraph_range_layout(
            widget, paragraph_summary, static_cast<size_t>(source_offset),
            length, &line.layout, &line.metrics);
  }
  const bool async_paragraph_fallback =
      complete_paragraph_context && !range_layout_created &&
      !has_tabs && widget->async_paragraph_analysis;
  uint32_t layout_context_item_offset =
      paragraph_summary != nullptr && !async_paragraph_fallback
          ? paragraph_summary->shaping_context_item_offset + wrap_offset
          : 0;
  const char* shaping_context_utf8 = nullptr;
  uint32_t shaping_context_utf8_length = 0;
  if (paragraph_summary != nullptr && !async_paragraph_fallback) {
    if (paragraph_summary->complete_paragraph_utf8 != nullptr) {
      shaping_context_utf8 =
          paragraph_summary->complete_paragraph_utf8->data();
      shaping_context_utf8_length = static_cast<uint32_t>(
          paragraph_summary->complete_paragraph_utf8->size());
    } else if (!paragraph_summary->shaping_context_utf8.empty()) {
      shaping_context_utf8 = paragraph_summary->shaping_context_utf8.data();
      shaping_context_utf8_length = static_cast<uint32_t>(
          paragraph_summary->shaping_context_utf8.size());
    }
  }
  std::string expanded_shaping_context;
  if (has_tabs && shaping_context_utf8 != nullptr &&
      shaping_context_utf8_length != 0) {
    const size_t source_context_offset = layout_context_item_offset;
    if (source_context_offset > shaping_context_utf8_length ||
        length > shaping_context_utf8_length - source_context_offset ||
        line.display_text.size() < length ||
        std::string_view(shaping_context_utf8 + source_context_offset,
                         length) !=
            std::string_view(text.data() + start, length))
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    try {
      const size_t suffix_offset = source_context_offset + length;
      const size_t maximum_context_bytes =
          complete_paragraph_context
              ? PLAINROOT_RENDER_TEXT_COMPLETE_PARAGRAPH_MAX_BYTES_V1
              : PLAINROOT_RENDER_TEXT_SHAPING_CONTEXT_MAX_BYTES_V1;
      if (source_context_offset > maximum_context_bytes ||
          line.display_text.size() >
              maximum_context_bytes - source_context_offset)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      const size_t prefix_and_display =
          source_context_offset + line.display_text.size();
      size_t suffix_length = shaping_context_utf8_length - suffix_offset;
      if (complete_paragraph_context) {
        if (suffix_length > maximum_context_bytes - prefix_and_display)
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      } else {
        suffix_length = std::min(
            maximum_context_bytes - prefix_and_display, suffix_length);
        while (suffix_length > 0 &&
               suffix_offset + suffix_length < shaping_context_utf8_length &&
               (static_cast<unsigned char>(
                    shaping_context_utf8[suffix_offset + suffix_length]) &
                0xc0U) == 0x80U)
          --suffix_length;
      }
      expanded_shaping_context.reserve(prefix_and_display + suffix_length);
      expanded_shaping_context.append(shaping_context_utf8,
                                     source_context_offset);
      expanded_shaping_context.append(line.display_text);
      expanded_shaping_context.append(
          shaping_context_utf8 + suffix_offset,
          suffix_length);
    } catch (const std::bad_alloc&) {
      return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
    } catch (...) {
      return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
    }
    if (expanded_shaping_context.size() > UINT32_MAX)
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    shaping_context_utf8 = expanded_shaping_context.data();
    shaping_context_utf8_length = static_cast<uint32_t>(
        expanded_shaping_context.size());
  }
  if (!range_layout_created && paragraph_summary != nullptr &&
      paragraph_summary->summary.kind ==
          PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_BIDI_SOURCE_WINDOW_V1 &&
      !paragraph_summary->source_visual_runs.empty()) {
    std::vector<plainroot_render_text_bidi_source_visual_run_v1>
        translated_source_visual_runs;
    std::vector<plainroot_render_text_bidi_source_visual_run_v1> sliced_runs;
    const auto& paragraph_runs = paragraph_summary->source_visual_runs;
    const auto* source_visual_runs = paragraph_runs.data();
    std::size_t source_visual_run_count = paragraph_runs.size();
    std::uint64_t source_window_byte_offset =
        paragraph_summary->source_window_byte_offset + wrap_offset;
    auto has_preceding = paragraph_summary->source_has_preceding_level;
    auto preceding = paragraph_summary->source_preceding_resolved_level;
    auto has_following = paragraph_summary->source_has_following_level;
    auto following = paragraph_summary->source_following_resolved_level;
    if (wrapped_paragraph) {
      const auto end = source_window_byte_offset + length;
      for (const auto& run : paragraph_runs) {
        if (run.byte_start < source_window_byte_offset && source_window_byte_offset <= run.byte_end) {
          preceding = run.resolved_level;
          has_preceding = 1;
        }
        if (run.byte_start <= end && end < run.byte_end) {
          following = run.resolved_level;
          has_following = 1;
        }
        auto slice = run;
        slice.byte_start = std::max(run.byte_start, source_window_byte_offset);
        slice.byte_end = std::min(run.byte_end, end);
        if (slice.byte_start < slice.byte_end) sliced_runs.push_back(slice);
      }
      source_visual_runs = sliced_runs.data();
      source_visual_run_count = sliced_runs.size();
    }
    bool source_runs_layout_compatible = true;
    if (has_tabs) {
      source_runs_layout_compatible =
          line.source_to_display.size() == length + 1 &&
          line.display_text.size() == layout_text.size();
      if (source_runs_layout_compatible) {
        try {
          translated_source_visual_runs.reserve(source_visual_run_count);
          for (size_t i = 0; i < source_visual_run_count; ++i) {
            const auto& source_run = source_visual_runs[i];
            if (source_run.byte_start < source_window_byte_offset ||
                source_run.byte_end <= source_run.byte_start) {
              source_runs_layout_compatible = false;
              break;
            }
            const std::uint64_t local_start_u64 =
                source_run.byte_start - source_window_byte_offset;
            const std::uint64_t local_end_u64 =
                source_run.byte_end - source_window_byte_offset;
            if (local_end_u64 > length || local_start_u64 >= local_end_u64) {
              source_runs_layout_compatible = false;
              break;
            }
            const auto local_start = static_cast<std::size_t>(local_start_u64);
            const auto local_end = static_cast<std::size_t>(local_end_u64);
            auto display_run = source_run;
            display_run.byte_start = line.source_to_display[local_start];
            display_run.byte_end = line.source_to_display[local_end];
            if (display_run.byte_start >= display_run.byte_end) {
              source_runs_layout_compatible = false;
              break;
            }
            translated_source_visual_runs.push_back(display_run);
          }
        } catch (const std::bad_alloc &) {
          return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
        } catch (...) {
          return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
        }
      }
      if (source_runs_layout_compatible &&
          translated_source_visual_runs.size() == source_visual_run_count) {
        source_visual_runs = translated_source_visual_runs.data();
        // Tab expansion creates a display-space coordinate system for this
        // bounded line. The text layout only needs window-local run offsets;
        // the text area retains the source/display caret mapping separately.
        source_window_byte_offset = 0;
      } else {
        source_runs_layout_compatible = false;
      }
    }
    if (source_runs_layout_compatible) {
      source_window_attempted = true;
      plainroot_render_text_bidi_source_layout_options_v2 source_options{};
      source_options.struct_size = sizeof(source_options);
      source_options.base.struct_size = sizeof(source_options.base);
      source_options.base.base.struct_size = sizeof(source_options.base.base);
      source_options.base.base.base.struct_size =
          sizeof(source_options.base.base.base);
      source_options.base.base.base.utf8 = layout_text.data();
      source_options.base.base.base.utf8_length =
          static_cast<std::uint32_t>(layout_text.size());
      source_options.base.base.base.font_size = widget->owner->theme.font_size;
      source_options.base.base.base.direction =
          line_direction == PLAINROOT_UI_TEXT_RTL ? PLAINROOT_RENDER_TEXT_RTL
                                                  : PLAINROOT_RENDER_TEXT_LTR;
      source_options.base.base.base.language =
          widget->owner->language.empty() ? nullptr
                                          : widget->owner->language.c_str();
      source_options.base.base.font_weight = 400.0F;
      source_options.base.base.letter_spacing = 0.0F;
      source_options.base.base.line_height = 0.0F;
      source_options.base.source_window_byte_offset = source_window_byte_offset;
      source_options.base.visual_runs = source_visual_runs;
      source_options.base.visual_run_count = source_visual_run_count;
      source_options.base.shaping_context_utf8 = shaping_context_utf8;
      source_options.base.shaping_context_utf8_length =
          shaping_context_utf8_length;
      source_options.base.shaping_context_item_offset =
          layout_context_item_offset;
      source_options.base.output_budget_bytes =
          paragraph_summary->source_visual_output_budget_bytes;
      source_options.has_preceding_level = has_preceding;
      source_options.preceding_resolved_level = preceding;
      source_options.has_following_level = has_following;
      source_options.following_resolved_level = following;
      const auto source_window_started =
          profile ? Clock::now() : Clock::time_point{};
      line.layout = plainroot_render_text_layout_create_bidi_source_window_v2(
          widget->owner->text_context, &source_options);
      if (line.layout != nullptr &&
          plainroot_render_text_layout_metrics_v1(line.layout, &line.metrics)) {
        range_layout_created = true;
      } else {
        plainroot_render_text_layout_destroy(line.layout);
        line.layout = nullptr;
      }
      source_window_created = range_layout_created;
      if (profile)
        source_window_ms = std::chrono::duration<double, std::milli>(
                               Clock::now() - source_window_started)
                               .count();
    }
  }
  plainroot_ui_result_v1 result = PLAINROOT_UI_RESULT_OK;
  if (!range_layout_created) {
    const auto fallback_started = profile ? Clock::now() : Clock::time_point{};
    result = plainroot::ui::widgets::make_text_layout(
            widget->owner, layout_text, widget->owner->text_context,
            &line.layout, &line.metrics, line_direction, 1.0F, 400.0F, 0.0F,
            0.0F, ascii_summary, uniform_pointer, shaping_context_utf8,
            shaping_context_utf8_length,
            layout_context_item_offset,
            complete_paragraph_context && !async_paragraph_fallback,
            !complete_paragraph_context &&
                shaping_context_utf8 != nullptr &&
                paragraph_summary != nullptr &&
                (paragraph_summary->summary.kind ==
                     PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_V1 ||
                 paragraph_summary->summary.kind ==
                     PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_BIDI_SOURCE_WINDOW_V1));
    if (profile)
      fallback_layout_ms = std::chrono::duration<double, std::milli>(
                               Clock::now() - fallback_started)
                               .count();
  }
  if (profile && paragraph_summary != nullptr &&
      paragraph_summary->summary.kind ==
          PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_BIDI_SOURCE_WINDOW_V1) {
    std::fprintf(stderr,
                 "plainroot-ui-profile op=text-area-source-window "
                 "start=%zu bytes=%zu runs=%zu attempted=%u created=%u "
                 "source_window_ms=%.3f fallback_ms=%.3f result=%u\n",
                 start, length, paragraph_summary->source_visual_runs.size(),
                 source_window_attempted ? 1U : 0U,
                 source_window_created ? 1U : 0U, source_window_ms,
                 fallback_layout_ms, static_cast<unsigned>(result));
  }
  if (result != PLAINROOT_UI_RESULT_OK) {
    plainroot_render_text_layout_destroy(line.layout);
    return result;
  }
  line.direction = line_direction == PLAINROOT_UI_TEXT_DIRECTION_INHERIT
                       ? plainroot::ui::widgets::text_direction_internal(
                             widget)
                       : line_direction;
  if (profile) {
    const double total_ms = std::chrono::duration<double, std::milli>(
                                Clock::now() - line_started)
                                .count();
    std::fprintf(stderr,
                 "plainroot-ui-profile op=text-area-line-layout start=%zu "
                 "bytes=%zu path=%s renderer_ms=%.3f total_ms=%.3f\n",
                 start, length,
                 range_layout_created ? "paragraph-range" : "text-layout",
                 fallback_layout_ms, total_ms);
  }
  *output = std::move(line);
  return PLAINROOT_UI_RESULT_OK;
}

}  // namespace

namespace plainroot::ui::widgets {

plainroot_ui_result_v1 wrap_text_area_lines(
    plainroot_ui_widget* widget, const std::string& text,
    std::vector<plainroot_ui_text_line>& lines) {
  const float width = widget->text_area_wrap_width;
  if (width <= 0 || std::none_of(lines.begin(), lines.end(), [width](const auto& line) {
        return line.metrics.advance_x > width && line.length > 1;
      }))
    return PLAINROOT_UI_RESULT_OK;

  struct Boundary {
    size_t offset;
    float advance = 0;
    bool word_break = false;
  };
  const auto locale = widget->owner->language.empty()
      ? "root" : widget->owner->language.c_str();
  UErrorCode error = U_ZERO_ERROR;
  std::unique_ptr<UBreakIterator, decltype(&ubrk_close)> characters(
      ubrk_open(UBRK_CHARACTER, locale, nullptr, 0, &error), ubrk_close);
  std::unique_ptr<UBreakIterator, decltype(&ubrk_close)> words(
      ubrk_open(UBRK_LINE, locale, nullptr, 0, &error), ubrk_close);
  if (U_FAILURE(error)) return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  std::vector<plainroot_ui_text_line> wrapped;
  struct Cleanup {
    std::vector<plainroot_ui_text_line>& lines;
    ~Cleanup() {
      for (auto& line : lines) plainroot_render_text_layout_destroy(line.layout);
    }
  } cleanup{wrapped};
  wrapped.reserve(lines.size());

  for (auto& line : lines) {
    if (line.metrics.advance_x <= width || line.length <= 1) {
      wrapped.push_back(std::move(line));
      line.layout = nullptr;
      continue;
    }
    std::unique_ptr<UText, decltype(&utext_close)> source(utext_openUTF8(
        nullptr, text.data() + line.start, line.length, &error), utext_close);
    ubrk_setUText(characters.get(), source.get(), &error);
    ubrk_setUText(words.get(), source.get(), &error);
    if (U_FAILURE(error)) return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
    std::vector<Boundary> boundaries;
    int32_t word = ubrk_first(words.get());
    for (int32_t position = ubrk_first(characters.get()); position != UBRK_DONE;
         position = ubrk_next(characters.get())) {
      while (word != UBRK_DONE && word < position) word = ubrk_next(words.get());
      boundaries.push_back({static_cast<size_t>(position), 0.0F, word == position});
    }
    if (boundaries.size() < 2) return PLAINROOT_UI_RESULT_INTERNAL_ERROR;

    const size_t count = plainroot_render_text_layout_glyph_count(line.layout);
    for (size_t i = 0; i < count; ++i) {
      plainroot_render_text_glyph_v1 glyph{};
      glyph.struct_size = sizeof(glyph);
      if (!plainroot_render_text_layout_glyph_v1(line.layout, i, &glyph))
        continue;
      const size_t offset = line.display_to_source.empty() ? glyph.cluster
          : line.display_to_source[std::min<size_t>(
                glyph.cluster, line.display_to_source.size() - 1)];
      const auto next = std::upper_bound(boundaries.begin(), boundaries.end(),
          offset, [](size_t byte, const Boundary& boundary) {
            return byte < boundary.offset;
          });
      if (next != boundaries.end()) next->advance += std::abs(glyph.advance_x);
    }
    for (size_t i = 1; i < boundaries.size(); ++i)
      boundaries[i].advance += boundaries[i - 1].advance;
    const auto prefer_word_break = [&](size_t begin, size_t end) {
      for (size_t at = end; at > begin; --at)
        if (boundaries[at].word_break) return at;
      return end;
    };
    for (size_t begin = 0; begin + 1 < boundaries.size();) {
      const auto next = std::upper_bound(boundaries.begin() + begin + 1,
          boundaries.end(), boundaries[begin].advance + width,
          [](float limit, const Boundary& boundary) { return limit < boundary.advance; });
      size_t end = std::max(begin + 1,
                            static_cast<size_t>(next - boundaries.begin() - 1));
      end = prefer_word_break(begin, end);
      plainroot_ui_text_line segment;
      for (;;) {
        const auto result = append_line_layout(widget, text,
            line.start + boundaries[begin].offset,
            boundaries[end].offset - boundaries[begin].offset,
            &segment, &line);
        if (result != PLAINROOT_UI_RESULT_OK) return result;
        if (segment.metrics.advance_x <= width || end == begin + 1) break;
        plainroot_render_text_layout_destroy(segment.layout);
        segment.layout = nullptr;
        // Reshaping at the new boundary and restarting tabs can change advances.
        const auto fit = static_cast<size_t>(
            (end - begin) * (width / segment.metrics.advance_x));
        end = prefer_word_break(begin,
            std::clamp(begin + fit, begin + 1, end - 1));
      }
      try {
        wrapped.push_back(std::move(segment));
      } catch (...) {
        plainroot_render_text_layout_destroy(segment.layout);
        throw;
      }
      begin = end;
    }
    plainroot_render_text_layout_destroy(line.layout);
    line.layout = nullptr;
  }
  lines.swap(wrapped);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 append_text_area_line_layouts(
    plainroot_ui_widget* widget, const std::string& text,
    const std::vector<TextLineRange>& ranges,
    std::vector<plainroot_ui_text_line>& lines) {
  lines.resize(ranges.size());
  const auto layout_started = std::chrono::steady_clock::now();
  size_t total_bytes = 0;
  for (const auto& range : ranges) {
    if (range.length > std::numeric_limits<size_t>::max() - total_bytes)
      return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
    total_bytes += range.length;
  }

  size_t workers = 1;
  if (ranges.size() >= 4 && total_bytes >= kParallelTextLayoutThresholdBytes) {
    const size_t available = std::thread::hardware_concurrency();
    workers = std::min(kMaximumParallelTextLayoutWorkers,
                       std::min(ranges.size(), std::max<size_t>(1, available)));
  }

  if (workers == 1) {
    for (size_t index = 0; index < ranges.size(); ++index) {
      const auto& range = ranges[index];
      const auto result = append_line_layout(
          widget, text, range.start, range.length, &lines[index]);
      if (result != PLAINROOT_UI_RESULT_OK) return result;
    }
    if (total_bytes >= 1024 && text_area_profile_enabled()) {
      const double total_ms = std::chrono::duration<double, std::milli>(
                                  std::chrono::steady_clock::now() -
                                  layout_started)
                                  .count();
      std::fprintf(stderr,
                   "plainroot-ui-profile op=text-area-layout-workers "
                   "workers=1 lines=%zu bytes=%zu thread_create_ms=0 "
                   "total_ms=%.3f\n",
                   ranges.size(), total_bytes, total_ms);
    }
    return PLAINROOT_UI_RESULT_OK;
  }

  std::atomic<size_t> next_range{0};
  std::atomic<int> first_error{PLAINROOT_UI_RESULT_OK};
  // UI state stays on the caller thread. Workers read the immutable text
  // context and each writes a separate pre-sized line slot.
  const auto worker = [&]() noexcept {
    for (;;) {
      if (first_error.load(std::memory_order_acquire) !=
          PLAINROOT_UI_RESULT_OK)
        return;
      const size_t index = next_range.fetch_add(1, std::memory_order_relaxed);
      if (index >= ranges.size()) return;
      try {
        const auto& range = ranges[index];
        const auto result = append_line_layout(
            widget, text, range.start, range.length, &lines[index]);
        if (result != PLAINROOT_UI_RESULT_OK) {
          int expected = PLAINROOT_UI_RESULT_OK;
          first_error.compare_exchange_strong(
              expected, result, std::memory_order_release,
              std::memory_order_relaxed);
          return;
        }
      } catch (const std::bad_alloc&) {
        int expected = PLAINROOT_UI_RESULT_OK;
        first_error.compare_exchange_strong(
            expected, PLAINROOT_UI_RESULT_OUT_OF_MEMORY,
            std::memory_order_release, std::memory_order_relaxed);
        return;
      } catch (...) {
        int expected = PLAINROOT_UI_RESULT_OK;
        first_error.compare_exchange_strong(
            expected, PLAINROOT_UI_RESULT_INTERNAL_ERROR,
            std::memory_order_release, std::memory_order_relaxed);
        return;
      }
    }
  };

  std::vector<std::jthread> threads;
  threads.reserve(workers - 1);
  const auto thread_creation_started = std::chrono::steady_clock::now();
  for (size_t index = 1; index < workers; ++index)
    threads.emplace_back(worker);
  const double thread_creation_ms = std::chrono::duration<double, std::milli>(
                                       std::chrono::steady_clock::now() -
                                       thread_creation_started)
                                       .count();
  worker();
  for (auto& thread : threads) thread.join();
  if (total_bytes >= 1024 && text_area_profile_enabled()) {
    const double total_ms = std::chrono::duration<double, std::milli>(
                                std::chrono::steady_clock::now() -
                                layout_started)
                                .count();
    std::fprintf(stderr,
                 "plainroot-ui-profile op=text-area-layout-workers "
                 "workers=%zu lines=%zu bytes=%zu thread_create_ms=%.3f "
                 "total_ms=%.3f\n",
                 workers, ranges.size(), total_bytes, thread_creation_ms,
                 total_ms);
  }
  return static_cast<plainroot_ui_result_v1>(
      first_error.load(std::memory_order_acquire));
}

}  // namespace plainroot::ui::widgets
