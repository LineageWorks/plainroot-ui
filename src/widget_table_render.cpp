#include "widgets_internal.hpp"

#include <algorithm>
#include <cmath>

namespace {

constexpr float kTableRuleWidth = 1.0F;
constexpr float kMinimumRowHeight = 44.0F;

plainroot_ui_rect_v1 intersect(plainroot_ui_rect_v1 first,
                               const plainroot_ui_rect_v1& second) {
  const float left = std::max(first.x, second.x);
  const float top = std::max(first.y, second.y);
  const float right = std::min(first.x + first.width,
                               second.x + second.width);
  const float bottom = std::min(first.y + first.height,
                                second.y + second.height);
  first.x = left;
  first.y = top;
  first.width = std::max(0.0F, right - left);
  first.height = std::max(0.0F, bottom - top);
  return first;
}

bool emit_rectangle(plainroot_ui_context* context,
                    plainroot_ui_widget* table,
                    plainroot_render_command_list_v2* commands,
                    uint32_t color_role,
                    const plainroot_ui_rect_v1& bounds,
                    float corner_radius = 0.0F) {
  if (bounds.width <= 0.0F || bounds.height <= 0.0F) return true;
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_RECTANGLE;
  std::copy(context->semantic_colors[color_role].begin(),
            context->semantic_colors[color_role].end(), command.base.color);
  command.base.x = bounds.x;
  command.base.y = bounds.y;
  command.base.width = bounds.width;
  command.base.height = bounds.height;
  command.base.corner_radius = corner_radius;
  command.base.has_clip = 1;
  command.base.clip_x = table->bounds.x;
  command.base.clip_y = table->bounds.y;
  command.base.clip_width = table->bounds.width;
  command.base.clip_height = table->bounds.height;
  if (context->has_active_clip) {
    const auto clip = intersect(
        plainroot_ui_rect_v1{sizeof(plainroot_ui_rect_v1), table->bounds.x,
                             table->bounds.y, table->bounds.width,
                             table->bounds.height},
        context->active_clip);
    if (clip.width <= 0.0F || clip.height <= 0.0F) return true;
    command.base.clip_x = clip.x;
    command.base.clip_y = clip.y;
    command.base.clip_width = clip.width;
    command.base.clip_height = clip.height;
  }
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_cell_text(plainroot_ui_context* context,
                    plainroot_ui_widget* table,
                    plainroot_render_command_list_v2* commands,
                    const plainroot_ui_table_text_data& text,
                    const plainroot_ui_rect_v1& cell_bounds,
                    uint32_t color_role,
                    float logical_end_inset = 0.0F) {
  if (text.layout == nullptr || text.text.empty()) return true;
  const float horizontal_padding =
      plainroot::ui::widgets::spacing_token_internal(
          context, PLAINROOT_UI_SPACE_3);
  const float text_height = text.metrics.ascent + text.metrics.descent;
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT;
  const auto style = plainroot::ui::widgets::resolve_style_internal(table);
  if ((style.property_mask & PLAINROOT_UI_STYLE_TEXT_COLOR_ROLE) != 0)
    color_role = style.text_color_role;
  std::copy(context->semantic_colors[color_role].begin(),
            context->semantic_colors[color_role].end(), command.base.color);
  const bool rtl =
      plainroot::ui::widgets::text_direction_internal(table) ==
      PLAINROOT_UI_TEXT_RTL;
  command.base.x = rtl
      ? cell_bounds.x + cell_bounds.width - horizontal_padding -
            text.metrics.advance_x
      : cell_bounds.x + horizontal_padding;
  command.base.y = cell_bounds.y + (cell_bounds.height - text_height) * 0.5F +
                   text.metrics.ascent;
  command.layout = text.layout;
  const float clip_left = cell_bounds.x + horizontal_padding +
                          (rtl ? logical_end_inset : 0.0F);
  const float clip_right = cell_bounds.x + cell_bounds.width -
                           horizontal_padding -
                           (rtl ? 0.0F : logical_end_inset);
  plainroot_ui_rect_v1 clip{sizeof(plainroot_ui_rect_v1), clip_left,
      cell_bounds.y, std::max(0.0F, clip_right - clip_left), cell_bounds.height};
  clip = intersect(clip,
      plainroot_ui_rect_v1{sizeof(plainroot_ui_rect_v1), table->bounds.x,
                           table->bounds.y, table->bounds.width,
                           table->bounds.height});
  if (context->has_active_clip) clip = intersect(clip, context->active_clip);
  if (clip.width <= 0.0F || clip.height <= 0.0F) return true;
  command.base.has_clip = 1;
  command.base.clip_x = clip.x;
  command.base.clip_y = clip.y;
  command.base.clip_width = clip.width;
  command.base.clip_height = clip.height;
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_sort_chip(plainroot_ui_context* context,
                    plainroot_ui_widget* table,
                    plainroot_render_command_list_v2* commands,
                    uint32_t column,
                    const plainroot_ui_rect_v1& cell_bounds) {
  const float size = std::min(28.0F, cell_bounds.height - 8.0F);
  if (size <= 0.0F) return true;
  const float inset = plainroot::ui::widgets::spacing_token_internal(
      context, PLAINROOT_UI_SPACE_3);
  const bool rtl = plainroot::ui::widgets::text_direction_internal(table) ==
                   PLAINROOT_UI_TEXT_RTL;
  const plainroot_ui_rect_v1 chip_bounds{
      sizeof(plainroot_ui_rect_v1),
      rtl ? cell_bounds.x + inset
          : cell_bounds.x + cell_bounds.width - inset - size,
      cell_bounds.y + (cell_bounds.height - size) * 0.5F, size, size};
  const bool selected = column == table->table_sort_column;
  const uint32_t chip_color = selected
      ? PLAINROOT_UI_COLOR_PRIMARY_CONTAINER_V3
      : PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGHEST_V3;
  const uint32_t arrow_color = selected
      ? PLAINROOT_UI_COLOR_ON_PRIMARY_CONTAINER_V3
      : PLAINROOT_UI_COLOR_ON_SURFACE_V3;
  if (!emit_rectangle(context, table, commands, chip_color, chip_bounds,
                      std::min(8.0F, size * 0.3F)))
    return false;

  const auto& arrow = table->table_sort_column == column &&
                              table->table_sort_direction ==
                                  PLAINROOT_UI_TABLE_SORT_DESCENDING
      ? table->table_sort_descending_text
      : table->table_sort_ascending_text;
  if (arrow.layout == nullptr || arrow.text.empty()) return true;
  const float text_height = arrow.metrics.ascent + arrow.metrics.descent;
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT;
  std::copy(context->semantic_colors[arrow_color].begin(),
            context->semantic_colors[arrow_color].end(), command.base.color);
  command.base.x = chip_bounds.x + (chip_bounds.width - arrow.metrics.advance_x) *
                                     0.5F;
  command.base.y = chip_bounds.y + (chip_bounds.height - text_height) * 0.5F +
                   arrow.metrics.ascent;
  auto clip = intersect(
      chip_bounds,
      plainroot_ui_rect_v1{sizeof(plainroot_ui_rect_v1), table->bounds.x,
                           table->bounds.y, table->bounds.width,
                           table->bounds.height});
  if (context->has_active_clip) clip = intersect(clip, context->active_clip);
  if (clip.width <= 0.0F || clip.height <= 0.0F) return true;
  command.base.has_clip = 1;
  command.base.clip_x = clip.x;
  command.base.clip_y = clip.y;
  command.base.clip_width = clip.width;
  command.base.clip_height = clip.height;
  command.layout = arrow.layout;
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

}  // namespace

namespace plainroot::ui::widgets {

float table_row_height_internal(const plainroot_ui_widget* table) {
  if (table == nullptr || table->owner == nullptr) return kMinimumRowHeight;
  return std::max(kMinimumRowHeight,
                  std::ceil(table->owner->theme.font_size * 1.5F));
}

std::vector<float> table_column_widths_internal(
    const plainroot_ui_widget* table, float available_width) {
  std::vector<float> widths;
  if (table == nullptr || table->owner == nullptr) return widths;
  (void)ensure_table_text_direction_internal(table);
  widths.reserve(table->table_columns.size());
  const float horizontal_padding = 2.0F * spacing_token_internal(
      table->owner, PLAINROOT_UI_SPACE_3);
  double natural_total = 0.0;
  double total_weight = 0.0;
  for (const auto& column : table->table_columns) {
    float width = column.header.metrics.advance_x;
    for (const auto& row : table->table_rows)
      width = std::max(width, row.cells[widths.size()].metrics.advance_x);
    width = std::max(0.0F, width) + horizontal_padding;
    if (table->table_sort_changed != nullptr) {
      const float chip_reserve = std::min(
          28.0F, table_row_height_internal(table) - 8.0F);
      width += chip_reserve + spacing_token_internal(
          table->owner, PLAINROOT_UI_SPACE_2);
    }
    widths.push_back(width);
    natural_total += width;
    total_weight += column.width_weight;
  }
  const double rules = table->table_columns.empty()
      ? 0.0
      : kTableRuleWidth * static_cast<double>(table->table_columns.size() - 1);
  const double extra = std::max(0.0,
      static_cast<double>(available_width) - natural_total - rules);
  if (extra > 0.0 && total_weight > 0.0) {
    for (size_t index = 0; index < widths.size(); ++index) {
      const double share = extra * table->table_columns[index].width_weight /
                           total_weight;
      widths[index] += static_cast<float>(share);
    }
  }
  return widths;
}

plainroot_ui_natural_size table_natural_size_internal(
    const plainroot_ui_widget* table) {
  if (table == nullptr || table->owner == nullptr) return {};
  const auto widths = table_column_widths_internal(table, 0.0F);
  float width = widths.empty() ? 0.0F :
      kTableRuleWidth * static_cast<float>(widths.size() - 1);
  for (const float column_width : widths) width += column_width;
  const float row_height = table_row_height_internal(table);
  const float row_count = static_cast<float>(table->table_rows.size() + 1);
  return {width, row_count * row_height + row_count * kTableRuleWidth};
}

bool emit_table_widget_internal(plainroot_ui_context* context,
                                plainroot_ui_widget* table,
                                plainroot_render_command_list_v2* commands) {
  if (context == nullptr || table == nullptr || commands == nullptr) return false;
  if (ensure_table_text_direction_internal(table) != PLAINROOT_UI_RESULT_OK)
    return false;
  const auto widths = table_column_widths_internal(table, table->bounds.width);
  const float row_height = table_row_height_internal(table);
  const float rule = kTableRuleWidth;
  const bool rtl = text_direction_internal(table) == PLAINROOT_UI_TEXT_RTL;
  const auto row_bounds = [&](size_t row) {
    const float y = table->bounds.y +
                    static_cast<float>(row) * (row_height + rule);
    return plainroot_ui_rect_v1{sizeof(plainroot_ui_rect_v1), table->bounds.x,
                                y, table->bounds.width, row_height};
  };

  if (!emit_rectangle(context, table, commands,
                      PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGH_V3,
                      row_bounds(0)))
    return false;
  float x = rtl
      ? table->bounds.x + table->bounds.width : table->bounds.x;
  for (size_t column = 0; column < widths.size(); ++column) {
    const float width = widths[column];
    if (rtl) x -= width;
    const plainroot_ui_rect_v1 cell{sizeof(plainroot_ui_rect_v1), x,
        table->bounds.y, width, row_height};
    const bool hovered = table->table_hover_column == column;
    const bool keyboard_focused = table->owner->focused == table &&
        !table->owner->pointer_modality &&
        table->table_keyboard_column == column;
    const bool show_chip = table->table_sort_changed != nullptr &&
                           (hovered || keyboard_focused);
    if (hovered && !emit_rectangle(
            context, table, commands,
            PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGHEST_V3, cell))
      return false;
    const float chip_reserve = show_chip
        ? std::min(28.0F, row_height - 8.0F) + spacing_token_internal(
              context, PLAINROOT_UI_SPACE_2)
        : 0.0F;
    const uint32_t header_color =
        column == table->table_sort_column || keyboard_focused
            ? PLAINROOT_UI_COLOR_PRIMARY_V3
            : PLAINROOT_UI_COLOR_ON_SURFACE_V3;
    if (!emit_cell_text(context, table, commands,
                        table->table_columns[column].header, cell,
                        header_color, chip_reserve))
      return false;
    if (show_chip && !emit_sort_chip(
            context, table, commands, static_cast<uint32_t>(column), cell))
      return false;
    if (column == table->table_sort_column || keyboard_focused) {
      const float indicator_height = 2.0F;
      if (!emit_rectangle(
              context, table, commands, PLAINROOT_UI_COLOR_PRIMARY_V3,
              plainroot_ui_rect_v1{sizeof(plainroot_ui_rect_v1), cell.x,
                                   cell.y + cell.height - indicator_height,
                                   cell.width, indicator_height}))
        return false;
    }
    if (!rtl) x += width;
    if (column + 1 < widths.size()) {
      const float rule_x = rtl
          ? x - rule : x;
      if (!emit_rectangle(context, table, commands,
                          PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3,
                          plainroot_ui_rect_v1{sizeof(plainroot_ui_rect_v1),
                              rule_x, table->bounds.y, rule,
                              row_height + rule}))
        return false;
      if (rtl) x -= rule;
      else x += rule;
    }
  }
  if (!emit_rectangle(context, table, commands,
                      PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3,
                      plainroot_ui_rect_v1{sizeof(plainroot_ui_rect_v1),
                          table->bounds.x, table->bounds.y + row_height,
                          table->bounds.width, rule}))
    return false;

  for (size_t row = 0; row < table->table_rows.size(); ++row) {
    const auto bounds = row_bounds(row + 1);
    if ((row % 2) != 0 &&
        !emit_rectangle(context, table, commands,
                        PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3, bounds))
      return false;
    x = rtl
        ? table->bounds.x + table->bounds.width : table->bounds.x;
    for (size_t column = 0; column < widths.size(); ++column) {
      const float width = widths[column];
      if (rtl) x -= width;
      const plainroot_ui_rect_v1 cell{sizeof(plainroot_ui_rect_v1), x,
          bounds.y, width, row_height};
      if (!emit_cell_text(context, table, commands,
                          table->table_rows[row].cells[column], cell,
                          PLAINROOT_UI_COLOR_ON_SURFACE_V3))
        return false;
      if (!rtl) x += width;
      if (column + 1 < widths.size()) {
        const float rule_x = rtl
            ? x - rule : x;
        if (!emit_rectangle(context, table, commands,
                            PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3,
                            plainroot_ui_rect_v1{sizeof(plainroot_ui_rect_v1),
                                rule_x, bounds.y, rule,
                                row_height + rule}))
          return false;
        if (rtl) x -= rule;
        else x += rule;
      }
    }
    if (!emit_rectangle(context, table, commands,
                        PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3,
                        plainroot_ui_rect_v1{sizeof(plainroot_ui_rect_v1),
                            table->bounds.x, bounds.y + row_height,
                            table->bounds.width, rule}))
      return false;
  }

  return table->render_callback == nullptr ||
      table->render_callback(table->callback_data, &table->bounds,
                             &context->theme, commands) != 0;
}

}  // namespace plainroot::ui::widgets
