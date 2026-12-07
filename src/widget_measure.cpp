#include "widgets_internal.hpp"
#include "widget_rich_text_internal.hpp"
#include "widget_text_area_internal.hpp"
#include "material_metrics.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace {

using Size = plainroot_ui_natural_size;

bool visible_for_layout(const plainroot_ui_widget* widget) {
  return widget != nullptr &&
      (widget->presence_visible || widget->presence_transition_animating);
}

float rounded_up_height(double height) {
  const float rounded = static_cast<float>(height);
  return static_cast<double>(rounded) < height
      ? std::nextafter(rounded, std::numeric_limits<float>::infinity())
      : rounded;
}

Size measure_layout(const plainroot_ui_widget* widget) {
  if (!widget->presence_visible && !widget->presence_transition_animating)
    return {};
  if (widget->role == PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR) {
    if (widget->progress_style == PLAINROOT_UI_PROGRESS_STYLE_WAVY)
      return widget->progress_type == PLAINROOT_UI_PROGRESS_CIRCULAR
                 ? Size{52.0F, 52.0F}
                 : Size{160.0F, 16.0F};
    return widget->progress_type == PLAINROOT_UI_PROGRESS_CIRCULAR
               ? Size{48.0F, 48.0F}
               : Size{160.0F, 4.0F};
  }
  if (widget->children.empty() &&
      widget->role != PLAINROOT_UI_WIDGET_LIST_ITEM)
    return {};
  if (widget->role == PLAINROOT_UI_WIDGET_SNACKBAR) {
    float width = 0.0F;
    float height = 0.0F;
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const Size child = plainroot::ui::widgets::natural_size_internal(
          widget->children[index]);
      width += child.width;
      height = std::max(height, child.height);
      if (index != 0)
        width += plainroot::ui::widgets::styled_gap_internal(
            widget, widget->spacing);
    }
    return {width + plainroot::ui::widgets::styled_padding_internal(
                        widget, 0, widget->padding_left) +
                    plainroot::ui::widgets::styled_padding_internal(
                        widget, 2, widget->padding_right),
            std::max(48.0F, height +
                                plainroot::ui::widgets::styled_padding_internal(
                                    widget, 1, widget->padding_top) +
                                plainroot::ui::widgets::styled_padding_internal(
                                    widget, 3, widget->padding_bottom))};
  }
  if (widget->role == PLAINROOT_UI_WIDGET_CALLOUT ||
      widget->role == PLAINROOT_UI_WIDGET_CARD) {
    float width = 0.0F;
    float height = 0.0F;
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const Size child = plainroot::ui::widgets::natural_size_internal(
          widget->children[index]);
      width = std::max(width, child.width);
      height += child.height;
      if (index != 0) height += plainroot::ui::widgets::styled_gap_internal(
          widget, widget->spacing);
    }
    return {width + plainroot::ui::widgets::styled_padding_internal(
                        widget, 0, widget->padding_left) +
                    plainroot::ui::widgets::styled_padding_internal(
                        widget, 2, widget->padding_right),
            height + plainroot::ui::widgets::styled_padding_internal(
                         widget, 1, widget->padding_top) +
                    plainroot::ui::widgets::styled_padding_internal(
                        widget, 3, widget->padding_bottom)};
  }
  if (widget->role == PLAINROOT_UI_WIDGET_PADDING) {
    const Size child = plainroot::ui::widgets::natural_size_internal(
        widget->children.front());
    return {child.width + plainroot::ui::widgets::styled_padding_internal(
                               widget, 0, widget->padding_left) +
                               plainroot::ui::widgets::styled_padding_internal(
                                   widget, 2, widget->padding_right),
            child.height + plainroot::ui::widgets::styled_padding_internal(
                                widget, 1, widget->padding_top) +
                               plainroot::ui::widgets::styled_padding_internal(
                                   widget, 3, widget->padding_bottom)};
  }
  if (widget->role == PLAINROOT_UI_WIDGET_ALIGNMENT)
    return plainroot::ui::widgets::natural_size_internal(widget->children.front());
  if (widget->role == PLAINROOT_UI_WIDGET_OVERLAY) {
    Size result{};
    for (const auto* child : widget->children) {
      const Size size = plainroot::ui::widgets::natural_size_internal(child);
      result.width = std::max(result.width, size.width);
      result.height = std::max(result.height, size.height);
    }
    return result;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_GRID) {
    const size_t columns = widget->adaptive_grid_enabled
        ? std::min<size_t>(widget->grid_columns, widget->children.size())
        : widget->grid_columns;
    if (columns == 0) return {};
    const size_t rows = (widget->children.size() + columns - 1) / columns;
    std::vector<float> widths(columns, 0.0F);
    std::vector<float> heights(rows, 0.0F);
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const Size size = plainroot::ui::widgets::natural_size_internal(
          widget->children[index]);
      widths[index % columns] = std::max(widths[index % columns], size.width);
      heights[index / columns] = std::max(heights[index / columns], size.height);
    }
    const float column_gap = plainroot::ui::widgets::styled_gap_internal(
        widget, widget->column_spacing);
    const float row_gap = plainroot::ui::widgets::styled_gap_internal(
        widget, widget->row_spacing);
    float width = column_gap * static_cast<float>(columns - 1);
    float height = row_gap * static_cast<float>(rows - 1);
    for (float value : widths)
      width += widget->adaptive_grid_enabled
          ? std::max(value, widget->grid_min_column_width) : value;
    for (float value : heights) height += value;
    return {width, height};
  }
  if (widget->role == PLAINROOT_UI_WIDGET_WRAP || widget->role == PLAINROOT_UI_WIDGET_TOOLBAR) {
    float width = 0.0F;
    float height = 0.0F;
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const Size size = plainroot::ui::widgets::natural_size_internal(
          widget->children[index]);
      if (index != 0) width += plainroot::ui::widgets::styled_gap_internal(
          widget, widget->column_spacing);
      width += size.width;
      height = std::max(height, size.height);
    }
    if (widget->role == PLAINROOT_UI_WIDGET_TOOLBAR) {
      width += plainroot::ui::widgets::styled_padding_internal(widget, 0, widget->padding_left) +
               plainroot::ui::widgets::styled_padding_internal(widget, 2, widget->padding_right);
      height += plainroot::ui::widgets::styled_padding_internal(widget, 1, widget->padding_top) +
                plainroot::ui::widgets::styled_padding_internal(widget, 3, widget->padding_bottom);
    }
    return {width, height};
  }
  if (widget->role == PLAINROOT_UI_WIDGET_SPLIT_PANE) {
    const Size first = plainroot::ui::widgets::natural_size_internal(
        widget->children.front());
    if (widget->children.size() < 2) return first;
    const Size second = plainroot::ui::widgets::natural_size_internal(
        widget->children[1]);
    const bool horizontal = widget->axis == PLAINROOT_UI_AXIS_HORIZONTAL;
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

  const bool horizontal = widget->axis == PLAINROOT_UI_AXIS_HORIZONTAL;
  double main = 0.0;
  double cross = 0.0;
  size_t visible_children = 0;
  for (const auto* child : widget->children) {
    if (!visible_for_layout(child)) continue;
    const Size child_size =
        plainroot::ui::widgets::natural_size_internal(child);
    const double child_main = horizontal ? child_size.width : child_size.height;
    const double child_cross = horizontal ? child_size.height : child_size.width;
    if (visible_children != 0)
      main += plainroot::ui::widgets::styled_gap_internal(widget,
                                                          widget->spacing);
    main += child_main;
    cross = std::max(cross, child_cross);
    ++visible_children;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_FORM_FIELD &&
      widget->form_error_layout != nullptr) {
    main += widget->form_error_metrics.ascent +
            widget->form_error_metrics.descent +
            plainroot::ui::widgets::styled_gap_internal(widget, widget->spacing);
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
  Size result = horizontal ? Size{rounded_main, static_cast<float>(cross)}
                           : Size{static_cast<float>(cross), rounded_main};
  if (widget->role == PLAINROOT_UI_WIDGET_LIST_ITEM) {
    result.width += plainroot::ui::widgets::styled_padding_internal(
                        widget, 0, widget->padding_left) +
                    plainroot::ui::widgets::styled_padding_internal(
                        widget, 2, widget->padding_right);
    const float variant_minimum =
        widget->list_item_variant == PLAINROOT_UI_LIST_ITEM_THREE_LINE
            ? 88.0F
            : widget->list_item_variant == PLAINROOT_UI_LIST_ITEM_TWO_LINE
                ? 72.0F : 56.0F;
    result.height = std::max(variant_minimum,
        result.height + plainroot::ui::widgets::styled_padding_internal(
                            widget, 1, widget->padding_top) +
                        plainroot::ui::widgets::styled_padding_internal(
                            widget, 3, widget->padding_bottom));
  }
  return result;
}

}  // namespace

