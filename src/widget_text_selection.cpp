#include "accessibility_private.hpp"
#include "widget_text_area_internal.hpp"
#include "widget_text_field_internal.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <map>
#include <vector>

namespace plainroot::ui::widgets {
namespace {

struct GlyphCluster {
  float left = 0.0F;
  float right = 0.0F;
  bool initialized = false;
};

template <typename Visit>
void visit_layout_glyphs(plainroot_render_text_layout* layout, Visit visit) {
  if (layout == nullptr) return;
  const size_t count = plainroot_render_text_layout_glyph_count(layout);
  for (size_t index = 0; index < count; ++index) {
    plainroot_render_text_glyph_v1 glyph{};
    glyph.struct_size = sizeof(glyph);
    if (plainroot_render_text_layout_glyph_v1(layout, index, &glyph)) visit(glyph);
  }
}

std::map<size_t, GlyphCluster> collect_clusters(
    plainroot_render_text_layout* layout) {
  std::map<size_t, GlyphCluster> clusters;
  visit_layout_glyphs(layout, [&](const auto& glyph) {
    const float endpoint = glyph.x + glyph.advance_x;
    auto& cluster = clusters[glyph.cluster];
    const float left = std::min(glyph.x, endpoint);
    const float right = std::max(glyph.x, endpoint);
    if (!cluster.initialized) {
      cluster.left = left;
      cluster.right = right;
      cluster.initialized = true;
    } else {
      cluster.left = std::min(cluster.left, left);
      cluster.right = std::max(cluster.right, right);
    }
  });
  return clusters;
}

template <typename SourceOffset>
void append_editable_spans(
    std::vector<plainroot_ui_accessible_text_span_v1>& spans,
    const plainroot_ui_widget* widget, plainroot_render_text_layout* layout,
    size_t source_begin, size_t source_length, SourceOffset source_offset,
    float x, float top, float height, const plainroot_ui_rect_v1& clip) {
  const plainroot_ui_rect_v1 line{sizeof(line), clip.x, top, clip.width, height};
  if (source_length == 0 || !accessible_geometry(widget, line, &clip).showing) return;

  struct VisibleCluster {
    size_t end;
    float left;
    float right;
  };
  std::map<size_t, VisibleCluster> visible;
  visit_layout_glyphs(layout, [&](const auto& glyph) {
    const float origin = x + glyph.x;
    const float end = origin + glyph.advance_x;
    const float left = std::max(clip.x, std::min(origin, end));
    const float right = std::min(clip.x + clip.width, std::max(origin, end));
    if (right <= left) return;
    const auto start = source_offset(glyph.cluster);
    if (start >= source_length) return;
    auto [it, inserted] = visible.try_emplace(start, VisibleCluster{source_length, left, right});
    if (!inserted) {
      it->second.left = std::min(it->second.left, left);
      it->second.right = std::max(it->second.right, right);
    }
  });
  if (visible.empty()) return;

  // Find every visible cluster's next logical boundary, including offscreen
  // clusters that mark its end. Keep scratch storage proportional to the view.
  visit_layout_glyphs(layout, [&](const auto& glyph) {
    const auto start = source_offset(glyph.cluster);
    const auto next = visible.lower_bound(start);
    if (next != visible.begin()) {
      auto& previous = std::prev(next)->second;
      previous.end = std::min(previous.end, start);
    }
  });
  for (const auto& [start, cluster] : visible) {
    const plainroot_ui_rect_v1 rect{sizeof(rect), cluster.left, top,
                                  cluster.right - cluster.left, height};
    const auto geometry = accessible_geometry(widget, rect, &clip);
    if (geometry.showing) {
      spans.push_back({static_cast<uint32_t>(source_begin + start),
                       static_cast<uint32_t>(source_begin + cluster.end), geometry.visible});
    }
  }
}

}  // namespace

float text_layout_cursor_x_internal(plainroot_render_text_layout* layout,
                                    size_t byte_position, size_t text_length,
                                    uint32_t affinity) {
  if (layout == nullptr) return 0.0F;
  byte_position = std::min(byte_position, text_length);
  const size_t count = plainroot_render_text_layout_caret_stop_count_v1(layout);
  float nearest_x = 0.0F;
  size_t nearest_distance = std::numeric_limits<size_t>::max();
  for (size_t index = 0; index < count; ++index) {
    plainroot_render_text_caret_stop_v1 stop{};
    stop.struct_size = sizeof(stop);
    if (!plainroot_render_text_layout_caret_stop_v1(layout, index, &stop))
      continue;
    if (stop.utf8_offset == byte_position && stop.affinity == affinity)
      return stop.x;
    const size_t offset = std::min<size_t>(stop.utf8_offset, text_length);
    const size_t distance = offset > byte_position ? offset - byte_position
                                                   : byte_position - offset;
    if (distance < nearest_distance) {
      nearest_distance = distance;
      nearest_x = stop.x;
    }
  }
  return nearest_x;
}

bool text_layout_caret_from_x_internal(
    plainroot_render_text_layout* layout, size_t text_length, float x,
    plainroot_render_text_caret_stop_v1* stop) {
  if (layout == nullptr || stop == nullptr) return false;
  stop->struct_size = sizeof(*stop);
  if (!plainroot_render_text_layout_hit_test_v1(layout, x, stop)) return false;
  stop->utf8_offset = static_cast<uint32_t>(
      std::min<size_t>(stop->utf8_offset, text_length));
  return true;
}

bool ensure_text_line_caret_map_internal(plainroot_ui_text_line* line) {
  if (line == nullptr || line->layout == nullptr) return false;
  if (line->caret_map_ready) return !line->visual_caret_stops.empty();
  try {
    const size_t count =
        plainroot_render_text_layout_caret_stop_count_v1(line->layout);
    if (count == 0) return false;
    std::vector<plainroot_render_text_caret_stop_v1> visual;
    std::vector<size_t> logical_indices;
    visual.reserve(count);
    logical_indices.reserve(count);
    for (size_t index = 0; index < count; ++index) {
      plainroot_render_text_caret_stop_v1 stop{};
      stop.struct_size = sizeof(stop);
      if (!plainroot_render_text_layout_caret_stop_v1(line->layout, index,
                                                       &stop) ||
          stop.utf8_offset > text_line_display_length_internal(*line))
        return false;
      if (!text_line_display_boundary_internal(*line, stop.utf8_offset))
        continue;
      stop.utf8_offset = static_cast<uint32_t>(
          std::min(text_line_display_to_source_internal(
                       *line, stop.utf8_offset),
                   line->length));
      logical_indices.push_back(visual.size());
      visual.push_back(stop);
    }
    if (visual.empty()) return false;
    std::sort(logical_indices.begin(), logical_indices.end(),
              [&visual](size_t left, size_t right) {
                const auto& a = visual[left];
                const auto& b = visual[right];
                if (a.utf8_offset != b.utf8_offset)
                  return a.utf8_offset < b.utf8_offset;
                if (a.affinity != b.affinity)
                  return a.affinity < b.affinity;
                return a.x < b.x;
              });
    line->visual_caret_stops = std::move(visual);
    line->logical_caret_stop_indices = std::move(logical_indices);
    line->caret_map_ready = true;
    return true;
  } catch (...) {
    return false;
  }
}

bool text_line_caret_stop_internal(
    plainroot_ui_text_line* line, size_t byte_offset, uint32_t affinity,
    plainroot_render_text_caret_stop_v1* stop) {
  if (stop == nullptr || !ensure_text_line_caret_map_internal(line))
    return false;
  byte_offset = std::min(byte_offset, line->length);
  const auto& indices = line->logical_caret_stop_indices;
  const auto& visual = line->visual_caret_stops;
  auto lower = std::lower_bound(
      indices.begin(), indices.end(), std::pair{byte_offset, affinity},
      [&visual](size_t index, const auto& key) {
        const auto& candidate = visual[index];
        return std::pair<size_t, uint32_t>{candidate.utf8_offset,
                                           candidate.affinity} < key;
      });
  if (lower != indices.end()) {
    const auto& candidate = visual[*lower];
    if (candidate.utf8_offset == byte_offset &&
        candidate.affinity == affinity) {
      *stop = candidate;
      return true;
    }
  }

  auto by_offset = std::lower_bound(
      indices.begin(), indices.end(), byte_offset,
      [&visual](size_t index, size_t offset) {
        return visual[index].utf8_offset < offset;
      });
  if (by_offset == indices.end()) {
    *stop = visual[indices.back()];
    return true;
  }
  if (visual[*by_offset].utf8_offset == byte_offset) {
    *stop = visual[*by_offset];
    return true;
  }
  if (by_offset == indices.begin()) {
    *stop = visual[*by_offset];
    return true;
  }
  const size_t previous = *(by_offset - 1);
  const size_t next = *by_offset;
  const size_t previous_distance = byte_offset - visual[previous].utf8_offset;
  const size_t next_distance = visual[next].utf8_offset - byte_offset;
  *stop = visual[next_distance < previous_distance ? next : previous];
  return true;
}

std::vector<std::pair<float, float>> text_layout_selection_spans_internal(
    plainroot_render_text_layout* layout, size_t text_length, size_t begin,
    size_t end) {
  std::vector<std::pair<float, float>> spans;
  if (layout == nullptr || begin >= end) return spans;
  begin = std::min(begin, text_length);
  end = std::min(end, text_length);
  if (begin >= end) return spans;
  const auto clusters = collect_clusters(layout);
  for (auto iterator = clusters.begin(); iterator != clusters.end(); ++iterator) {
    const size_t cluster_begin = std::min(static_cast<size_t>(iterator->first),
                                          text_length);
    const auto next = std::next(iterator);
    const size_t cluster_end = next == clusters.end()
        ? text_length
        : std::min(static_cast<size_t>(next->first), text_length);
    if (cluster_begin >= end || cluster_end <= begin) continue;
    const float left = iterator->second.left;
    const float right = iterator->second.right;
    if (right > left) spans.emplace_back(left, right);
  }
  std::sort(spans.begin(), spans.end());
  std::vector<std::pair<float, float>> merged;
  for (const auto& span : spans) {
    if (merged.empty() || span.first > merged.back().second + 0.5F)
      merged.push_back(span);
    else
      merged.back().second = std::max(merged.back().second, span.second);
  }
  return merged;
}

std::vector<plainroot_ui_accessible_text_span_v1>
editable_text_accessible_spans_internal(const plainroot_ui_widget* widget) {
  std::vector<plainroot_ui_accessible_text_span_v1> spans;
  if (!widget->owner->laid_out || widget->text.empty() ||
      !accessible_widget_geometry(widget).showing)
    return spans;

  if (widget->role == PLAINROOT_UI_WIDGET_TEXT_FIELD) {
    if (widget->field_mode == 2) return spans;
    const auto view = text_field_view_internal(widget);
    append_editable_spans(spans, widget, view.layout, 0, widget->text.size(),
        [](size_t offset) { return offset; }, view.origin_x, view.text_top,
        view.metrics.ascent + view.metrics.descent, view.viewport);
    return spans;
  }

  if (widget->text_lines.empty()) return spans;
  const auto view = text_area_view_internal(widget);
  for (size_t index = view.first_line; index < view.last_line; ++index) {
    const auto& line = widget->text_lines[index];
    const float top = view.text_clip.y +
        static_cast<float>(index - view.first_line) * view.line_height;
    append_editable_spans(spans, widget, line.layout, line.start, line.length,
        [&line](size_t offset) { return text_line_display_to_source_internal(line, offset); },
        view.line_x(line.metrics.advance_x), top,
        line.metrics.ascent + line.metrics.descent, view.text_clip);
  }
  return spans;
}

std::vector<plainroot_ui_accessible_text_span_v1>
rich_text_accessible_spans_internal(const plainroot_ui_widget *widget) {
  std::vector<plainroot_ui_accessible_text_span_v1> spans;
  if (!widget->owner->laid_out || !widget->paragraph_layout ||
      !accessible_widget_geometry(widget).showing)
    return spans;

  for (size_t index = 0; index < widget->paragraph_metrics.fragment_count; ++index) {
    plainroot_render_text_paragraph_fragment_v1 fragment{};
    fragment.struct_size = sizeof(fragment);
    if (!plainroot_render_text_paragraph_layout_fragment_v1(
            widget->paragraph_layout, index, &fragment) ||
        !fragment.layout || fragment.run_index >= widget->rich_text_runs.size())
      continue;
    plainroot_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    if (!plainroot_render_text_layout_metrics_v1(fragment.layout, &metrics))
      continue;
    const float x = widget->bounds.x + fragment.x;
    const float top = widget->bounds.y + fragment.baseline - metrics.ascent;
    const float height = metrics.ascent + metrics.descent;
    const plainroot_ui_rect_v1 line{sizeof(line), x, top, metrics.advance_x, height};
    if (!accessible_geometry(widget, line).showing) continue;

    const auto source_begin = widget->rich_text_runs[fragment.run_index].text_offset +
                              fragment.source_offset;
    const auto limit = std::numeric_limits<uint32_t>::max();
    if (source_begin > limit || fragment.source_length > limit - source_begin)
      continue;
    const auto clusters = collect_clusters(fragment.layout);
    for (auto cluster = clusters.begin(); cluster != clusters.end(); ++cluster) {
      const auto next = std::next(cluster);
      const auto end = next == clusters.end() ? fragment.source_length : next->first;
      const auto &extent = cluster->second;
      if (cluster->first >= end || end > fragment.source_length || extent.left >= extent.right)
        continue;
      const plainroot_ui_rect_v1 rect{sizeof(rect), x + extent.left, top,
                                    extent.right - extent.left, height};
      const auto geometry = accessible_geometry(widget, rect);
      if (geometry.showing) {
        spans.push_back({static_cast<uint32_t>(source_begin + cluster->first),
                         static_cast<uint32_t>(source_begin + end), geometry.visible});
      }
    }
  }
  // Paragraph fragments are returned in visual order. AT-SPI ranges use UTF-8 order.
  std::ranges::sort(spans, {}, &plainroot_ui_accessible_text_span_v1::start_byte);
  return spans;
}

}  // namespace plainroot::ui::widgets
