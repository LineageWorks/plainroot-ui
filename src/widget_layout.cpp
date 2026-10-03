#include "widgets_internal.hpp"

#include "geometry.hpp"

#include <algorithm>
#include <cmath>
#include <new>
#include <stdexcept>
#include <utility>

namespace {

struct NaturalSize {
  float width = 0.0F;
  float height = 0.0F;
};

NaturalSize natural_size(const lattice_ui_widget* widget) {
  if (widget->role == LATTICE_UI_WIDGET_IMAGE)
    return {widget->preferred_image_width, widget->preferred_image_height};
  if (widget->role == LATTICE_UI_WIDGET_SCROLL_AREA)
    return {widget->preferred_viewport_width > 0.0F
                ? widget->preferred_viewport_width : 320.0F,
            widget->preferred_viewport_height > 0.0F
                ? widget->preferred_viewport_height : 240.0F};
  if (!lattice::ui::widgets::is_container(widget)) {
    const float text_height = widget->text_metrics.ascent +
                              widget->text_metrics.descent;
    if (widget->role == LATTICE_UI_WIDGET_BUTTON ||
        widget->role == LATTICE_UI_WIDGET_TEXT_FIELD) {
      const float pad = widget->owner->theme.spacing;
      const float text_width =
          widget->role == LATTICE_UI_WIDGET_TEXT_FIELD
              ? std::max(widget->text_metrics.advance_x,
                         widget->placeholder_metrics.advance_x)
              : widget->text_metrics.advance_x;
      const float minimum_width =
          widget->role == LATTICE_UI_WIDGET_TEXT_FIELD ? 180.0F : 0.0F;
      return {std::max(minimum_width, text_width + 2.0F * pad),
              text_height + 2.0F * pad};
    }
    if (widget->role == LATTICE_UI_WIDGET_TEXT_AREA) {
      float width = std::max(180.0F,
          widget->placeholder_metrics.advance_x + 2.0F *
              widget->owner->theme.spacing);
      float height = 0.0F;
      for (const auto& line : widget->text_lines) {
        width = std::max(width, line.metrics.advance_x +
                                    2.0F * widget->owner->theme.spacing);
        height = std::max(height, line.metrics.ascent + line.metrics.descent +
                                      line.metrics.line_gap);
      }
      const float pad = widget->owner->theme.spacing * 1.2F;
      return {width, height * widget->visible_lines + 2.0F * pad};
    }
    if (widget->role == LATTICE_UI_WIDGET_SWITCH) {
      const float height = std::max(18.0F, text_height);
      return {34.0F + widget->owner->theme.spacing * 0.6F +
                  widget->text_metrics.advance_x,
              height};
    }
    if (widget->role == LATTICE_UI_WIDGET_LIST_BOX_OPTION) {
      const float pad = widget->owner->theme.spacing * 0.6F;
      return {widget->text_metrics.advance_x + 2.0F * pad,
              text_height + 2.0F * pad};
    }
    if (widget->role == LATTICE_UI_WIDGET_SLIDER) {
      const float width = std::max(180.0F, widget->text_metrics.advance_x);
      return {width, text_height + widget->owner->theme.spacing + 16.0F};
    }
    if (widget->role == LATTICE_UI_WIDGET_NUMBER_STEPPER) {
      const float side = 26.0F;
      return {side * 2.0F + widget->owner->theme.spacing * 2.0F +
                  widget->range_display_metrics.advance_x +
                  widget->text_metrics.advance_x,
              text_height + widget->owner->theme.spacing + side};
    }
    if (widget->role == LATTICE_UI_WIDGET_CHECKBOX ||
        widget->role == LATTICE_UI_WIDGET_RADIO_BUTTON) {
      const float side = std::max(12.0F, widget->owner->theme.control_radius * 3.0F);
      return {side + widget->owner->theme.spacing * 0.6F +
                  widget->text_metrics.advance_x,
              std::max(side, text_height)};
    }
    return {widget->text_metrics.advance_x, text_height};
  }

  const bool horizontal = widget->axis == LATTICE_UI_AXIS_HORIZONTAL;
  double main = 0.0;
  double cross = 0.0;
  for (const auto* child : widget->children) {
    const auto child_size = natural_size(child);
    const double child_main = horizontal ? child_size.width : child_size.height;
    const double child_cross = horizontal ? child_size.height : child_size.width;
    main += child_main;
    cross = std::max(cross, child_cross);
  }
  if (widget->children.size() > 1)
    main += static_cast<double>(widget->spacing) *
            static_cast<double>(widget->children.size() - 1);
  if (widget->role == LATTICE_UI_WIDGET_FORM_FIELD &&
      widget->form_error_layout != nullptr) {
    const double error_height = widget->form_error_metrics.ascent +
        widget->form_error_metrics.descent + widget->spacing;
    main += error_height;
    cross = std::max(cross,
        static_cast<double>(widget->form_error_metrics.advance_x));
  }
  if (!std::isfinite(main) || !std::isfinite(cross) ||
      main > 1.0e7 || cross > 1.0e7)
    throw std::overflow_error("widget natural size overflow");
  return horizontal ? NaturalSize{static_cast<float>(main),
                                   static_cast<float>(cross)}
                    : NaturalSize{static_cast<float>(cross),
                                  static_cast<float>(main)};
}

void stage_layout(lattice_ui_widget* widget, const lattice_ui_rect_v1& bounds,
                  std::vector<std::pair<lattice_ui_widget*, lattice_ui_rect_v1>>&
                      staged) {
  staged.emplace_back(widget, bounds);
  if (widget->role == LATTICE_UI_WIDGET_SCROLL_AREA) {
    if (widget->children.empty()) {
      widget->content_bounds = bounds;
      return;
    }
    const NaturalSize size = natural_size(widget->children.front());
    const float content_width = std::max(bounds.width, size.width);
    const float content_height = std::max(bounds.height, size.height);
    widget->content_bounds = bounds;
    widget->content_bounds.width = content_width;
    widget->content_bounds.height = content_height;
    widget->scroll_x = std::clamp(
        widget->scroll_x, 0.0F, content_width - bounds.width);
    widget->scroll_y = std::clamp(
        widget->scroll_y, 0.0F, content_height - bounds.height);
    lattice_ui_rect_v1 content{};
    content.struct_size = sizeof(content);
    content.x = bounds.x - widget->scroll_x;
    content.y = bounds.y - widget->scroll_y;
    content.width = content_width;
    content.height = content_height;
    stage_layout(widget->children.front(), content, staged);
    return;
  }
  if (!lattice::ui::widgets::is_container(widget) || widget->children.empty())
    return;

  const bool horizontal = widget->axis == LATTICE_UI_AXIS_HORIZONTAL;
  std::vector<lattice_ui_linear_item_v1> items(widget->children.size());
  std::vector<lattice_ui_rect_v1> outputs(widget->children.size());
  for (size_t index = 0; index < widget->children.size(); ++index) {
    const auto size = natural_size(widget->children[index]);
    items[index].struct_size = sizeof(items[index]);
    items[index].minimum_size = 0.0F;
    items[index].preferred_size = horizontal ? size.width : size.height;
    items[index].flex_weight = widget->children[index]->flex_weight;
    outputs[index].struct_size = sizeof(outputs[index]);
  }
  const auto result = lattice_ui_layout_linear_v1(
      widget->axis, widget->spacing, &bounds, items.data(), items.size(),
      outputs.data());
  if (result != LATTICE_UI_RESULT_OK)
    throw result;
  for (size_t index = 0; index < widget->children.size(); ++index)
    stage_layout(widget->children[index], outputs[index], staged);
}

}  // namespace

