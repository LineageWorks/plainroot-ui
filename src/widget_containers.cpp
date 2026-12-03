#include "widgets_internal.hpp"

#include <algorithm>
#include <cmath>

namespace {

bool valid_alignment(uint32_t alignment) {
  return alignment >= PLAINROOT_UI_ALIGN_START &&
         alignment <= PLAINROOT_UI_ALIGN_STRETCH;
}

bool valid_extent(float extent) {
  return std::isfinite(extent) && extent >= 0.0F && extent <= 1.0e7F;
}

plainroot_ui_widget* create_layout(plainroot_ui_context* context, uint32_t role,
                                 float flex_weight) {
  return plainroot::ui::widgets::create_widget_internal(
      context, role, flex_weight);
}

}  // namespace

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_minimum_size_v1(
    plainroot_ui_widget* widget, float width, float height) {
  if (widget == nullptr || !valid_extent(width) || !valid_extent(height) ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  widget->minimum_width = width;
  widget->minimum_height = height;
  plainroot::ui::widgets::mark_dirty(widget->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_surface_color_role_v1(
    plainroot_ui_widget* widget, uint32_t color_role) {
  if (widget == nullptr || !plainroot::ui::widgets::owns_widget(widget->owner, widget) ||
      !plainroot::ui::widgets::is_container(widget) ||
      (color_role != UINT32_MAX && color_role >= PLAINROOT_UI_COLOR_ROLE_COUNT_V5))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  widget->surface_color_role = color_role;
  plainroot::ui::widgets::mark_dirty(widget->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_widget* plainroot_ui_padding_create_v1(
    plainroot_ui_context* context, float left, float top, float right,
    float bottom, float flex_weight) {
  if (!valid_extent(left) || !valid_extent(top) || !valid_extent(right) ||
      !valid_extent(bottom))
    return nullptr;
  auto* widget = create_layout(context, PLAINROOT_UI_WIDGET_PADDING, flex_weight);
  if (widget != nullptr) {
    widget->padding_left = left;
    widget->padding_top = top;
    widget->padding_right = right;
    widget->padding_bottom = bottom;
  }
  return widget;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_padding_set_insets_v1(
    plainroot_ui_widget* widget, float left, float top, float right, float bottom) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_PADDING ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget) ||
      !valid_extent(left) || !valid_extent(top) || !valid_extent(right) ||
      !valid_extent(bottom))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (widget->padding_left == left && widget->padding_right == right &&
      widget->padding_top == top && widget->padding_bottom == bottom)
    return PLAINROOT_UI_RESULT_OK;
  widget->padding_left = left;
  widget->padding_top = top;
  widget->padding_right = right;
  widget->padding_bottom = bottom;
  plainroot::ui::widgets::mark_dirty(widget->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_widget* plainroot_ui_alignment_create_v1(
    plainroot_ui_context* context, uint32_t horizontal, uint32_t vertical,
    float flex_weight) {
  if (!valid_alignment(horizontal) || !valid_alignment(vertical)) return nullptr;
  auto* widget = create_layout(context, PLAINROOT_UI_WIDGET_ALIGNMENT,
                               flex_weight);
  if (widget != nullptr) {
    widget->horizontal_alignment = horizontal;
    widget->vertical_alignment = vertical;
  }
  return widget;
}

extern "C" plainroot_ui_widget* plainroot_ui_grid_create_v1(
    plainroot_ui_context* context, uint32_t columns, float column_spacing,
    float row_spacing, float flex_weight) {
  if (columns == 0 || columns > 256 || !valid_extent(column_spacing) ||
      !valid_extent(row_spacing))
    return nullptr;
  auto* widget = create_layout(context, PLAINROOT_UI_WIDGET_GRID, flex_weight);
  if (widget != nullptr) {
    widget->grid_columns = columns;
    widget->column_spacing = column_spacing;
    widget->row_spacing = row_spacing;
  }
  return widget;
}

extern "C" plainroot_ui_widget* plainroot_ui_adaptive_grid_create_v1(
    plainroot_ui_context* context, float min_column_width,
    uint32_t max_columns, float column_spacing, float row_spacing,
    float flex_weight) {
  if (!valid_extent(min_column_width) || min_column_width <= 0.0F ||
      max_columns == 0 || max_columns > 256 ||
      !valid_extent(column_spacing) || !valid_extent(row_spacing))
    return nullptr;
  auto* widget = create_layout(context, PLAINROOT_UI_WIDGET_GRID, flex_weight);
  if (widget != nullptr) {
    widget->grid_columns = max_columns;
    widget->grid_min_column_width = min_column_width;
    widget->column_spacing = column_spacing;
    widget->row_spacing = row_spacing;
    widget->adaptive_grid_enabled = true;
  }
  return widget;
}

extern "C" plainroot_ui_widget* plainroot_ui_overlay_create_v1(
    plainroot_ui_context* context, float flex_weight) {
  return create_layout(context, PLAINROOT_UI_WIDGET_OVERLAY, flex_weight);
}

extern "C" plainroot_ui_widget* plainroot_ui_wrap_create_v1(
    plainroot_ui_context* context, float column_spacing, float row_spacing,
    float flex_weight) {
  if (!valid_extent(column_spacing) || !valid_extent(row_spacing))
    return nullptr;
  auto* widget = create_layout(context, PLAINROOT_UI_WIDGET_WRAP, flex_weight);
  if (widget != nullptr) {
    widget->column_spacing = column_spacing;
    widget->row_spacing = row_spacing;
  }
  return widget;
}

extern "C" plainroot_ui_widget* plainroot_ui_toolbar_create_v1(
    plainroot_ui_context* context, const char* accessible_name,
    uint32_t accessible_name_length, float flex_weight) {
  if (accessible_name == nullptr || accessible_name_length == 0) return nullptr;
  auto* widget = create_layout(context, PLAINROOT_UI_WIDGET_TOOLBAR, flex_weight);
  if (widget == nullptr) return nullptr;
  if (plainroot_ui_widget_set_accessible_name_v1(widget, accessible_name,
          accessible_name_length) != PLAINROOT_UI_RESULT_OK) {
    (void)plainroot_ui_widget_destroy_subtree_v1(widget);
    return nullptr;
  }
  const float inset = plainroot::ui::widgets::spacing_token_internal(context, PLAINROOT_UI_SPACE_2);
  const float gap = plainroot::ui::widgets::spacing_token_internal(context, PLAINROOT_UI_SPACE_1);
  widget->padding_left = widget->padding_right = inset;
  widget->padding_top = widget->padding_bottom = gap;
  widget->column_spacing = widget->row_spacing = gap;
  widget->corner_radius_override = 12.0F;
  widget->surface_color_role = PLAINROOT_UI_COLOR_SURFACE_CONTAINER_V3;
  return widget;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_toolbar_set_end_slot_v1(
    plainroot_ui_widget* toolbar, uint32_t enabled) {
  if (toolbar == nullptr || toolbar->role != PLAINROOT_UI_WIDGET_TOOLBAR ||
      enabled > 1)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  toolbar->toolbar_end_slot = enabled != 0;
  plainroot::ui::widgets::mark_dirty(toolbar->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_widget* plainroot_ui_split_pane_create_v1(
    plainroot_ui_context* context, uint32_t axis, float ratio,
    float first_minimum, float second_minimum, float divider_size,
    float flex_weight) {
  if ((axis != PLAINROOT_UI_AXIS_HORIZONTAL &&
       axis != PLAINROOT_UI_AXIS_VERTICAL) ||
      !std::isfinite(ratio) || ratio < 0.0F || ratio > 1.0F ||
      !valid_extent(first_minimum) || !valid_extent(second_minimum) ||
      !valid_extent(divider_size) || divider_size <= 0.0F)
    return nullptr;
  auto* widget = create_layout(context, PLAINROOT_UI_WIDGET_SPLIT_PANE,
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

extern "C" plainroot_ui_result_v1 plainroot_ui_split_pane_get_ratio_v1(
    const plainroot_ui_widget* split_pane, float* ratio) {
  if (split_pane == nullptr || ratio == nullptr ||
      split_pane->role != PLAINROOT_UI_WIDGET_SPLIT_PANE ||
      !plainroot::ui::widgets::owns_widget(split_pane->owner, split_pane))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *ratio = split_pane->split_ratio;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_split_pane_set_ratio_v1(
    plainroot_ui_widget* split_pane, float ratio) {
  if (split_pane == nullptr ||
      split_pane->role != PLAINROOT_UI_WIDGET_SPLIT_PANE ||
      !plainroot::ui::widgets::owns_widget(split_pane->owner, split_pane) ||
      !std::isfinite(ratio))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const float next = std::clamp(ratio, 0.0F, 1.0F);
  if (next != split_pane->split_ratio) {
    split_pane->split_ratio = next;
    plainroot::ui::widgets::mark_dirty(split_pane->owner);
  }
  return PLAINROOT_UI_RESULT_OK;
}
