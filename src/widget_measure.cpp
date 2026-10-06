#include "widgets_internal.hpp"
#include "widget_rich_text_internal.hpp"
#include "material_metrics.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {

using Size = lattice_ui_natural_size;

Size measure_layout(const lattice_ui_widget* widget) {
  if (widget->children.empty()) return {};
  if (widget->role == LATTICE_UI_WIDGET_CALLOUT) {
    float width = 0.0F;
    float height = 0.0F;
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const Size child = lattice::ui::widgets::natural_size_internal(
          widget->children[index]);
      width = std::max(width, child.width);
      height += child.height;
      if (index != 0) height += lattice::ui::widgets::styled_gap_internal(
          widget, widget->spacing);
    }
    return {width + lattice::ui::widgets::styled_padding_internal(
                        widget, 0, widget->padding_left) +
                    lattice::ui::widgets::styled_padding_internal(
                        widget, 2, widget->padding_right),
            height + lattice::ui::widgets::styled_padding_internal(
                         widget, 1, widget->padding_top) +
                    lattice::ui::widgets::styled_padding_internal(
                        widget, 3, widget->padding_bottom)};
  }
  if (widget->role == LATTICE_UI_WIDGET_PADDING) {
    const Size child = lattice::ui::widgets::natural_size_internal(
        widget->children.front());
    return {child.width + lattice::ui::widgets::styled_padding_internal(
                               widget, 0, widget->padding_left) +
                               lattice::ui::widgets::styled_padding_internal(
                                   widget, 2, widget->padding_right),
            child.height + lattice::ui::widgets::styled_padding_internal(
                                widget, 1, widget->padding_top) +
                               lattice::ui::widgets::styled_padding_internal(
                                   widget, 3, widget->padding_bottom)};
  }
  if (widget->role == LATTICE_UI_WIDGET_ALIGNMENT)
    return lattice::ui::widgets::natural_size_internal(widget->children.front());
  if (widget->role == LATTICE_UI_WIDGET_OVERLAY) {
    Size result{};
    for (const auto* child : widget->children) {
      const Size size = lattice::ui::widgets::natural_size_internal(child);
      result.width = std::max(result.width, size.width);
      result.height = std::max(result.height, size.height);
    }
    return result;
  }
  if (widget->role == LATTICE_UI_WIDGET_GRID) {
    const size_t columns = widget->grid_columns;
    const size_t rows = (widget->children.size() + columns - 1) / columns;
    std::vector<float> widths(columns, 0.0F);
    std::vector<float> heights(rows, 0.0F);
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const Size size = lattice::ui::widgets::natural_size_internal(
          widget->children[index]);
      widths[index % columns] = std::max(widths[index % columns], size.width);
      heights[index / columns] = std::max(heights[index / columns], size.height);
    }
    const float column_gap = lattice::ui::widgets::styled_gap_internal(
        widget, widget->column_spacing);
    const float row_gap = lattice::ui::widgets::styled_gap_internal(
        widget, widget->row_spacing);
    float width = column_gap * static_cast<float>(columns - 1);
    float height = row_gap * static_cast<float>(rows - 1);
    for (float value : widths) width += value;
    for (float value : heights) height += value;
    return {width, height};
  }
  if (widget->role == LATTICE_UI_WIDGET_WRAP) {
    float width = 0.0F;
    float height = 0.0F;
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const Size size = lattice::ui::widgets::natural_size_internal(
          widget->children[index]);
      width += size.width;
      if (index != 0) width += lattice::ui::widgets::styled_gap_internal(
          widget, widget->column_spacing);
      height = std::max(height, size.height);
    }
    return {width, height};
  }
  if (widget->role == LATTICE_UI_WIDGET_SPLIT_PANE) {
    const Size first = lattice::ui::widgets::natural_size_internal(
        widget->children.front());
    if (widget->children.size() < 2) return first;
    const Size second = lattice::ui::widgets::natural_size_internal(
        widget->children[1]);
    const bool horizontal = widget->axis == LATTICE_UI_AXIS_HORIZONTAL;
    if (horizontal)
      return {std::max(widget->split_first_minimum, first.width) +
                  std::max(widget->split_second_minimum, second.width) +
                  widget->split_divider_size,
              std::max(first.height, second.height)};
    return {std::max(first.width, second.width),
            std::max(widget->split_first_minimum, first.height) +
                std::max(widget->split_second_minimum, second.height) +
                widget->split_divider_size};
  }

  const bool horizontal = widget->axis == LATTICE_UI_AXIS_HORIZONTAL;
  double main = 0.0;
  double cross = 0.0;
  for (const auto* child : widget->children) {
    const Size child_size =
        lattice::ui::widgets::natural_size_internal(child);
    const double child_main = horizontal ? child_size.width : child_size.height;
    const double child_cross = horizontal ? child_size.height : child_size.width;
    main += child_main;
    cross = std::max(cross, child_cross);
  }
  if (widget->children.size() > 1)
    main += static_cast<double>(lattice::ui::widgets::styled_gap_internal(
                widget, widget->spacing)) *
            static_cast<double>(widget->children.size() - 1);
  if (widget->role == LATTICE_UI_WIDGET_FORM_FIELD &&
      widget->form_error_layout != nullptr) {
    main += widget->form_error_metrics.ascent +
            widget->form_error_metrics.descent +
            lattice::ui::widgets::styled_gap_internal(widget, widget->spacing);
    cross = std::max(cross,
        static_cast<double>(widget->form_error_metrics.advance_x));
  }
  if (!std::isfinite(main) || !std::isfinite(cross) || main > 1.0e7 ||
      cross > 1.0e7)
    throw std::overflow_error("widget natural size overflow");
  const float main_size = static_cast<float>(main);
  const float rounded_main = static_cast<double>(main_size) < main
      ? std::nextafter(main_size, std::numeric_limits<float>::infinity())
      : main_size;
  // Linear layout recomputes this aggregate from the children. Round upward
  // so float conversion cannot make that exact fit appear too small.
  return horizontal ? Size{rounded_main, static_cast<float>(cross)}
                    : Size{static_cast<float>(cross), rounded_main};
}

}  // namespace