extern "C" lattice_ui_result_v1 lattice_ui_context_layout_v1(
    lattice_ui_context* context, const lattice_ui_rect_v1* bounds) {
  if (context == nullptr || !lattice::ui::internal::valid_rect(bounds) ||
      context->root == nullptr)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::vector<std::pair<lattice_ui_widget*, lattice_ui_rect_v1>> staged;
    staged.reserve(context->widgets.size());
    stage_layout(context->root, *bounds, staged);
    lattice_ui_rect_v1 modal_panel{};
    if (context->modal_root != nullptr) {
      const float margin = std::min(context->theme.spacing, 16.0F);
      const float padding = context->theme.spacing * 2.0F;
      const float available_width = std::max(0.0F, bounds->width - 2.0F * margin);
      const float available_height = std::max(0.0F, bounds->height - 2.0F * margin);
      const NaturalSize preferred = natural_size(context->modal_root);
      const float wanted_width = context->modal_options.width > 0.0F
          ? context->modal_options.width
          : preferred.width + 2.0F * padding;
      const float wanted_height = context->modal_options.height > 0.0F
          ? context->modal_options.height
          : preferred.height + 2.0F * padding;
      modal_panel.struct_size = sizeof(modal_panel);
      modal_panel.width = std::min(wanted_width, available_width);
      modal_panel.height = std::min(wanted_height, available_height);
      modal_panel.x = bounds->x + (bounds->width - modal_panel.width) * 0.5F;
      modal_panel.y = bounds->y + (bounds->height - modal_panel.height) * 0.5F;
      lattice_ui_rect_v1 modal_content{};
      modal_content.struct_size = sizeof(modal_content);
      const float inset_x = std::min(padding, modal_panel.width * 0.5F);
      const float inset_y = std::min(padding, modal_panel.height * 0.5F);
      modal_content.x = modal_panel.x + inset_x;
      modal_content.y = modal_panel.y + inset_y;
      modal_content.width = std::max(0.0F, modal_panel.width - 2.0F * inset_x);
      modal_content.height = std::max(0.0F, modal_panel.height - 2.0F * inset_y);
      stage_layout(context->modal_root, modal_content, staged);
    }
    for (const auto& [widget, rect] : staged) widget->bounds = rect;
    context->modal_panel_bounds = modal_panel;
    context->laid_out = true;
    return LATTICE_UI_RESULT_OK;
  } catch (lattice_ui_result_v1 result) {
    return result;
  } catch (const std::bad_alloc&) {
    return LATTICE_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  }
}
