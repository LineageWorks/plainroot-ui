#include "widget_rich_text_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>
#include <type_traits>

namespace {

constexpr uint32_t emphasis = PLAINROOT_UI_RICH_TEXT_BOLD | PLAINROOT_UI_RICH_TEXT_ITALIC;

size_t face_slot(uint32_t style) {
  return (style & PLAINROOT_UI_RICH_TEXT_BOLD ? 1 : 0) +
         (style & PLAINROOT_UI_RICH_TEXT_ITALIC ? 2 : 0) - 1;
}

bool link_run(const plainroot_ui_rich_text_run& run) {
  return run.activated != nullptr && !run.link_uri.empty();
}

void reset_selection(plainroot_ui_widget* widget) {
  widget->cursor = widget->selection_anchor = 0;
  widget->active_link_run = 0;
  if (widget->owner->focused == widget)
    widget->owner->focused_link_run = static_cast<size_t>(-1);
  if (widget->owner->pressed == widget)
    widget->owner->pressed_link_run = static_cast<size_t>(-1);
}

bool fragment_metrics(
    const plainroot_render_text_paragraph_fragment_v1& fragment,
    plainroot_render_text_metrics_v1* metrics) {
  metrics->struct_size = sizeof(*metrics);
  return fragment.layout != nullptr &&
      plainroot_render_text_layout_metrics_v1(fragment.layout, metrics) != 0;
}

size_t global_fragment_begin(const plainroot_ui_widget* widget,
                             const plainroot_render_text_paragraph_fragment_v1& f) {
  if (f.run_index >= widget->rich_text_runs.size()) return widget->text.size();
  return widget->rich_text_runs[f.run_index].text_offset + f.source_offset;
}

size_t fragment_cursor_at_x(
    const plainroot_render_text_paragraph_fragment_v1& fragment,
    const plainroot_render_text_metrics_v1& metrics, size_t begin, size_t end,
    float local_x, bool rtl) {
  const size_t glyph_count =
      plainroot_render_text_layout_glyph_count(fragment.layout);
  if (glyph_count == 0) {
    const float midpoint = fragment.x + metrics.advance_x * 0.5F;
    return rtl ? (local_x < midpoint ? end : begin)
               : (local_x > midpoint ? end : begin);
  }
  float nearest = std::numeric_limits<float>::max();
  size_t result = rtl ? end : begin;
  for (size_t glyph_index = 0; glyph_index < glyph_count; ++glyph_index) {
    plainroot_render_text_glyph_v1 glyph{};
    glyph.struct_size = sizeof(glyph);
    if (!plainroot_render_text_layout_glyph_v1(fragment.layout, glyph_index,
                                              &glyph))
      continue;
    const float midpoint = fragment.x + glyph.x + glyph.advance_x * 0.5F;
    const float distance = std::abs(local_x - midpoint);
    if (distance >= nearest) continue;
    nearest = distance;
    size_t cluster_end = fragment.source_length;
    for (size_t next_index = 0; next_index < glyph_count; ++next_index) {
      plainroot_render_text_glyph_v1 next{};
      next.struct_size = sizeof(next);
      if (plainroot_render_text_layout_glyph_v1(fragment.layout, next_index,
                                               &next) &&
          next.cluster > glyph.cluster)
        cluster_end = std::min(cluster_end,
                               static_cast<size_t>(next.cluster));
    }
    const size_t cluster_begin = begin + glyph.cluster;
    const size_t cluster_limit = std::min(end, begin + cluster_end);
    const bool toward_logical_end = rtl ? local_x < midpoint
                                        : local_x > midpoint;
    result = toward_logical_end ? cluster_limit : cluster_begin;
  }
  return std::clamp(result, begin, end);
}

}  // namespace