namespace lattice::ui::widgets {

lattice_ui_natural_size natural_content_size_internal(
    const lattice_ui_widget* widget) {
  if (widget == nullptr) return {};
  if (widget->role == LATTICE_UI_WIDGET_TAB) {
    return widget->children.empty() ? Size{} :
        natural_size_internal(widget->children.front());
  }
  if (widget->role == LATTICE_UI_WIDGET_VIEW_SWITCHER ||
      widget->role == LATTICE_UI_WIDGET_TABS) {
    Size content{};
    for (const auto* child : widget->children) {
      const Size size = widget->role == LATTICE_UI_WIDGET_TABS &&
                                child->role == LATTICE_UI_WIDGET_TAB
                            ? (child->children.empty() ? Size{} :
                               natural_size_internal(child->children.front()))
                            : natural_size_internal(child);
      content.width = std::max(content.width, size.width);
      content.height = std::max(content.height, size.height);
    }
    if (widget->role == LATTICE_UI_WIDGET_TABS && !widget->children.empty()) {
      float labels_width = 0.0F;
      for (const auto* tab : widget->children)
        labels_width = std::max(labels_width, tab->text_metrics.advance_x);
      const float header = tabs_header_height_internal(widget);
      const float min_width = static_cast<float>(widget->children.size()) *
          std::max(80.0F, labels_width +
              lattice::ui::widgets::spacing_token_internal(
                  widget->owner, LATTICE_UI_SPACE_6) * 2.0F);
      return {std::max(content.width, min_width), content.height + header};
    }
    return content;
  }
  if (widget->role == LATTICE_UI_WIDGET_DROPDOWN) {
    const float default_padding = lattice::ui::widgets::spacing_token_internal(
        widget->owner, LATTICE_UI_SPACE_4);
    const float pad_left = lattice::ui::widgets::styled_padding_internal(
        widget, 0, default_padding);
    const float pad_top = lattice::ui::widgets::styled_padding_internal(
        widget, 1, default_padding);
    const float pad_right = lattice::ui::widgets::styled_padding_internal(
        widget, 2, default_padding);
    const float pad_bottom = lattice::ui::widgets::styled_padding_internal(
        widget, 3, default_padding);
    const float indicator = widget->owner->theme.font_size * 0.9F;
    float text_width = widget->text_metrics.advance_x;
    for (const auto* option : widget->children)
      text_width = std::max(text_width, option->text_metrics.advance_x);
    return {std::max(180.0F, text_width + pad_left + pad_right + indicator),
            std::max(lattice::ui::material::kDropdownHeight,
                widget->text_metrics.ascent + widget->text_metrics.descent +
                    pad_top + pad_bottom)};
  }
  if (widget->role == LATTICE_UI_WIDGET_IMAGE)
    return {widget->preferred_image_width, widget->preferred_image_height};
  if (widget->role == LATTICE_UI_WIDGET_RICH_TEXT)
    return {widget->preferred_text_width,
            widget->paragraph_metrics.height};
  if (widget->role == LATTICE_UI_WIDGET_DIVIDER)
    return widget->axis == LATTICE_UI_AXIS_HORIZONTAL
        ? Size{0.0F, 1.0F} : Size{1.0F, 0.0F};
  if (widget->role == LATTICE_UI_WIDGET_DISCLOSURE) {
    const float title_height = widget->text_metrics.ascent +
                               widget->text_metrics.descent;
    Size result{widget->text_metrics.advance_x +
                    widget->owner->theme.font_size * 1.4F,
                title_height + lattice::ui::widgets::spacing_token_internal(
                    widget->owner, LATTICE_UI_SPACE_2)};
    if (!widget->expanded) return result;
    for (const auto* child : widget->children) {
      const Size child_size = natural_size_internal(child);
      result.width = std::max(result.width, child_size.width);
      result.height += child_size.height;
      result.height += lattice::ui::widgets::styled_gap_internal(
          widget, widget->spacing);
    }
    return result;
  }
  if (widget->role == LATTICE_UI_WIDGET_SCROLL_AREA)
    return {widget->preferred_viewport_width > 0.0F
                ? widget->preferred_viewport_width : 320.0F,
            widget->preferred_viewport_height > 0.0F
                ? widget->preferred_viewport_height : 240.0F};
  if (is_container(widget)) return measure_layout(widget);

  const float text_height =
      widget->text_metrics.ascent + widget->text_metrics.descent;
  if (widget->role == LATTICE_UI_WIDGET_BUTTON ||
      widget->role == LATTICE_UI_WIDGET_SPLIT_BUTTON ||
      widget->role == LATTICE_UI_WIDGET_TEXT_FIELD) {
    const bool field = widget->role == LATTICE_UI_WIDGET_TEXT_FIELD;
    const float horizontal_padding = lattice::ui::widgets::spacing_token_internal(
        widget->owner, field ? LATTICE_UI_SPACE_4 : LATTICE_UI_SPACE_6);
    const float vertical_padding = lattice::ui::widgets::spacing_token_internal(
        widget->owner, LATTICE_UI_SPACE_2);
    const float pad_left = lattice::ui::widgets::styled_padding_internal(
        widget, 0, horizontal_padding);
    const float pad_top = lattice::ui::widgets::styled_padding_internal(
        widget, 1, vertical_padding);
    const float pad_right = lattice::ui::widgets::styled_padding_internal(
        widget, 2, horizontal_padding);
    const float pad_bottom = lattice::ui::widgets::styled_padding_internal(
        widget, 3, vertical_padding);
    const float text_width = widget->role == LATTICE_UI_WIDGET_TEXT_FIELD
        ? std::max(widget->text_metrics.advance_x,
                   widget->placeholder_metrics.advance_x)
        : widget->text_metrics.advance_x +
              (widget->role == LATTICE_UI_WIDGET_SPLIT_BUTTON
                   ? lattice::ui::widgets::spacing_token_internal(
                         widget->owner, LATTICE_UI_SPACE_6)
                   : 0.0F);
    const float minimum_width =
        field ? 180.0F : 0.0F;
    const float minimum_height = field ? lattice::ui::material::kTextFieldHeight
                                       : lattice::ui::material::kButtonHeight;
    return {std::max(minimum_width, text_width + pad_left + pad_right),
            std::max(minimum_height, text_height + pad_top + pad_bottom)};
  }
  if (widget->role == LATTICE_UI_WIDGET_TEXT_AREA) {
    const float horizontal_padding = lattice::ui::widgets::spacing_token_internal(
        widget->owner, LATTICE_UI_SPACE_2);
    const float pad_left = lattice::ui::widgets::styled_padding_internal(
        widget, 0, horizontal_padding);
    const float pad_top = lattice::ui::widgets::styled_padding_internal(
        widget, 1, horizontal_padding);
    const float pad_right = lattice::ui::widgets::styled_padding_internal(
        widget, 2, horizontal_padding);
    const float pad_bottom = lattice::ui::widgets::styled_padding_internal(
        widget, 3, horizontal_padding);
    float text_width = widget->placeholder_metrics.advance_x;
    float height = 0.0F;
    for (const auto& line : widget->text_lines) {
      text_width = std::max(text_width, line.metrics.advance_x);
      height = std::max(height, line.metrics.ascent + line.metrics.descent +
                                    line.metrics.line_gap);
    }
    return {std::max(180.0F, text_width + pad_left + pad_right),
            height * widget->visible_lines + pad_top + pad_bottom};
  }
  if (widget->role == LATTICE_UI_WIDGET_SWITCH) {
    const float pad_left = lattice::ui::widgets::styled_padding_internal(
        widget, 0, 0.0F);
    const float pad_top = lattice::ui::widgets::styled_padding_internal(
        widget, 1, 0.0F);
    const float pad_right = lattice::ui::widgets::styled_padding_internal(
        widget, 2, 0.0F);
    const float pad_bottom = lattice::ui::widgets::styled_padding_internal(
        widget, 3, 0.0F);
    return {pad_left + lattice::ui::material::kSwitchTrackWidth +
                lattice::ui::widgets::spacing_token_internal(
                    widget->owner, LATTICE_UI_SPACE_3) +
                widget->text_metrics.advance_x + pad_right,
            pad_top + std::max(lattice::ui::material::kListItemHeight,
                               text_height) + pad_bottom};
  }
  if (widget->role == LATTICE_UI_WIDGET_LIST_BOX_OPTION ||
      widget->role == LATTICE_UI_WIDGET_BUTTON_GROUP_OPTION) {
    const float horizontal_padding = lattice::ui::widgets::spacing_token_internal(
        widget->owner, LATTICE_UI_SPACE_4);
    const float vertical_padding = lattice::ui::widgets::spacing_token_internal(
        widget->owner, LATTICE_UI_SPACE_3);
    const float pad_left = lattice::ui::widgets::styled_padding_internal(
        widget, 0, horizontal_padding);
    const float pad_top = lattice::ui::widgets::styled_padding_internal(
        widget, 1, vertical_padding);
    const float pad_right = lattice::ui::widgets::styled_padding_internal(
        widget, 2, horizontal_padding);
    const float pad_bottom = lattice::ui::widgets::styled_padding_internal(
        widget, 3, vertical_padding);
    return {widget->text_metrics.advance_x + pad_left + pad_right,
            std::max(lattice::ui::material::kListItemHeight,
                     text_height + pad_top + pad_bottom)};
  }
  if (widget->role == LATTICE_UI_WIDGET_SLIDER)
    return {std::max(180.0F, widget->text_metrics.advance_x) +
                lattice::ui::widgets::styled_padding_internal(
                    widget, 0, 0.0F) +
                lattice::ui::widgets::styled_padding_internal(
                    widget, 2, 0.0F),
            text_height + lattice::ui::material::kSliderTargetHeight +
                lattice::ui::widgets::styled_padding_internal(
                    widget, 1, 0.0F) +
                lattice::ui::widgets::styled_padding_internal(
                    widget, 3, 0.0F)};
  if (widget->role == LATTICE_UI_WIDGET_NUMBER_STEPPER) {
    constexpr float side = lattice::ui::material::kStepperButtonSize;
    const float pad_left = lattice::ui::widgets::styled_padding_internal(
        widget, 0, 0.0F);
    const float pad_top = lattice::ui::widgets::styled_padding_internal(
        widget, 1, 0.0F);
    const float pad_right = lattice::ui::widgets::styled_padding_internal(
        widget, 2, 0.0F);
    const float pad_bottom = lattice::ui::widgets::styled_padding_internal(
        widget, 3, 0.0F);
    const float controls_width = side * 2.0F +
        lattice::ui::widgets::spacing_token_internal(
            widget->owner, LATTICE_UI_SPACE_2) * 2.0F +
        widget->range_display_metrics.advance_x;
    return {std::max(controls_width, widget->text_metrics.advance_x) +
                pad_left + pad_right,
            text_height + lattice::ui::widgets::spacing_token_internal(
                widget->owner, LATTICE_UI_SPACE_2) + side + pad_top + pad_bottom};
  }
  if (widget->role == LATTICE_UI_WIDGET_CHECKBOX ||
      widget->role == LATTICE_UI_WIDGET_RADIO_BUTTON) {
    const float side = widget->role == LATTICE_UI_WIDGET_CHECKBOX
        ? lattice::ui::material::kCheckboxSize
        : lattice::ui::material::kRadioSize;
    const float gap = lattice::ui::widgets::spacing_token_internal(
        widget->owner, LATTICE_UI_SPACE_3);
    const float pad_left = lattice::ui::widgets::styled_padding_internal(
        widget, 0, 0.0F);
    const float pad_top = lattice::ui::widgets::styled_padding_internal(
        widget, 1, 0.0F);
    const float pad_right = lattice::ui::widgets::styled_padding_internal(
        widget, 2, 0.0F);
    const float pad_bottom = lattice::ui::widgets::styled_padding_internal(
        widget, 3, 0.0F);
    return {pad_left + side + gap + widget->text_metrics.advance_x + pad_right,
            pad_top + std::max(lattice::ui::material::kListItemHeight,
                               text_height) + pad_bottom};
  }
  return {widget->text_metrics.advance_x, text_height};
}

lattice_ui_natural_size natural_size_internal(const lattice_ui_widget* widget) {
  if (widget == nullptr) return {};
  const Size content = natural_content_size_internal(widget);
  const float left = lattice::ui::widgets::styled_margin_internal(widget, 0, 0);
  const float top = lattice::ui::widgets::styled_margin_internal(widget, 1, 0);
  const float right = lattice::ui::widgets::styled_margin_internal(widget, 2, 0);
  const float bottom = lattice::ui::widgets::styled_margin_internal(widget, 3, 0);
  return {content.width + left + right, content.height + top + bottom};
}

float wrap_content_height_for_width_internal(const lattice_ui_widget* widget,
                                             float width) {
  if (widget == nullptr)
    return 0.0F;
  width = std::max(0.0F, width);
  if (widget->role == LATTICE_UI_WIDGET_RICH_TEXT) {
    const auto result = rebuild_rich_text_internal(
        const_cast<lattice_ui_widget*>(widget), width);
    return result == LATTICE_UI_RESULT_OK
        ? widget->paragraph_metrics.height : 0.0F;
  }
  if (widget->role == LATTICE_UI_WIDGET_DISCLOSURE) {
    const float body_width = std::max(0.0F,
        width - widget->owner->theme.font_size * 1.4F);
    float height = widget->text_metrics.ascent +
        widget->text_metrics.descent + lattice::ui::widgets::styled_gap_internal(
            widget, widget->spacing);
    if (!widget->expanded) return height;
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const auto* child = widget->children[index];
      const Size size = natural_size_internal(child);
      height += child->role == LATTICE_UI_WIDGET_WRAP ||
                        child->role == LATTICE_UI_WIDGET_RICH_TEXT ||
                        child->role == LATTICE_UI_WIDGET_DISCLOSURE ||
                        child->role == LATTICE_UI_WIDGET_CALLOUT
          ? wrap_height_for_width_internal(child, body_width) : size.height;
      if (index != 0) height += lattice::ui::widgets::styled_gap_internal(
          widget, widget->spacing);
    }
    return height;
  }
  if (widget->role == LATTICE_UI_WIDGET_CALLOUT) {
    const float content_width = std::max(0.0F, width -
        lattice::ui::widgets::styled_padding_internal(
            widget, 0, widget->padding_left) -
        lattice::ui::widgets::styled_padding_internal(
            widget, 2, widget->padding_right));
    float height = lattice::ui::widgets::styled_padding_internal(
                       widget, 1, widget->padding_top) +
                   lattice::ui::widgets::styled_padding_internal(
                       widget, 3, widget->padding_bottom);
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const auto* child = widget->children[index];
      const Size size = natural_size_internal(child);
      height += child->role == LATTICE_UI_WIDGET_WRAP ||
                        child->role == LATTICE_UI_WIDGET_RICH_TEXT ||
                        child->role == LATTICE_UI_WIDGET_DISCLOSURE ||
                        child->role == LATTICE_UI_WIDGET_CALLOUT
          ? wrap_height_for_width_internal(child, content_width) : size.height;
      if (index != 0) height += lattice::ui::widgets::styled_gap_internal(
          widget, widget->spacing);
    }
    return height;
  }
  if (widget->role != LATTICE_UI_WIDGET_WRAP || widget->children.empty())
    return 0.0F;
  float row_width = 0.0F;
  float row_height = 0.0F;
  float total_height = 0.0F;
  bool has_row = false;
  for (const auto* child : widget->children) {
    const Size size = natural_size_internal(child);
    const float child_width = std::min(size.width, width);
    const float column_gap = lattice::ui::widgets::styled_gap_internal(
        widget, widget->column_spacing);
    const float row_gap = lattice::ui::widgets::styled_gap_internal(
        widget, widget->row_spacing);
    if (has_row && row_width + column_gap + child_width > width) {
      total_height += row_height + row_gap;
      row_width = 0.0F;
      row_height = 0.0F;
      has_row = false;
    }
    if (has_row) row_width += column_gap;
    row_width += child_width;
    row_height = std::max(row_height, size.height);
    has_row = true;
  }
  return total_height + row_height;
}

float wrap_height_for_width_internal(const lattice_ui_widget* widget,
                                    float width) {
  if (widget == nullptr) return 0.0F;
  const float left = lattice::ui::widgets::styled_margin_internal(widget, 0, 0);
  const float right = lattice::ui::widgets::styled_margin_internal(widget, 2, 0);
  const float top = lattice::ui::widgets::styled_margin_internal(widget, 1, 0);
  const float bottom = lattice::ui::widgets::styled_margin_internal(widget, 3, 0);
  return wrap_content_height_for_width_internal(
             widget, std::max(0.0F, width - left - right)) + top + bottom;
}

}  // namespace lattice::ui::widgets
