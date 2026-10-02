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
  if (widget->role != LATTICE_UI_WIDGET_CONTAINER) {
    const float text_height = widget->text_metrics.ascent +
                              widget->text_metrics.descent;
    if (widget->role == LATTICE_UI_WIDGET_BUTTON) {
      const float pad = widget->owner->theme.spacing;
      return {widget->text_metrics.advance_x + 2.0F * pad,
              text_height + 2.0F * pad};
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
  if (widget->role != LATTICE_UI_WIDGET_CONTAINER || widget->children.empty())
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
    for (const auto& [widget, rect] : staged) widget->bounds = rect;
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
