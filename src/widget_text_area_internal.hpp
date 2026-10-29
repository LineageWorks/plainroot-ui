#pragma once

#include "widgets_internal.hpp"

namespace plainroot::ui::widgets {

bool ensure_text_line_caret_map_internal(plainroot_ui_text_line* line);
bool text_line_caret_stop_internal(plainroot_ui_text_line* line,
                                   size_t byte_offset, uint32_t affinity,
                                   plainroot_render_text_caret_stop_v1* stop);

size_t text_area_cursor_from_xy_internal(plainroot_ui_widget* widget, float x,
                                         float y, uint32_t* affinity);
size_t text_area_line_at_y_internal(const plainroot_ui_widget* widget, float y);
void text_area_auto_scroll_internal(plainroot_ui_widget* widget, float y);
void text_area_line_bounds_internal(const plainroot_ui_widget* widget,
                                    size_t line_index, size_t* begin,
                                    size_t* end);
size_t text_area_line_index_for_cursor_internal(
    const plainroot_ui_widget* widget, size_t cursor);
void text_area_move_horizontal_internal(plainroot_ui_widget* widget, bool right,
                                        bool extend_selection);
void text_area_move_vertical_internal(plainroot_ui_widget* widget, bool down,
                                      bool extend_selection);
size_t text_area_previous_grapheme_internal(plainroot_ui_widget* widget);
size_t text_area_next_grapheme_internal(plainroot_ui_widget* widget);
void text_area_reset_preferred_x_internal(plainroot_ui_widget* widget);
plainroot_ui_result_v1 ensure_text_area_line_number_layouts_internal(
    plainroot_ui_widget* widget);
void reset_text_area_line_number_layouts_internal(
    plainroot_ui_widget* widget) noexcept;
float text_area_line_number_gutter_width_internal(
    const plainroot_ui_widget* widget) noexcept;
const plainroot_ui_line_number_layout* text_area_line_number_layout_internal(
    const plainroot_ui_widget* widget, size_t line_index) noexcept;

}  // namespace plainroot::ui::widgets