namespace plainroot::ui::widgets {

uint32_t grid_columns_for_width_internal(const plainroot_ui_widget* widget,
                                         float width) {
  if (widget == nullptr || !widget->adaptive_grid_enabled)
    return widget == nullptr ? 1U : widget->grid_columns;
  if (widget->children.empty()) return 1U;

  const float gap = styled_gap_internal(widget, widget->column_spacing);
  const double column_pitch =
      static_cast<double>(widget->grid_min_column_width) + gap;
  const double available = std::max(0.0, static_cast<double>(width)) + gap;
  const uint32_t child_limit = static_cast<uint32_t>(std::min<size_t>(
      widget->children.size(), widget->grid_columns));
  if (column_pitch <= 0.0) return 1U;
  const double fitting_columns =
      std::max(1.0, std::floor(available / column_pitch));
  return static_cast<uint32_t>(
      std::min(fitting_columns, static_cast<double>(child_limit)));
}

plainroot_ui_natural_size natural_content_size_internal(
    const plainroot_ui_widget* widget) {
  if (widget == nullptr) return {};
  if (widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER ||
      widget->role == PLAINROOT_UI_WIDGET_TIME_PICKER)
    return date_time_picker_natural_size_internal(widget);
  if (widget->role == PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR)
    return measure_layout(widget);
  if (widget->fab_button) {
    if (widget->extended_fab) {
      const float icon_width = widget->fab_icon_layout == nullptr
          ? 0.0F : widget->fab_icon_size + 8.0F;
      return {32.0F + icon_width + widget->text_metrics.advance_x, 56.0F};
    }
    const float size = widget->fab_large ? 96.0F : 56.0F;
    return {size, size};
  }
  if (widget->selection_tile) {
    if (widget->selection_tile_stacked) return {112.0F, 96.0F};
    return {std::max(80.0F, widget->text_metrics.advance_x + 54.0F), 44.0F};
  }
  if (widget->icon_button)
    return {plainroot::ui::material::kIconButtonSize,
            plainroot::ui::material::kIconButtonSize};
  if (widget->role == PLAINROOT_UI_WIDGET_TAB) {
    return widget->children.empty() ? Size{} :
        natural_size_internal(widget->children.front());
  }
  if (widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
      widget->role == PLAINROOT_UI_WIDGET_TABS) {
    Size content{};
    if (widget->active_index < widget->children.size()) {
      const auto* active = widget->children[widget->active_index];
      content = widget->role == PLAINROOT_UI_WIDGET_TABS &&
                        active->role == PLAINROOT_UI_WIDGET_TAB
                    ? (active->children.empty() ? Size{} :
                       natural_size_internal(active->children.front()))
                    : natural_size_internal(active);
    }
    if (widget->role == PLAINROOT_UI_WIDGET_TABS && !widget->children.empty()) {
      float labels_width = 0.0F;
      for (const auto* tab : widget->children)
        labels_width = std::max(labels_width, tab->text_metrics.advance_x);
      const float header = tabs_header_height_internal(widget);
      const float min_width = static_cast<float>(widget->children.size()) *
          std::max(80.0F, labels_width +
              plainroot::ui::widgets::spacing_token_internal(
                  widget->owner, PLAINROOT_UI_SPACE_6) * 2.0F);
      return {std::max(content.width, min_width), content.height + header};
    }
    return content;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_DROPDOWN) {
    const float default_padding = plainroot::ui::widgets::spacing_token_internal(
        widget->owner, PLAINROOT_UI_SPACE_4);
    const float pad_left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, default_padding);
    const float pad_top = plainroot::ui::widgets::styled_padding_internal(
        widget, 1, default_padding);
    const float pad_right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, default_padding);
    const float pad_bottom = plainroot::ui::widgets::styled_padding_internal(
        widget, 3, default_padding);
    // Reserve the same space as rendering, including the focus outline,
    // so keyboard focus does not truncate the label or shift the layout.
    const float outline = std::max(2.0F, widget->owner->theme.focus_width);
    const float width = widget->text_metrics.advance_x + pad_left + pad_right +
        plainroot::ui::widgets::kDropdownIndicatorReserve + 2.0F * outline;
    return {std::max(180.0F, width),
            std::max(plainroot::ui::material::kDropdownHeight,
                widget->text_metrics.ascent + widget->text_metrics.descent +
                    widget->text_metrics.line_gap +
                    pad_top + pad_bottom)};
  }
  if (widget->role == PLAINROOT_UI_WIDGET_MENU) {
    float width = 192.0F;
    float height = 0.0F;
    for (const auto* item : widget->children) {
      const Size size = natural_size_internal(item);
      width = std::max(width, size.width + 32.0F);
      height += size.height;
    }
    return {width, height};
  }
  if (widget->role == PLAINROOT_UI_WIDGET_MENU_ITEM) {
    const float height = std::max(48.0F,
        widget->text_metrics.ascent + widget->text_metrics.descent +
            widget->text_metrics.line_gap +
            widget->padding_top + widget->padding_bottom);
    return {widget->text_metrics.advance_x + widget->padding_left +
                widget->padding_right +
                (widget->menu_submenu != nullptr ? 24.0F : 0.0F),
            height};
  }
  if (widget->role == PLAINROOT_UI_WIDGET_MENU_SEPARATOR)
    return {0.0F, widget->padding_top + 1.0F + widget->padding_bottom};
  if (widget->role == PLAINROOT_UI_WIDGET_IMAGE)
    return {widget->preferred_image_width, widget->preferred_image_height};
  if (widget->role == PLAINROOT_UI_WIDGET_ICON)
    return {widget->icon_size, widget->icon_size};
  if (widget->role == PLAINROOT_UI_WIDGET_TABLE)
    return plainroot::ui::widgets::table_natural_size_internal(widget);
  if (widget->role == PLAINROOT_UI_WIDGET_RICH_TEXT) {
    if (widget->parent && widget->parent->code_block &&
        rebuild_rich_text_internal(const_cast<plainroot_ui_widget*>(widget), 0.0F) ==
            PLAINROOT_UI_RESULT_OK) {
      return {widget->paragraph_metrics.width, widget->paragraph_metrics.height};
    }
    return {widget->preferred_text_width, widget->paragraph_metrics.height};
  }
  if (widget->role == PLAINROOT_UI_WIDGET_DIVIDER)
    return widget->axis == PLAINROOT_UI_AXIS_HORIZONTAL
        ? Size{0.0F, 1.0F} : Size{1.0F, 0.0F};
  if (widget->role == PLAINROOT_UI_WIDGET_DISCLOSURE) {
    const bool header_action_visible =
        plainroot::ui::widgets::disclosure_header_action_visible_internal(
            widget);
    const float title_height = widget->text_metrics.ascent +
                               widget->text_metrics.descent;
    const float indent = widget->owner->theme.font_size * 1.4F;
    const float header_gap = plainroot::ui::widgets::styled_gap_internal(
        widget, widget->spacing);
    const Size action_size = header_action_visible
        ? natural_size_internal(widget->disclosure_header_action)
        : Size{};
    Size result{widget->text_metrics.advance_x + indent +
                    (header_action_visible
                         ? action_size.width + 2.0F * header_gap
                         : 0.0F),
                std::max(title_height, action_size.height) + header_gap +
                    (header_action_visible ? header_gap : 0.0F)};
    if (!widget->expanded) return result;
    for (const auto* child : widget->children) {
      if (child == widget->disclosure_header_action) continue;
      const Size child_size = natural_size_internal(child);
      result.width = std::max(result.width, child_size.width + indent);
      result.height += child_size.height;
      result.height += header_gap;
    }
    return result;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_SCROLL_AREA) {
    if (widget->horizontal_scroll_only && !widget->children.empty()) {
      const float width = widget->preferred_viewport_width > 0.0F
          ? widget->preferred_viewport_width : 320.0F;
      const Size child = natural_size_internal(widget->children.front());
      const float content_width = std::max(width, child.width);
      float height = wrap_height_for_width_internal(
          widget->children.front(), content_width);
      if (content_width > width)
        height += plainroot::ui::widgets::kScrollBarSize;
      return {width, height};
    }
    return {widget->preferred_viewport_width > 0.0F
                ? widget->preferred_viewport_width : 320.0F,
            widget->preferred_viewport_height > 0.0F
                ? widget->preferred_viewport_height : 240.0F};
  }
  if (widget->role == PLAINROOT_UI_WIDGET_LIST_BOX &&
      widget->navigation_drawer) {
    const Size measured = measure_layout(widget);
    return {widget->navigation_drawer_compact
                ? 80.0F : std::max(256.0F, measured.width),
            measured.height};
  }
  if (is_container(widget)) return measure_layout(widget);

  const float text_height =
      widget->text_metrics.ascent + widget->text_metrics.descent +
      widget->text_metrics.line_gap;
  if (widget->role == PLAINROOT_UI_WIDGET_BUTTON ||
      widget->role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON ||
      widget->role == PLAINROOT_UI_WIDGET_CHIP ||
      widget->role == PLAINROOT_UI_WIDGET_TEXT_FIELD) {
    const bool field = widget->role == PLAINROOT_UI_WIDGET_TEXT_FIELD;
    const bool chip = widget->role == PLAINROOT_UI_WIDGET_CHIP;
    const float horizontal_padding = chip ? 12.0F
        : plainroot::ui::widgets::spacing_token_internal(
              widget->owner, field ? PLAINROOT_UI_SPACE_4 : PLAINROOT_UI_SPACE_6);
    const float vertical_padding = plainroot::ui::widgets::spacing_token_internal(
        widget->owner, PLAINROOT_UI_SPACE_2);
    const float pad_left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, horizontal_padding);
    const float pad_top = plainroot::ui::widgets::styled_padding_internal(
        widget, 1, vertical_padding);
    const float pad_right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, horizontal_padding);
    const float pad_bottom = plainroot::ui::widgets::styled_padding_internal(
        widget, 3, vertical_padding);
    const float chip_leading =
        chip && widget->checked && widget->chip_check_layout != nullptr ? 26.0F : 0.0F;
    const float chip_trailing =
        chip && widget->chip_type == PLAINROOT_UI_CHIP_INPUT ? 28.0F : 0.0F;
    const float button_icon_width = widget->leading_icon_layout == nullptr ? 0.0F
        : std::abs(widget->leading_icon_metrics.advance_x) +
              (widget->text_metrics.advance_x == 0.0F ? 0.0F
                  : plainroot::ui::widgets::spacing_token_internal(
                        widget->owner, PLAINROOT_UI_SPACE_2));
    const float text_width = field ? 0.0F : chip
        ? widget->text_metrics.advance_x + chip_leading + chip_trailing
        : widget->text_metrics.advance_x + button_icon_width +
              (widget->role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON
                   ? plainroot::ui::widgets::spacing_token_internal(
                         widget->owner, PLAINROOT_UI_SPACE_6)
                   : 0.0F);
    const float minimum_width =
        field ? 180.0F : 0.0F;
    const float minimum_height = field ? plainroot::ui::material::kTextFieldHeight
        : chip ? plainroot::ui::material::kChipTargetHeight
               : plainroot::ui::material::kButtonHeight;
    const auto& icon_metrics = widget->leading_icon_metrics;
    const float content_height = std::max(
        text_height, icon_metrics.ascent + icon_metrics.descent +
                         icon_metrics.line_gap);
    return {std::max(minimum_width, text_width + pad_left + pad_right),
            std::max(minimum_height, content_height + pad_top + pad_bottom)};
  }
  if (widget->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
    const float horizontal_padding = plainroot::ui::widgets::spacing_token_internal(
        widget->owner, PLAINROOT_UI_SPACE_2);
    const float pad_left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, horizontal_padding);
    const float pad_top = plainroot::ui::widgets::styled_padding_internal(
        widget, 1, horizontal_padding);
    const float pad_right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, horizontal_padding);
    const float pad_bottom = plainroot::ui::widgets::styled_padding_internal(
        widget, 3, horizontal_padding);
    float height = 0.0F;
    for (const auto& line : widget->text_lines) {
      height = std::max(height, line.metrics.ascent + line.metrics.descent +
                                    line.metrics.line_gap);
    }
    return {std::max(180.0F, pad_left + pad_right +
                plainroot::ui::widgets::text_area_line_number_gutter_width_internal(widget)),
            height * widget->visible_lines + pad_top + pad_bottom};
  }
  if (widget->role == PLAINROOT_UI_WIDGET_SWITCH) {
    const float pad_left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, 0.0F);
    const float pad_top = plainroot::ui::widgets::styled_padding_internal(
        widget, 1, 0.0F);
    const float pad_right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, 0.0F);
    const float pad_bottom = plainroot::ui::widgets::styled_padding_internal(
        widget, 3, 0.0F);
    return {pad_left + plainroot::ui::material::kSwitchTrackWidth +
                plainroot::ui::widgets::spacing_token_internal(
                    widget->owner, PLAINROOT_UI_SPACE_3) +
                widget->text_metrics.advance_x + pad_right,
            pad_top + std::max(plainroot::ui::material::kListItemHeight,
                               text_height) + pad_bottom};
  }
  if (widget->role == PLAINROOT_UI_WIDGET_LIST_BOX_OPTION ||
      widget->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION) {
    if (widget->navigation_drawer_item) {
      const bool compact = widget->parent != nullptr &&
          widget->parent->navigation_drawer_compact;
      if (compact)
        return {80.0F, 72.0F};
      const float horizontal_padding = 16.0F;
      const float pad_left = plainroot::ui::widgets::styled_padding_internal(
          widget, 0, horizontal_padding);
      const float pad_right = plainroot::ui::widgets::styled_padding_internal(
          widget, 2, horizontal_padding);
      const float icon_width = widget->leading_icon_layout == nullptr
          ? 0.0F : 24.0F + 12.0F;
      return {widget->text_metrics.advance_x + pad_left + pad_right + icon_width,
              std::max(56.0F, text_height + 16.0F)};
    }
    const bool has_icon = widget->leading_icon_layout != nullptr;
    const float horizontal_padding = plainroot::ui::widgets::spacing_token_internal(
        widget->owner, has_icon ? PLAINROOT_UI_SPACE_2 : PLAINROOT_UI_SPACE_4);
    const float vertical_padding = plainroot::ui::widgets::spacing_token_internal(
        widget->owner, PLAINROOT_UI_SPACE_3);
    const float pad_left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, horizontal_padding);
    const float pad_top = plainroot::ui::widgets::styled_padding_internal(
        widget, 1, vertical_padding);
    const float pad_right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, horizontal_padding);
    const float pad_bottom = plainroot::ui::widgets::styled_padding_internal(
        widget, 3, vertical_padding);
    const float icon_width = has_icon ? widget->leading_icon_metrics.advance_x +
                                           horizontal_padding : 0.0F;
    return {widget->text_metrics.advance_x + pad_left + pad_right + icon_width,
            std::max(has_icon ? plainroot::ui::material::kIconButtonSize
                              : plainroot::ui::material::kListItemHeight,
                     text_height + pad_top + pad_bottom)};
  }
  if (widget->role == PLAINROOT_UI_WIDGET_SLIDER)
    return {std::max(180.0F, widget->text_metrics.advance_x) +
                plainroot::ui::widgets::styled_padding_internal(
                    widget, 0, 0.0F) +
                plainroot::ui::widgets::styled_padding_internal(
                    widget, 2, 0.0F),
            text_height + plainroot::ui::material::kSliderTargetHeight +
                plainroot::ui::widgets::styled_padding_internal(
                    widget, 1, 0.0F) +
                plainroot::ui::widgets::styled_padding_internal(
                    widget, 3, 0.0F)};
  if (widget->role == PLAINROOT_UI_WIDGET_NUMBER_STEPPER) {
    constexpr float side = plainroot::ui::material::kStepperButtonSize;
    const float pad_left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, 0.0F);
    const float pad_top = plainroot::ui::widgets::styled_padding_internal(
        widget, 1, 0.0F);
    const float pad_right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, 0.0F);
    const float pad_bottom = plainroot::ui::widgets::styled_padding_internal(
        widget, 3, 0.0F);
    const float controls_width = side * 2.0F +
        plainroot::ui::widgets::spacing_token_internal(
            widget->owner, PLAINROOT_UI_SPACE_2) * 2.0F +
        widget->range_display_metrics.advance_x;
    return {std::max(controls_width, widget->text_metrics.advance_x) +
                pad_left + pad_right,
            text_height + plainroot::ui::widgets::spacing_token_internal(
                widget->owner, PLAINROOT_UI_SPACE_2) + side + pad_top + pad_bottom};
  }
  if (widget->role == PLAINROOT_UI_WIDGET_CHECKBOX ||
      widget->role == PLAINROOT_UI_WIDGET_RADIO_BUTTON) {
    const float side = widget->role == PLAINROOT_UI_WIDGET_CHECKBOX
        ? plainroot::ui::material::kCheckboxSize
        : plainroot::ui::material::kRadioSize;
    const float gap = plainroot::ui::widgets::spacing_token_internal(
        widget->owner, PLAINROOT_UI_SPACE_3);
    const float pad_left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, 0.0F);
    const float pad_top = plainroot::ui::widgets::styled_padding_internal(
        widget, 1, 0.0F);
    const float pad_right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, 0.0F);
    const float pad_bottom = plainroot::ui::widgets::styled_padding_internal(
        widget, 3, 0.0F);
    return {pad_left + side + gap + widget->text_metrics.advance_x + pad_right,
            pad_top + std::max(plainroot::ui::material::kListItemHeight,
                               text_height) + pad_bottom};
  }
  return {widget->text_metrics.advance_x, text_height};
}

