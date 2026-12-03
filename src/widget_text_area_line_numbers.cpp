#include "widget_text_area_internal.hpp"
#include "widgets_internal.hpp"

#include <algorithm>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace plainroot::ui::widgets {
namespace {

uint32_t decimal_digits(size_t value) noexcept {
  uint32_t digits = 1;
  while (value >= 10) {
    value /= 10;
    ++digits;
  }
  return digits;
}

}  // namespace

void reset_text_area_line_number_layouts_internal(
    plainroot_ui_widget* widget) noexcept {
  if (widget == nullptr) return;
  for (const auto& line : widget->line_number_layouts)
    plainroot_render_text_layout_destroy(line.layout);
  widget->line_number_layouts.clear();
  plainroot_render_text_layout_destroy(widget->line_number_measure_layout);
  widget->line_number_measure_layout = nullptr;
  widget->line_number_measure_metrics = {};
  widget->line_number_measure_digits = 0;
}

plainroot_ui_result_v1 ensure_text_area_line_number_layouts_internal(
    plainroot_ui_widget* widget) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_TEXT_AREA)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (!widget->text_area_line_numbers) {
    reset_text_area_line_number_layouts_internal(widget);
    return PLAINROOT_UI_RESULT_OK;
  }
  if (widget->text_lines.empty()) return PLAINROOT_UI_RESULT_OK;

  try {
    const auto digit_count = decimal_digits(widget->text_lines.back().logical_number);
    if (widget->line_number_measure_layout == nullptr ||
        widget->line_number_measure_digits != digit_count) {
      plainroot_render_text_layout* layout = nullptr;
      plainroot_render_text_metrics_v1 metrics{};
      metrics.struct_size = sizeof(metrics);
      const std::string sample(digit_count, '8');
      const auto result = make_text_layout(
          widget->owner, sample, widget->owner->text_context, &layout, &metrics,
          PLAINROOT_UI_TEXT_LTR);
      if (result != PLAINROOT_UI_RESULT_OK) return result;
      plainroot_render_text_layout_destroy(widget->line_number_measure_layout);
      widget->line_number_measure_layout = layout;
      widget->line_number_measure_metrics = metrics;
      widget->line_number_measure_digits = digit_count;
    }

    const size_t first = std::min(widget->first_visible_line,
                                  widget->text_lines.size() - 1);
    const size_t count = std::min<size_t>(
        text_area_visible_rows_internal(widget),
        widget->text_lines.size() - first);
    bool cache_matches = widget->line_number_layouts.size() == count;
    for (size_t row = 0; cache_matches && row < count; ++row)
      cache_matches = widget->line_number_layouts[row].line_index == first + row;
    if (cache_matches) return PLAINROOT_UI_RESULT_OK;

    std::vector<plainroot_ui_line_number_layout> layouts;
    layouts.reserve(count);
    for (size_t row = 0; row < count; ++row) {
      plainroot_ui_line_number_layout line{};
      line.line_index = first + row;
      line.metrics.struct_size = sizeof(line.metrics);
      const auto& visual_line = widget->text_lines[line.line_index];
      if (visual_line.continuation) {
        layouts.push_back(line);
        continue;
      }
      const std::string text = std::to_string(visual_line.logical_number);
      const auto result = make_text_layout(
          widget->owner, text, widget->owner->text_context, &line.layout,
          &line.metrics, PLAINROOT_UI_TEXT_LTR);
      if (result != PLAINROOT_UI_RESULT_OK) {
        for (const auto& cached : layouts)
          plainroot_render_text_layout_destroy(cached.layout);
        return result;
      }
      layouts.push_back(std::move(line));
    }
    for (const auto& line : widget->line_number_layouts)
      plainroot_render_text_layout_destroy(line.layout);
    widget->line_number_layouts = std::move(layouts);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

float text_area_line_number_gutter_width_internal(
    const plainroot_ui_widget* widget) noexcept {
  if (widget == nullptr || !widget->text_area_line_numbers ||
      widget->text_lines.empty())
    return 0.0F;
  const auto digits = decimal_digits(widget->text_lines.back().logical_number);
  float number_width = 0.0F;
  if (widget->line_number_measure_layout != nullptr &&
      widget->line_number_measure_digits == digits) {
    number_width = widget->line_number_measure_metrics.advance_x;
  } else {
    const auto& first = widget->text_lines.front();
    const float line_height = std::max(
        1.0F, first.metrics.ascent + first.metrics.descent +
                  first.metrics.line_gap);
    number_width = static_cast<float>(digits) * line_height * 0.62F;
  }
  const float padding = spacing_token_internal(widget->owner,
                                                PLAINROOT_UI_SPACE_2);
  return number_width + 2.0F * padding + 1.0F;
}

const plainroot_ui_line_number_layout*
text_area_line_number_layout_internal(const plainroot_ui_widget* widget,
                                      size_t line_index) noexcept {
  if (widget == nullptr || widget->line_number_layouts.empty()) return nullptr;
  const auto& first = widget->line_number_layouts.front();
  if (line_index < first.line_index) return nullptr;
  const size_t offset = line_index - first.line_index;
  if (offset >= widget->line_number_layouts.size()) return nullptr;
  const auto& line = widget->line_number_layouts[offset];
  return line.line_index == line_index ? &line : nullptr;
}

}  // namespace plainroot::ui::widgets