namespace plainroot::ui::widgets {

plainroot_ui_result_v1 rebuild_rich_text_internal(plainroot_ui_widget* widget,
                                                 float width) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_RICH_TEXT ||
      !std::isfinite(width) || width < 0.0F)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (widget->parent && widget->parent->code_block) width = 0.0F;
  try {
    const auto& context = *widget->owner;
    const float font_size = effective_rich_text_font_size_internal(&context);
    const bool rtl = text_direction_internal(widget) == PLAINROOT_UI_TEXT_RTL;
    const uint32_t direction = widget->text_direction == PLAINROOT_UI_TEXT_DIRECTION_AUTO
        ? static_cast<uint32_t>(rtl ? PLAINROOT_RENDER_TEXT_PARAGRAPH_DEFAULT_RTL
                                    : PLAINROOT_RENDER_TEXT_PARAGRAPH_DEFAULT_LTR)
        : static_cast<uint32_t>(rtl ? PLAINROOT_RENDER_TEXT_RTL : PLAINROOT_RENDER_TEXT_LTR);
    const std::string& language = context.language;
    for (auto& entry : widget->paragraph_layout_cache) {
      if (entry.text_revision == widget->rich_text_revision &&
          entry.width == width && entry.font_size == font_size &&
          entry.direction == direction && entry.language == language) {
        widget->paragraph_layout = entry.layout;
        widget->paragraph_metrics = entry.metrics;
        return PLAINROOT_UI_RESULT_OK;
      }
    }

    std::vector<plainroot_render_text_run_v3> runs(widget->rich_text_runs.size());
    for (size_t i = 0; i < runs.size(); ++i) {
      const auto& source = widget->rich_text_runs[i];
      const auto style = source.decorations & emphasis;
      runs[i] = {sizeof(runs[i]),
          {sizeof(runs[i].base),
           {sizeof(runs[i].base.base), source.text.data(), static_cast<uint32_t>(source.text.size())},
           style == 0 ? nullptr : context.rich_text_faces[face_slot(style)],
           style & PLAINROOT_UI_RICH_TEXT_BOLD ? 700.0F : 0.0F},
          source.image_width, source.image_height};
    }
    plainroot_render_text_paragraph_options_v2 options{};
    options.struct_size = sizeof(options);
    options.base.struct_size = sizeof(options.base);
    options.base.max_width = width;
    options.base.font_size = font_size;
    options.base.direction = direction;
    options.base.language = language.empty() ? nullptr : language.c_str();
    options.font_weight = 400.0F;
    plainroot_ui_rich_text_layout_cache_entry entry;
    entry.text_revision = widget->rich_text_revision;
    entry.width = width;
    entry.font_size = font_size;
    entry.direction = direction;
    entry.language = language;
    auto* next = plainroot_render_text_paragraph_layout_create_v4(
        widget->owner->text_context, &options, runs.data(), runs.size());
    if (next == nullptr) return PLAINROOT_UI_RESULT_RENDER_ERROR;
    plainroot_render_text_paragraph_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    if (!plainroot_render_text_paragraph_layout_metrics_v1(next, &metrics)) {
      plainroot_render_text_paragraph_layout_destroy(next);
      return PLAINROOT_UI_RESULT_RENDER_ERROR;
    }
    entry.layout = next;
    entry.metrics = metrics;
    try {
      widget->paragraph_layout_cache.push_back(std::move(entry));
    } catch (...) {
      plainroot_render_text_paragraph_layout_destroy(next);
      throw;
    }
    widget->paragraph_layout = next;
    widget->paragraph_metrics = metrics;

    for (auto current = widget->paragraph_layout_cache.begin();
         current != widget->paragraph_layout_cache.end();) {
      if (current->layout != next &&
          (current->text_revision != widget->rich_text_revision ||
           current->font_size != font_size || current->direction != direction ||
           current->language != language)) {
        plainroot_render_text_paragraph_layout_destroy(current->layout);
        current = widget->paragraph_layout_cache.erase(current);
      } else {
        ++current;
      }
    }
    constexpr size_t maximum_cached_widths = 4;
    while (widget->paragraph_layout_cache.size() > maximum_cached_widths) {
      auto oldest = widget->paragraph_layout_cache.begin();
      if (oldest->layout == next) ++oldest;
      plainroot_render_text_paragraph_layout_destroy(oldest->layout);
      widget->paragraph_layout_cache.erase(oldest);
    }
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

size_t rich_text_cursor_from_xy_internal(const plainroot_ui_widget* widget,
                                         float x, float y) {
  if (widget == nullptr || widget->paragraph_layout == nullptr ||
      widget->paragraph_metrics.line_count == 0)
    return 0;
  const float local_x = x - widget->bounds.x;
  const float local_y = y - widget->bounds.y;
  size_t selected_line = 0;
  float line_bottom = 0.0F;
  for (size_t line_index = 0;
       line_index < widget->paragraph_metrics.line_count; ++line_index) {
    plainroot_render_text_paragraph_line_v1 line{};
    line.struct_size = sizeof(line);
    if (!plainroot_render_text_paragraph_layout_line_v1(
            widget->paragraph_layout, line_index, &line))
      continue;
    line_bottom += line.height;
    selected_line = line_index;
    if (local_y < line_bottom) break;
  }

  size_t logical_begin = widget->text.size();
  size_t logical_end = 0;
  float visual_left = std::numeric_limits<float>::max();
  float visual_right = std::numeric_limits<float>::lowest();
  float closest_caret = std::numeric_limits<float>::max();
  size_t caret = 0;
  const bool auto_direction = widget->text_direction == PLAINROOT_UI_TEXT_DIRECTION_AUTO;
  const bool inherited_rtl = text_direction_internal(widget) == PLAINROOT_UI_TEXT_RTL;
  const bool line_rtl = auto_direction
      ? plainroot_render_text_paragraph_layout_line_direction_v1(widget->paragraph_layout,
          selected_line) == PLAINROOT_RENDER_TEXT_RTL
      : inherited_rtl;
  bool has_fragment = false;
  for (size_t index = 0; index < widget->paragraph_metrics.fragment_count;
       ++index) {
    plainroot_render_text_paragraph_fragment_v2 item{};
    item.struct_size = sizeof(item);
    item.base.struct_size = sizeof(item.base);
    const auto& fragment = item.base;
    if (!plainroot_render_text_paragraph_layout_fragment_v2(
            widget->paragraph_layout, index, &item) ||
        fragment.line_index != selected_line)
      continue;
    const size_t begin = global_fragment_begin(widget, fragment);
    const size_t end = begin + fragment.source_length;
    logical_begin = std::min(logical_begin, begin);
    logical_end = std::max(logical_end, end);
    has_fragment = true;
    plainroot_render_text_metrics_v1 metrics{};
    if (item.object_width > 0) metrics.advance_x = item.object_width;
    else if (!fragment_metrics(fragment, &metrics)) continue;
    const float fragment_left = std::min(fragment.x,
                                         fragment.x + metrics.advance_x);
    const float fragment_right = std::max(fragment.x,
                                          fragment.x + metrics.advance_x);
    if (auto_direction) {
      plainroot_render_text_caret_stop_v1 stop{};
      stop.struct_size = sizeof(stop);
      if (fragment.layout && plainroot_render_text_layout_hit_test_v1(
              fragment.layout, local_x - fragment.x, &stop)) {
        const float distance = std::abs(local_x - fragment.x - stop.x);
        if (distance < closest_caret) {
          closest_caret = distance;
          caret = std::min(end, begin + stop.utf8_offset);
        }
      } else {
        const float left = std::abs(local_x - fragment_left);
        const float right = std::abs(local_x - fragment_right);
        if (std::min(left, right) < closest_caret) {
          closest_caret = std::min(left, right);
          const bool at_leading_edge = line_rtl ? right < left : left <= right;
          caret = at_leading_edge ? begin : end;
        }
      }
      continue;
    }
    visual_left = std::min(visual_left, fragment_left);
    visual_right = std::max(visual_right, fragment_right);
    if (local_x >= fragment_left && local_x <= fragment_right)
      return fragment_cursor_at_x(
          fragment, metrics, begin, end, local_x,
          inherited_rtl);
  }
  if (!has_fragment) return 0;
  if (auto_direction) return caret;
  if (local_x < visual_left) return inherited_rtl ? logical_end : logical_begin;
  if (local_x > visual_right) return inherited_rtl ? logical_begin : logical_end;
  return inherited_rtl ? logical_end : logical_begin;
}

bool rich_text_cursor_rtl_internal(const plainroot_ui_widget* widget) {
  if (widget->text_direction == PLAINROOT_UI_TEXT_DIRECTION_AUTO) {
    const uint32_t direction = plainroot_render_text_paragraph_layout_line_direction_v1(
        widget->paragraph_layout, rich_text_line_index_internal(widget, widget->cursor));
    if (direction != 0) return direction == PLAINROOT_RENDER_TEXT_RTL;
  }
  return text_direction_internal(widget) == PLAINROOT_UI_TEXT_RTL;
}

size_t rich_text_line_index_internal(const plainroot_ui_widget* widget,
                                     size_t cursor) {
  if (widget == nullptr || widget->paragraph_layout == nullptr ||
      widget->paragraph_metrics.line_count == 0)
    return 0;
  size_t candidate = 0;
  size_t smallest_distance = std::numeric_limits<size_t>::max();
  for (size_t line = 0; line < widget->paragraph_metrics.line_count; ++line) {
    size_t begin = 0;
    size_t end = 0;
    rich_text_line_bounds_internal(widget, line, &begin, &end);
    const size_t distance = cursor < begin ? begin - cursor
        : cursor > end ? cursor - end : 0;
    if (distance < smallest_distance) {
      candidate = line;
      smallest_distance = distance;
    }
  }
  return candidate;
}

void rich_text_line_bounds_internal(const plainroot_ui_widget* widget,
                                    size_t line_index, size_t* begin,
                                    size_t* end) {
  *begin = widget == nullptr ? 0 : widget->text.size();
  *end = 0;
  if (widget == nullptr || widget->paragraph_layout == nullptr) return;
  for (size_t index = 0; index < widget->paragraph_metrics.fragment_count;
       ++index) {
    plainroot_render_text_paragraph_fragment_v1 fragment{};
    fragment.struct_size = sizeof(fragment);
    if (!plainroot_render_text_paragraph_layout_fragment_v1(
            widget->paragraph_layout, index, &fragment) ||
        fragment.line_index != line_index)
      continue;
    const size_t fragment_begin = global_fragment_begin(widget, fragment);
    *begin = std::min(*begin, fragment_begin);
    *end = std::max(*end, fragment_begin + fragment.source_length);
  }
  if (*begin == widget->text.size() && *end == 0) *begin = *end = 0;
}

bool rich_text_link_fragment_internal(const plainroot_ui_widget* widget, size_t index,
                                      size_t& link_start, plainroot_ui_rect_v1& bounds) {
  if (!widget || !widget->paragraph_layout) return false;
  plainroot_render_text_paragraph_fragment_v2 item{};
  item.struct_size = sizeof(item);
  item.base.struct_size = sizeof(item.base);
  const auto& fragment = item.base;
  if (!plainroot_render_text_paragraph_layout_fragment_v2(widget->paragraph_layout, index, &item) ||
      fragment.run_index >= widget->rich_text_runs.size()) return false;
  const auto& run = widget->rich_text_runs[fragment.run_index];
  if (!link_run(run)) return false;
  float width = item.object_width;
  float ascent = item.object_height;
  float descent = 0;
  if (width == 0) {
    plainroot_render_text_metrics_v1 metrics{};
    if (!fragment_metrics(fragment, &metrics)) return false;
    width = metrics.advance_x;
    ascent = metrics.ascent;
    descent = metrics.descent;
  }
  link_start = run.link_start;
  bounds = {sizeof(bounds), widget->bounds.x + fragment.x,
            widget->bounds.y + fragment.baseline - ascent, width, ascent + descent};
  return true;
}

size_t rich_text_link_at_internal(const plainroot_ui_widget* widget, float x, float y) {
  if (widget) {
    for (size_t i = 0; i < widget->paragraph_metrics.fragment_count; ++i) {
      plainroot_ui_rect_v1 bounds{};
      size_t link;
      if (rich_text_link_fragment_internal(widget, i, link, bounds) &&
          x >= bounds.x && x <= bounds.x + bounds.width &&
          y >= bounds.y && y <= bounds.y + bounds.height) return link;
    }
  }
  return std::numeric_limits<size_t>::max();
}

bool rich_text_activate_link_internal(plainroot_ui_widget* widget,
                                     size_t run_index) {
  if (widget == nullptr || run_index >= widget->rich_text_runs.size())
    return false;
  const auto& run = widget->rich_text_runs[run_index];
  if (!link_run(run)) return false;
  widget->active_link_run = run_index;
  run.activated(run.user_data, run.link_uri.data(),
                static_cast<uint32_t>(run.link_uri.size()));
  return true;
}

}  // namespace plainroot::ui::widgets