plainroot_ui_natural_size natural_size_internal(const plainroot_ui_widget* widget) {
  if (widget == nullptr ||
      (!widget->presence_visible && !widget->presence_transition_animating))
    return {};
  const Size content = natural_content_size_internal(widget);
  const float left = plainroot::ui::widgets::styled_margin_internal(widget, 0, 0);
  const float top = plainroot::ui::widgets::styled_margin_internal(widget, 1, 0);
  const float right = plainroot::ui::widgets::styled_margin_internal(widget, 2, 0);
  const float bottom = plainroot::ui::widgets::styled_margin_internal(widget, 3, 0);
  return {std::max(content.width, widget->minimum_width) + left + right,
          std::max(content.height, widget->minimum_height) + top + bottom};
}

float minimum_reflow_width_internal(const plainroot_ui_widget* widget) {
  if (widget == nullptr) return 0.0F;

  float content_width = widget->minimum_width;
  const auto child_minimum = [](const plainroot_ui_widget* child) {
    return minimum_reflow_width_internal(child);
  };
  const auto maximum_child_width = [&]() {
    float width = 0.0F;
    for (const auto* child : widget->children)
      width = std::max(width, child_minimum(child));
    return width;
  };

  switch (widget->role) {
    case PLAINROOT_UI_WIDGET_LABEL:
    case PLAINROOT_UI_WIDGET_RICH_TEXT:
      break;
    case PLAINROOT_UI_WIDGET_SCROLL_AREA:
      // The viewport can shrink to its allocation; overflowing content is
      // handled by this area's own scrollbars instead of widening ancestors.
      break;
    case PLAINROOT_UI_WIDGET_DATE_PICKER:
    case PLAINROOT_UI_WIDGET_TIME_PICKER:
      content_width = std::max(
          content_width,
          plainroot::ui::widgets::date_time_picker_minimum_width_internal(
              widget));
      break;
    case PLAINROOT_UI_WIDGET_PADDING: {
      const float horizontal_padding =
          plainroot::ui::widgets::styled_padding_internal(
              widget, 0, widget->padding_left) +
          plainroot::ui::widgets::styled_padding_internal(
              widget, 2, widget->padding_right);
      const float child_width = widget->children.empty()
          ? 0.0F : child_minimum(widget->children.front());
      content_width = std::max(content_width, child_width + horizontal_padding);
      break;
    }
    case PLAINROOT_UI_WIDGET_CARD:
    case PLAINROOT_UI_WIDGET_CALLOUT: {
      const float horizontal_padding =
          plainroot::ui::widgets::styled_padding_internal(
              widget, 0, widget->padding_left) +
          plainroot::ui::widgets::styled_padding_internal(
              widget, 2, widget->padding_right);
      content_width = std::max(content_width,
                               maximum_child_width() + horizontal_padding);
      break;
    }
    case PLAINROOT_UI_WIDGET_DISCLOSURE: {
      const bool header_action_visible =
          plainroot::ui::widgets::disclosure_header_action_visible_internal(
              widget);
      const float indent = widget->owner->theme.font_size * 1.4F;
      const float action_width = header_action_visible
          ? natural_size_internal(widget->disclosure_header_action).width +
                2.0F * plainroot::ui::widgets::styled_gap_internal(
                    widget, widget->spacing)
          : 0.0F;
      const float title_width =
          widget->text_metrics.advance_x + indent + action_width;
      float body_width = 0.0F;
      for (const auto* child : widget->children) {
        if (child == widget->disclosure_header_action) continue;
        body_width = std::max(body_width, child_minimum(child));
      }
      content_width = std::max(
          content_width, std::max(title_width, body_width + indent));
      break;
    }
    case PLAINROOT_UI_WIDGET_WRAP:
    case PLAINROOT_UI_WIDGET_PAGINATION:
      content_width = std::max(content_width, maximum_child_width());
      break;
    case PLAINROOT_UI_WIDGET_TOOLBAR:
      content_width = std::max(content_width, maximum_child_width() +
          styled_padding_internal(widget, 0, widget->padding_left) +
          styled_padding_internal(widget, 2, widget->padding_right));
      break;
    case PLAINROOT_UI_WIDGET_GRID:
      if (widget->adaptive_grid_enabled)
        content_width = std::max(
            content_width,
            std::max(widget->grid_min_column_width, maximum_child_width()));
      break;
    case PLAINROOT_UI_WIDGET_TAB:
      content_width = std::max(content_width,
          widget->children.empty() ? 0.0F : child_minimum(widget->children.front()));
      break;
    case PLAINROOT_UI_WIDGET_TABS: {
      const float tab_targets =
          static_cast<float>(widget->children.size()) * 48.0F;
      const float page_width = widget->active_index < widget->children.size()
          ? child_minimum(widget->children[widget->active_index]) : 0.0F;
      content_width = std::max(content_width,
                               std::max(tab_targets, page_width));
      if (widget->has_outgoing_view &&
          widget->outgoing_view_index < widget->children.size())
        content_width = std::max(content_width,
            child_minimum(widget->children[widget->outgoing_view_index]));
      break;
    }
    case PLAINROOT_UI_WIDGET_VIEW_SWITCHER:
      if (widget->active_index < widget->children.size())
        content_width = std::max(
            content_width,
            child_minimum(widget->children[widget->active_index]));
      if (widget->has_outgoing_view &&
          widget->outgoing_view_index < widget->children.size())
        content_width = std::max(
            content_width,
            child_minimum(widget->children[widget->outgoing_view_index]));
      break;
    case PLAINROOT_UI_WIDGET_OVERLAY:
      content_width = std::max(content_width, maximum_child_width());
      break;
    case PLAINROOT_UI_WIDGET_ALIGNMENT: {
      if (!widget->children.empty()) {
        const auto* child = widget->children.front();
        const float width = child_minimum(child);
        content_width = std::max(content_width, width);
      }
      break;
    }
    default:
      if (is_container(widget) && !widget->children.empty()) {
        const float gap = plainroot::ui::widgets::styled_gap_internal(
            widget, widget->spacing);
        if (widget->adaptive_axis_enabled ||
            widget->axis == PLAINROOT_UI_AXIS_VERTICAL) {
          content_width = std::max(content_width, maximum_child_width());
        } else {
          float row_width = gap *
              static_cast<float>(widget->children.size() - 1);
          for (const auto* child : widget->children) {
            row_width += child->flex_weight > 0.0F
                ? child_minimum(child)
                : natural_size_internal(child).width;
          }
          content_width = std::max(content_width, row_width);
        }
      } else {
        content_width = std::max(
            content_width, natural_content_size_internal(widget).width);
      }
      break;
  }

  return content_width +
      plainroot::ui::widgets::styled_margin_internal(widget, 0, 0.0F) +
      plainroot::ui::widgets::styled_margin_internal(widget, 2, 0.0F);
}

