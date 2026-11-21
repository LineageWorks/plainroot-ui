#include "widgets_internal.hpp"

#include <algorithm>
#include <vector>

namespace plainroot::ui::widgets {

bool overflow_tooltip_needed(const plainroot_ui_widget* widget) {
  return widget != nullptr && widget->overflow_tooltip &&
         widget->owner->overflow_tooltip_callback != nullptr &&
         widget->bounds.width > 0.0F &&
         widget->text_metrics.advance_x > widget->bounds.width;
}

plainroot_ui_result_v1 update_label_ellipsis_internal(
    plainroot_ui_widget* widget, float available_width) {
  if (widget == nullptr ||
      (widget->role != PLAINROOT_UI_WIDGET_LABEL &&
       widget->role != PLAINROOT_UI_WIDGET_TAB &&
       widget->role != PLAINROOT_UI_WIDGET_DROPDOWN))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const uint32_t text_direction = text_direction_internal(widget);
  if (widget->text_layout_direction != text_direction) {
    const auto result = set_widget_text_internal(widget, widget->text);
    if (result != PLAINROOT_UI_RESULT_OK) return result;
  }
  if (widget->ellipsis_source_layout == widget->text_layout &&
      widget->ellipsis_width == available_width)
    return PLAINROOT_UI_RESULT_OK;

  plainroot_render_text_layout_destroy(widget->ellipsis_layout);
  widget->ellipsis_layout = nullptr;
  widget->ellipsis_source_layout = widget->text_layout;
  widget->ellipsis_width = available_width;
  if (widget->overflow_tooltip) {
    widget->owner->tooltip_refresh_pending = true;
    widget->owner->has_active_animations = true;
  }
  if (widget->text_layout == nullptr || widget->text.empty() ||
      available_width <= 0.0F ||
      widget->text_metrics.advance_x <= available_width)
    return PLAINROOT_UI_RESULT_OK;

  std::vector<uint32_t> cluster_starts{0};
  const size_t glyph_count =
      plainroot_render_text_layout_glyph_count(widget->text_layout);
  cluster_starts.reserve(glyph_count + 1);
  for (size_t index = 0; index < glyph_count; ++index) {
    plainroot_render_text_glyph_v1 glyph{};
    glyph.struct_size = sizeof(glyph);
    if (!plainroot_render_text_layout_glyph_v1(widget->text_layout, index,
                                               &glyph))
      return PLAINROOT_UI_RESULT_RENDER_ERROR;
    if (glyph.cluster < widget->text.size())
      cluster_starts.push_back(glyph.cluster);
  }
  std::sort(cluster_starts.begin(), cluster_starts.end());
  cluster_starts.erase(
      std::unique(cluster_starts.begin(), cluster_starts.end()),
      cluster_starts.end());

  constexpr char ellipsis[] = "\xe2\x80\xa6";
  size_t low = 0;
  size_t high = cluster_starts.size();
  plainroot_render_text_layout* best_layout = nullptr;
  plainroot_render_text_metrics_v1 best_metrics{};
  while (low < high) {
    const size_t middle = low + (high - low) / 2;
    std::string candidate = widget->text.substr(0, cluster_starts[middle]);
    candidate += ellipsis;
    plainroot_render_text_layout* layout = nullptr;
    plainroot_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    const auto result = make_text_layout(widget->owner, candidate,
                                        widget->owner->text_context, &layout,
                                        &metrics, text_direction,
                                        effective_label_text_scale_internal(widget),
                                        effective_label_font_weight_internal(widget),
                                        effective_label_letter_spacing_internal(widget),
                                        effective_label_line_height_internal(widget));
    if (result != PLAINROOT_UI_RESULT_OK) {
      plainroot_render_text_layout_destroy(best_layout);
      return result;
    }
    if (metrics.advance_x <= available_width) {
      plainroot_render_text_layout_destroy(best_layout);
      best_layout = layout;
      best_metrics = metrics;
      low = middle + 1;
    } else {
      plainroot_render_text_layout_destroy(layout);
      high = middle;
    }
  }
  widget->ellipsis_layout = best_layout;
  widget->ellipsis_metrics = best_metrics;
  return PLAINROOT_UI_RESULT_OK;
}

} // namespace plainroot::ui::widgets

extern "C" plainroot_ui_result_v1 plainroot_ui_label_set_overflow_tooltip_v1(
    plainroot_ui_widget* label, uint32_t enabled) {
  if (label == nullptr || label->role != PLAINROOT_UI_WIDGET_LABEL || enabled > 1)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  label->overflow_tooltip = enabled != 0;
  label->owner->tooltip_refresh_pending = true;
  label->owner->has_active_animations = true;
  plainroot::ui::widgets::mark_dirty(label->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_label_get_overflow_tooltip_needed_v1(
    const plainroot_ui_widget* label, uint32_t* needed) {
  if (label == nullptr || label->role != PLAINROOT_UI_WIDGET_LABEL ||
      needed == nullptr ||
      !plainroot::ui::widgets::owns_widget(label->owner, label))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *needed = plainroot::ui::widgets::overflow_tooltip_needed(label);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_context_set_overflow_tooltip_callback_v1(
    plainroot_ui_context* context, plainroot_ui_overflow_tooltip_fn callback,
    void* user_data) {
  if (context == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  context->overflow_tooltip_callback = callback;
  context->overflow_tooltip_data = user_data;
  context->tooltip_refresh_pending = true;
  context->has_active_animations = true;
  plainroot::ui::widgets::mark_dirty(context);
  return PLAINROOT_UI_RESULT_OK;
}