extern "C" plainroot_ui_result_v1 plainroot_ui_context_set_rich_text_faces_v1(
    plainroot_ui_context* context, uint32_t style,
    const plainroot_ui_font_face_v1* faces, size_t face_count) {
  if (context == nullptr || style == 0 || (style & ~emphasis) != 0 ||
      faces == nullptr || face_count == 0 || face_count > 64)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto& slot = context->rich_text_faces[face_slot(style)];
  if (slot != nullptr && !context->widgets.empty())
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::vector<plainroot_render_text_font_source_v1> sources;
    sources.reserve(face_count);
    for (size_t index = 0; index < face_count; ++index) {
      const auto& face = faces[index];
      if (face.struct_size != sizeof(face)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      sources.push_back({sizeof(plainroot_render_text_font_source_v1), face.font_data, face.font_data_size,
                         face.face_index, face.variations, face.variation_count});
    }
    const plainroot_render_text_context_options_v3 options{
        sizeof(options), sources.data(), sources.size()};
    auto* resolved = plainroot_render_text_context_create_v3(&options);
    if (resolved == nullptr) return PLAINROOT_UI_RESULT_RENDER_ERROR;
    plainroot_render_text_context_destroy(slot);
    slot = resolved;
    for (const auto& widget : context->widgets)
      if (std::ranges::any_of(widget->rich_text_runs, [style](const auto& run) {
            return (run.decorations & emphasis) == style;
          }))
        ++widget->rich_text_revision;
    plainroot::ui::widgets::mark_dirty(context);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" plainroot_ui_widget* plainroot_ui_rich_text_create_v1(
    plainroot_ui_context* context, float preferred_width, float flex_weight) {
  if (context == nullptr || !std::isfinite(preferred_width) ||
      preferred_width < 0.0F || preferred_width > 1.0e7F)
    return nullptr;
  auto* widget = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_RICH_TEXT, flex_weight);
  if (widget == nullptr) return nullptr;
  widget->preferred_text_width = preferred_width > 0.0F
      ? preferred_width : 0.0F;
  return widget;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_rich_text_append_v1(
    plainroot_ui_widget* widget, const char* utf8, uint32_t utf8_length,
    uint32_t color_role, uint32_t decorations, const char* link_uri_utf8,
    uint32_t link_uri_length, plainroot_ui_link_activated_fn activated,
    void* user_data) {
  const plainroot_ui_rich_text_span_v1 span{sizeof(span), utf8, utf8_length,
      color_role, decorations, link_uri_utf8, link_uri_length, activated, user_data};
  return plainroot_ui_rich_text_append_spans_v1(widget, &span, 1);
}

template<class Span>
static plainroot_ui_result_v1 append_spans(
    plainroot_ui_widget* widget, const Span* spans, size_t count) {
  constexpr uint32_t supported = PLAINROOT_UI_RICH_TEXT_UNDERLINE |
      PLAINROOT_UI_RICH_TEXT_STRIKETHROUGH | PLAINROOT_UI_RICH_TEXT_CODE |
      PLAINROOT_UI_RICH_TEXT_LINK_CUSTOM_COLOR | emphasis;
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_RICH_TEXT ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget) ||
      (count != 0 && spans == nullptr))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (count == 0) return PLAINROOT_UI_RESULT_OK;
  try {
    std::vector<plainroot_ui_rich_text_run> additions;
    additions.reserve(count);
    const size_t old_length = widget->text.size();
    const size_t old_count = widget->rich_text_runs.size();
    const uint64_t old_revision = widget->rich_text_revision;
    size_t length = old_length;
    uint32_t previous_group = 0;
    for (size_t index = 0; index < count; ++index) {
      const auto& input = spans[index];
      if (input.struct_size != sizeof(input)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      plainroot_ui_rich_text_run run;
      uint32_t group = 0;
      const auto& span = [&]() -> const plainroot_ui_rich_text_span_v1& {
        if constexpr (std::is_same_v<Span, plainroot_ui_rich_text_span_v2>) {
          run.image_id = input.image_id;
          run.image_width = input.image_width;
          run.image_height = input.image_height;
          group = input.link_group;
          return input.base;
        } else {
          return input;
        }
      }();
      const bool image = run.image_width > 0;
      if (span.struct_size != sizeof(span) ||
          (run.image_width == 0) != (run.image_height == 0) ||
          !std::isfinite(run.image_width) || run.image_width < 0 || run.image_width > 16384 ||
          !std::isfinite(run.image_height) || run.image_height < 0 || run.image_height > 16384 ||
          (!image && run.image_id != 0) ||
          (span.utf8_length != 0 && span.utf8 == nullptr) ||
          (span.link_uri_length != 0 && span.link_uri_utf8 == nullptr) ||
          span.color_role >= PLAINROOT_UI_COLOR_ROLE_COUNT_V5 ||
          (span.decorations & ~supported) != 0 ||
          ((span.activated == nullptr) != (span.link_uri_length == 0)) ||
          span.utf8_length > widget->text.max_size() - length)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      run.text.assign(span.utf8 == nullptr ? "" : span.utf8, span.utf8_length);
      run.link_uri.assign(span.link_uri_utf8 == nullptr ? "" : span.link_uri_utf8,
                          span.link_uri_length);
      run.text_offset = length;
      run.color_role = span.color_role;
      run.decorations = span.decorations;
      run.activated = span.activated;
      run.user_data = span.user_data;
      if (image && run.text.empty()) run.text = "\xef\xbf\xbc";
      if (link_run(run)) {
        run.link_start = old_count + index;
        if (group != 0 && group == previous_group && !additions.empty()) {
          const auto& previous = additions.back();
          if (previous.link_uri == run.link_uri && previous.activated == run.activated &&
              previous.user_data == run.user_data)
            run.link_start = previous.link_start;
        }
      }
      previous_group = group;
      if (run.text.size() > widget->text.max_size() - length)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      length += run.text.size();
      additions.push_back(std::move(run));
    }
    if (count > widget->rich_text_runs.max_size() - old_count)
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    widget->text.reserve(length);
    widget->rich_text_runs.reserve(old_count + count);
    for (auto& run : additions) {
      widget->text.append(run.text);
      widget->rich_text_runs.push_back(std::move(run));
    }
    ++widget->rich_text_revision;
    const auto result = plainroot::ui::widgets::rebuild_rich_text_internal(
        widget, widget->preferred_text_width > 0.0F
            ? widget->preferred_text_width : 480.0F);
    if (result != PLAINROOT_UI_RESULT_OK) {
      widget->rich_text_runs.resize(old_count);
      widget->text.resize(old_length);
      widget->rich_text_revision = old_revision;
      return result;
    }
    plainroot::ui::widgets::mark_dirty(widget->owner);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" plainroot_ui_result_v1 plainroot_ui_rich_text_append_spans_v1(
    plainroot_ui_widget* widget, const plainroot_ui_rich_text_span_v1* spans,
    size_t count) {
  return append_spans(widget, spans, count);
}

extern "C" plainroot_ui_result_v1 plainroot_ui_rich_text_append_spans_v2(
    plainroot_ui_widget* widget, const plainroot_ui_rich_text_span_v2* spans,
    size_t count) {
  return append_spans(widget, spans, count);
}

extern "C" plainroot_ui_result_v1 plainroot_ui_rich_text_set_plain_text_v1(
    plainroot_ui_widget* widget, const char* utf8, uint32_t utf8_length) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_RICH_TEXT ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget) ||
      (utf8 == nullptr && utf8_length != 0))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::string text(utf8 == nullptr ? "" : utf8, utf8_length);
    std::vector<plainroot_ui_rich_text_run> runs;
    if (!text.empty()) {
      runs.emplace_back();
      runs.back().text = text;
    }
    widget->text.swap(text);
    widget->rich_text_runs.swap(runs);
    ++widget->rich_text_revision;
    const auto result = plainroot::ui::widgets::rebuild_rich_text_internal(
        widget, widget->preferred_text_width > 0.0F
            ? widget->preferred_text_width : 480.0F);
    if (result != PLAINROOT_UI_RESULT_OK) {
      widget->text.swap(text);
      widget->rich_text_runs.swap(runs);
      --widget->rich_text_revision;
      return result;
    }
    reset_selection(widget);
    plainroot::ui::widgets::mark_dirty(widget->owner);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" plainroot_ui_result_v1 plainroot_ui_rich_text_clear_v1(
    plainroot_ui_widget* widget) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_RICH_TEXT)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (!plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  widget->rich_text_runs.clear();
  widget->text.clear();
  ++widget->rich_text_revision;
  reset_selection(widget);
  const auto result = plainroot::ui::widgets::rebuild_rich_text_internal(
      widget, widget->preferred_text_width > 0.0F
          ? widget->preferred_text_width : 480.0F);
  if (result == PLAINROOT_UI_RESULT_OK)
    plainroot::ui::widgets::mark_dirty(widget->owner);
  return result;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_rich_text_get_selection_v1(
    const plainroot_ui_widget* widget, char* output, size_t capacity,
    size_t* required_length) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_RICH_TEXT ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget) ||
      required_length == nullptr || (capacity != 0 && output == nullptr))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const size_t begin = std::min(widget->cursor, widget->selection_anchor);
  const size_t end = std::max(widget->cursor, widget->selection_anchor);
  *required_length = end - begin;
  if (capacity < end - begin) return PLAINROOT_UI_RESULT_INSUFFICIENT_SPACE;
  if (end != begin) std::copy(widget->text.data() + begin,
                              widget->text.data() + end, output);
  return PLAINROOT_UI_RESULT_OK;
}