float adaptive_child_minimum_width_internal(const plainroot_ui_widget* child,
                                            float natural_width) {
  return child->flex_weight > 0.0F
      ? std::min(natural_width, minimum_reflow_width_internal(child))
      : natural_width;
}

uint32_t layout_axis_for_width_internal(const plainroot_ui_widget* widget,
                                        float width) {
  if (widget == nullptr) return PLAINROOT_UI_AXIS_VERTICAL;
  if (!widget->adaptive_axis_enabled) return widget->axis;
  if (width < widget->compact_max_width) return widget->compact_axis;
  if (widget->adaptive_axis_fit) {
    const float gap = styled_gap_internal(widget, widget->spacing);
    double required_width = 0;
    size_t visible_children = 0;
    for (const auto* child : widget->children) {
      if (!visible_for_layout(child)) continue;
      if (visible_children++ != 0) required_width += gap;
      required_width += adaptive_child_minimum_width_internal(
          child, natural_size_internal(child).width);
    }
    if (required_width > width) return widget->compact_axis;
  }
  return widget->axis;
}

float wrap_content_height_for_width_internal(const plainroot_ui_widget* widget,
                                             float width) {
  if (widget == nullptr)
    return 0.0F;
  width = std::max(0.0F, width);
  if (widget->role == PLAINROOT_UI_WIDGET_LIST) {
    double height = 0.0;
    size_t visible_children = 0;
    const float gap = plainroot::ui::widgets::styled_gap_internal(
        widget, widget->spacing);
    for (const auto* child : widget->children) {
      if (!visible_for_layout(child)) continue;
      height += wrap_height_for_width_internal(child, width);
      if (visible_children++ != 0) height += gap;
    }
    return rounded_up_height(height);
  }
  if (widget->role == PLAINROOT_UI_WIDGET_LIST_ITEM) {
    const float left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, widget->padding_left);
    const float right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, widget->padding_right);
    const float top = plainroot::ui::widgets::styled_padding_internal(
        widget, 1, widget->padding_top);
    const float bottom = plainroot::ui::widgets::styled_padding_internal(
        widget, 3, widget->padding_bottom);
    const float content_width = std::max(0.0F, width - left - right);
    std::vector<plainroot_ui_linear_item_v1> items(widget->children.size());
    std::vector<plainroot_ui_rect_v1> outputs(widget->children.size());
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const auto* child = widget->children[index];
      items[index].struct_size = sizeof(items[index]);
      items[index].minimum_size = 0.0F;
      items[index].preferred_size = natural_size_internal(child).width;
      items[index].flex_weight = child->flex_weight;
      outputs[index].struct_size = sizeof(outputs[index]);
    }
    plainroot_ui_rect_v1 allocation{};
    allocation.struct_size = sizeof(allocation);
    allocation.width = content_width;
    allocation.height = 1.0F;
    float content_height = 0.0F;
    if (!widget->children.empty() &&
        plainroot_ui_layout_linear_v1(
            PLAINROOT_UI_AXIS_HORIZONTAL,
            plainroot::ui::widgets::styled_gap_internal(widget,
                                                        widget->spacing),
            &allocation, items.data(), items.size(), outputs.data()) ==
            PLAINROOT_UI_RESULT_OK) {
      for (size_t index = 0; index < widget->children.size(); ++index)
        content_height = std::max(
            content_height,
            wrap_height_for_width_internal(widget->children[index],
                                           outputs[index].width));
    } else {
      content_height = natural_size_internal(widget).height - top - bottom;
    }
    const float variant_minimum =
        widget->list_item_variant == PLAINROOT_UI_LIST_ITEM_THREE_LINE
            ? 88.0F
            : widget->list_item_variant == PLAINROOT_UI_LIST_ITEM_TWO_LINE
                ? 72.0F : 56.0F;
    return rounded_up_height(std::max(
        variant_minimum, std::max(widget->minimum_height,
                        content_height + top + bottom)));
  }
  if (widget->role == PLAINROOT_UI_WIDGET_SCROLL_AREA &&
      widget->horizontal_scroll_only && !widget->children.empty()) {
    const auto* child = widget->children.front();
    const float content_width = std::max(
        width, natural_size_internal(child).width);
    float height = wrap_height_for_width_internal(child, content_width);
    if (content_width > width)
      height += plainroot::ui::widgets::kScrollBarSize;
    return rounded_up_height(height);
  }
  if (widget->role == PLAINROOT_UI_WIDGET_RICH_TEXT) {
    const auto result = rebuild_rich_text_internal(
        const_cast<plainroot_ui_widget*>(widget), width);
    return result == PLAINROOT_UI_RESULT_OK
        ? widget->paragraph_metrics.height : 0.0F;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_DISCLOSURE) {
    const bool header_action_visible =
        plainroot::ui::widgets::disclosure_header_action_visible_internal(
            widget);
    const float body_width = std::max(0.0F,
        width - widget->owner->theme.font_size * 1.4F);
    const float title_height = widget->text_metrics.ascent +
                               widget->text_metrics.descent;
    const Size action_size = header_action_visible
        ? natural_size_internal(widget->disclosure_header_action)
        : Size{};
    const float header_gap = plainroot::ui::widgets::styled_gap_internal(
        widget, widget->spacing);
    const float header_vertical_padding =
        header_action_visible ? header_gap : 0.0F;
    double height = std::max(title_height, action_size.height) + header_gap +
                    header_vertical_padding;
    if (!widget->expanded) return rounded_up_height(height);
    size_t body_count = 0;
    for (const auto* child : widget->children) {
      if (child == widget->disclosure_header_action) continue;
      height += wrap_height_for_width_internal(child, body_width);
      if (body_count++ != 0) height += header_gap;
    }
    return rounded_up_height(height);
  }
  if (widget->role == PLAINROOT_UI_WIDGET_CALLOUT ||
      widget->role == PLAINROOT_UI_WIDGET_CARD) {
    const float content_width = std::max(0.0F, width -
        plainroot::ui::widgets::styled_padding_internal(
            widget, 0, widget->padding_left) -
        plainroot::ui::widgets::styled_padding_internal(
            widget, 2, widget->padding_right));
    double height = plainroot::ui::widgets::styled_padding_internal(
                       widget, 1, widget->padding_top) +
                   plainroot::ui::widgets::styled_padding_internal(
                       widget, 3, widget->padding_bottom);
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const auto* child = widget->children[index];
      height += wrap_height_for_width_internal(child, content_width);
      if (index != 0) height += plainroot::ui::widgets::styled_gap_internal(
          widget, widget->spacing);
    }
    return rounded_up_height(height);
  }
  if (widget->role == PLAINROOT_UI_WIDGET_GRID) {
    if (widget->children.empty()) return 0.0F;
    const size_t columns = grid_columns_for_width_internal(widget, width);
    if (columns == 0) return 0.0F;
    const size_t rows = (widget->children.size() + columns - 1) / columns;
    const float column_spacing = columns > 1
        ? std::min(styled_gap_internal(widget, widget->column_spacing),
                   width / static_cast<float>(columns - 1))
        : 0.0F;
    const float cell_width = std::max(0.0F,
        (width - column_spacing * static_cast<float>(columns - 1)) /
            static_cast<float>(columns));
    const float row_spacing = styled_gap_internal(widget, widget->row_spacing);
    double height = row_spacing * static_cast<double>(rows - 1);
    for (size_t row = 0; row < rows; ++row) {
      float row_height = 0.0F;
      for (size_t column = 0; column < columns; ++column) {
        const size_t index = row * columns + column;
        if (index >= widget->children.size()) break;
        row_height = std::max(
            row_height,
            wrap_height_for_width_internal(widget->children[index], cell_width));
      }
      height += row_height;
    }
    return rounded_up_height(height);
  }
  if (widget->role == PLAINROOT_UI_WIDGET_PADDING &&
      !widget->children.empty()) {
    const float left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, widget->padding_left);
    const float right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, widget->padding_right);
    const float top = plainroot::ui::widgets::styled_padding_internal(
        widget, 1, widget->padding_top);
    const float bottom = plainroot::ui::widgets::styled_padding_internal(
        widget, 3, widget->padding_bottom);
    return rounded_up_height(
        top + wrap_height_for_width_internal(
                  widget->children.front(), std::max(0.0F, width - left - right)) +
        bottom);
  }
  if (widget->role == PLAINROOT_UI_WIDGET_ALIGNMENT &&
      !widget->children.empty()) {
    const auto* child = widget->children.front();
    const float child_width =
        widget->horizontal_alignment == PLAINROOT_UI_ALIGN_STRETCH
            ? width
            : std::min(natural_size_internal(child).width, width);
    return wrap_height_for_width_internal(child, child_width);
  }
  if ((widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
       widget->role == PLAINROOT_UI_WIDGET_TABS) &&
      widget->active_index < widget->children.size()) {
    const float header = widget->role == PLAINROOT_UI_WIDGET_TABS
        ? tabs_header_height_internal(widget) : 0.0F;
    const auto page_height = [width, widget](uint32_t index) {
      const auto* page = widget->children[index];
      if (widget->role == PLAINROOT_UI_WIDGET_TABS &&
          page->role == PLAINROOT_UI_WIDGET_TAB)
        page = page->children.empty() ? nullptr : page->children.front();
      return page == nullptr
          ? 0.0F : wrap_height_for_width_internal(page, width);
    };
    float height = page_height(widget->active_index);
    if (widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER &&
        widget->has_outgoing_view &&
        widget->outgoing_view_index < widget->children.size())
      height = std::max(height, page_height(widget->outgoing_view_index));
    return rounded_up_height(header + height);
  }
  if (widget->role == PLAINROOT_UI_WIDGET_TAB && !widget->children.empty())
    return wrap_height_for_width_internal(widget->children.front(), width);
  if (widget->role == PLAINROOT_UI_WIDGET_OVERLAY) {
    float height = 0.0F;
    for (const auto* child : widget->children)
      height = std::max(height, wrap_height_for_width_internal(child, width));
    return height;
  }
  if ((widget->role == PLAINROOT_UI_WIDGET_WRAP || widget->role == PLAINROOT_UI_WIDGET_TOOLBAR ||
       (widget->role == PLAINROOT_UI_WIDGET_PAGINATION && width < natural_size_internal(widget).width)) &&
      !widget->children.empty()) {
    const bool toolbar = widget->role == PLAINROOT_UI_WIDGET_TOOLBAR;
    const float available_width = toolbar ? std::max(0.0F, width -
        styled_padding_internal(widget, 0, widget->padding_left) -
        styled_padding_internal(widget, 2, widget->padding_right)) : width;
    float row_width = 0.0F;
    double row_height = 0.0;
    double total_height = 0.0;
    bool has_row = false;
    for (const auto* child : widget->children) {
      const Size size = natural_size_internal(child);
      const float child_width = std::min(size.width, available_width);
      const float column_gap = plainroot::ui::widgets::styled_gap_internal(
          widget, widget->column_spacing);
      const float row_gap = plainroot::ui::widgets::styled_gap_internal(
          widget, widget->row_spacing);
      if (has_row && row_width + column_gap + child_width > available_width) {
        total_height += row_height + row_gap;
        row_width = 0.0F;
        row_height = 0.0F;
        has_row = false;
      }
      if (has_row) row_width += column_gap;
      row_width += child_width;
      row_height = std::max(
          row_height, static_cast<double>(
                          wrap_height_for_width_internal(child, child_width)));
      has_row = true;
    }
    const float inset = toolbar ? styled_padding_internal(widget, 1, widget->padding_top) +
        styled_padding_internal(widget, 3, widget->padding_bottom) : 0.0F;
    return rounded_up_height(total_height + row_height + inset);
  }
  if ((widget->role == PLAINROOT_UI_WIDGET_CONTAINER || widget->role == PLAINROOT_UI_WIDGET_CAROUSEL) &&
      !widget->children.empty()) {
    if (widget->centered_row) {
      plainroot_ui_rect_v1 bounds{sizeof(bounds), 0, 0, width, 0};
      const auto regions = centered_row_bounds_internal(widget, bounds);
      float height = 0;
      for (size_t index = 0; index < widget->children.size(); ++index)
        height = std::max(height, wrap_height_for_width_internal(
                                      widget->children[index],
                                      regions[index].width));
      return height;
    }
    const uint32_t axis =
        plainroot::ui::widgets::layout_axis_for_width_internal(widget, width);
    const bool horizontal = axis == PLAINROOT_UI_AXIS_HORIZONTAL;
    const float gap = plainroot::ui::widgets::styled_gap_internal(
        widget, widget->spacing);
    if (!horizontal) {
      double height = 0.0;
      size_t visible_children = 0;
      for (const auto* child : widget->children) {
        if (!visible_for_layout(child)) continue;
        height += wrap_height_for_width_internal(child, width);
        if (visible_children != 0) height += gap;
        ++visible_children;
      }
      return rounded_up_height(height);
    }

    std::vector<const plainroot_ui_widget*> visible_children;
    visible_children.reserve(widget->children.size());
    for (const auto* child : widget->children)
      if (visible_for_layout(child)) visible_children.push_back(child);
    if (visible_children.empty()) return 0.0F;
    std::vector<plainroot_ui_linear_item_v1> items(visible_children.size());
    std::vector<plainroot_ui_rect_v1> outputs(visible_children.size());
    for (size_t index = 0; index < visible_children.size(); ++index) {
      const auto* child = visible_children[index];
      items[index].struct_size = sizeof(items[index]);
      items[index].preferred_size = natural_size_internal(child).width;
      items[index].minimum_size = widget->adaptive_axis_fit
          ? adaptive_child_minimum_width_internal(child, items[index].preferred_size)
          : 0.0F;
      items[index].flex_weight = child->flex_weight;
      outputs[index].struct_size = sizeof(outputs[index]);
    }
    plainroot_ui_rect_v1 bounds{};
    bounds.struct_size = sizeof(bounds);
    bounds.width = width;
    if (plainroot_ui_layout_linear_v1(
            PLAINROOT_UI_AXIS_HORIZONTAL, gap, &bounds, items.data(),
            visible_children.size(), outputs.data()) == PLAINROOT_UI_RESULT_OK) {
      float height = 0.0F;
      for (size_t index = 0; index < visible_children.size(); ++index)
        height = std::max(height, wrap_height_for_width_internal(
                                      visible_children[index],
                                      outputs[index].width));
      return height;
    }
  }
  return natural_size_internal(widget).height;
}

float wrap_height_for_width_internal(const plainroot_ui_widget* widget,
                                    float width) {
  if (widget == nullptr ||
      (!widget->presence_visible && !widget->presence_transition_animating))
    return 0.0F;
  const float left = plainroot::ui::widgets::styled_margin_internal(widget, 0, 0);
  const float right = plainroot::ui::widgets::styled_margin_internal(widget, 2, 0);
  const float top = plainroot::ui::widgets::styled_margin_internal(widget, 1, 0);
  const float bottom = plainroot::ui::widgets::styled_margin_internal(widget, 3, 0);
  const float height = rounded_up_height(
      static_cast<double>(std::max(widget->minimum_height,
          wrap_content_height_for_width_internal(
              widget, std::max(0.0F, width - left - right)))) +
      top + bottom);
  return height;
}

}  // namespace plainroot::ui::widgets
