#include "widgets_internal.hpp"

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
  int direction = 1;
  bool initialized = false;
};

std::map<size_t, GlyphCluster> collect_clusters(
    plainroot_render_text_layout* layout) {
  std::map<size_t, GlyphCluster> clusters;
  if (layout == nullptr) return clusters;
  const size_t count = plainroot_render_text_layout_glyph_count(layout);
  for (size_t index = 0; index < count; ++index) {
    plainroot_render_text_glyph_v1 glyph{};
    glyph.struct_size = sizeof(glyph);
    if (!plainroot_render_text_layout_glyph_v1(layout, index, &glyph)) continue;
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
    if (std::abs(glyph.advance_x) > 0.001F)
      cluster.direction = glyph.advance_x < 0.0F ? -1 : 1;
  }
  return clusters;
}

float before_edge(const GlyphCluster& cluster) {
  return cluster.direction < 0 ? cluster.right : cluster.left;
}

float after_edge(const GlyphCluster& cluster) {
  return cluster.direction < 0 ? cluster.left : cluster.right;
}

}  // namespace

float text_layout_cursor_x_internal(plainroot_render_text_layout* layout,
                                    size_t byte_position, size_t text_length,
                                    uint32_t direction) {
  (void)direction;
  const auto clusters = collect_clusters(layout);
  if (clusters.empty()) return 0.0F;
  byte_position = std::min(byte_position, text_length);
  for (const auto& [start, cluster] : clusters) {
    if (start == byte_position) return before_edge(cluster);
    if (start > byte_position) return before_edge(cluster);
  }
  return after_edge(clusters.rbegin()->second);
}

size_t text_layout_cursor_from_x_internal(
    plainroot_render_text_layout* layout, size_t text_length, float x,
    uint32_t direction) {
  const auto clusters = collect_clusters(layout);
  if (clusters.empty()) return direction == PLAINROOT_UI_TEXT_RTL
      ? text_length : 0;
  float nearest = std::numeric_limits<float>::max();
  size_t result = 0;
  for (auto iterator = clusters.begin(); iterator != clusters.end(); ++iterator) {
    const size_t start = std::min(static_cast<size_t>(iterator->first), text_length);
    const auto next = std::next(iterator);
    const size_t end = next == clusters.end()
        ? text_length
        : std::min(static_cast<size_t>(next->first), text_length);
    const auto& cluster = iterator->second;
    const float before = before_edge(cluster);
    const float after = after_edge(cluster);
    const float before_distance = std::abs(x - before);
    const float after_distance = std::abs(x - after);
    if (before_distance < nearest) {
      nearest = before_distance;
      result = start;
    }
    if (after_distance < nearest) {
      nearest = after_distance;
      result = end;
    }
  }
  return std::min(result, text_length);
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

}  // namespace plainroot::ui::widgets
