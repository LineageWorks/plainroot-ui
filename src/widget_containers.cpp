#include "widgets_internal.hpp"

#include <algorithm>
#include <cmath>

namespace {

bool valid_alignment(uint32_t alignment) {
  return alignment >= LATTICE_UI_ALIGN_START &&
         alignment <= LATTICE_UI_ALIGN_STRETCH;
}

bool valid_extent(float extent) {
  return std::isfinite(extent) && extent >= 0.0F && extent <= 1.0e7F;
}

lattice_ui_widget* create_layout(lattice_ui_context* context, uint32_t role,
                                 float flex_weight) {
  return lattice::ui::widgets::create_widget_internal(
      context, role, flex_weight);
}

}  // namespace

extern "C" lattice_ui_widget* lattice_ui_padding_create_v1(
    lattice_ui_context* context, float left, float top, float right,
    float bottom, float flex_weight) {
  if (!valid_extent(left) || !valid_extent(top) || !valid_extent(right) ||
      !valid_extent(bottom))
    return nullptr;
  auto* widget = create_layout(context, LATTICE_UI_WIDGET_PADDING, flex_weight);
  if (widget != nullptr) {
    widget->padding_left = left;
    widget->padding_top = top;
    widget->padding_right = right;
    widget->padding_bottom = bottom;
  }
  return widget;
}

extern "C" lattice_ui_widget* lattice_ui_alignment_create_v1(
    lattice_ui_context* context, uint32_t horizontal, uint32_t vertical,
    float flex_weight) {
  if (!valid_alignment(horizontal) || !valid_alignment(vertical)) return nullptr;
  auto* widget = create_layout(context, LATTICE_UI_WIDGET_ALIGNMENT,
                               flex_weight);
  if (widget != nullptr) {
    widget->horizontal_alignment = horizontal;
    widget->vertical_alignment = vertical;
  }
  return widget;
}

extern "C" lattice_ui_widget* lattice_ui_grid_create_v1(
    lattice_ui_context* context, uint32_t columns, float column_spacing,
    float row_spacing, float flex_weight) {
  if (columns == 0 || columns > 256 || !valid_extent(column_spacing) ||
      !valid_extent(row_spacing))
    return nullptr;
  auto* widget = create_layout(context, LATTICE_UI_WIDGET_GRID, flex_weight);
  if (widget != nullptr) {
    widget->grid_columns = columns;
    widget->column_spacing = column_spacing;
    widget->row_spacing = row_spacing;
  }
  return widget;
}

extern "C" lattice_ui_widget* lattice_ui_overlay_create_v1(
    lattice_ui_context* context, float flex_weight) {
  return create_layout(context, LATTICE_UI_WIDGET_OVERLAY, flex_weight);
}

extern "C" lattice_ui_widget* lattice_ui_wrap_create_v1(
    lattice_ui_context* context, float column_spacing, float row_spacing,
    float flex_weight) {
  if (!valid_extent(column_spacing) || !valid_extent(row_spacing))
    return nullptr;
  auto* widget = create_layout(context, LATTICE_UI_WIDGET_WRAP, flex_weight);
  if (widget != nullptr) {
    widget->column_spacing = column_spacing;
    widget->row_spacing = row_spacing;
  }
  return widget;
}

extern "C" lattice_ui_widget* lattice_ui_split_pane_create_v1(
    lattice_ui_context* context, uint32_t axis, float ratio,
    float first_minimum, float second_minimum, float divider_size,
    float flex_weight) {
  if ((axis != LATTICE_UI_AXIS_HORIZONTAL &&
       axis != LATTICE_UI_AXIS_VERTICAL) ||
      !std::isfinite(ratio) || ratio < 0.0F || ratio > 1.0F ||
      !valid_extent(first_minimum) || !valid_extent(second_minimum) ||
      !valid_extent(divider_size) || divider_size <= 0.0F)
    return nullptr;
  auto* widget = create_layout(context, LATTICE_UI_WIDGET_SPLIT_PANE,
                               flex_weight);
  if (widget != nullptr) {
    widget->axis = axis;
    widget->split_ratio = ratio;
    widget->split_first_minimum = first_minimum;
    widget->split_second_minimum = second_minimum;
    widget->split_divider_size = divider_size;
  }
  return widget;
}

extern "C" lattice_ui_result_v1 lattice_ui_split_pane_get_ratio_v1(
    const lattice_ui_widget* split_pane, float* ratio) {
  if (split_pane == nullptr || ratio == nullptr ||
      split_pane->role != LATTICE_UI_WIDGET_SPLIT_PANE ||
      !lattice::ui::widgets::owns_widget(split_pane->owner, split_pane))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *ratio = split_pane->split_ratio;
  return LATTICE_UI_RESULT_OK;
}

extern "C" lattice_ui_result_v1 lattice_ui_split_pane_set_ratio_v1(
    lattice_ui_widget* split_pane, float ratio) {
  if (split_pane == nullptr ||
      split_pane->role != LATTICE_UI_WIDGET_SPLIT_PANE ||
      !lattice::ui::widgets::owns_widget(split_pane->owner, split_pane) ||
      !std::isfinite(ratio))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  const float next = std::clamp(ratio, 0.0F, 1.0F);
  if (next != split_pane->split_ratio) {
    split_pane->split_ratio = next;
    lattice::ui::widgets::mark_dirty(split_pane->owner);
  }
  return LATTICE_UI_RESULT_OK;
}
