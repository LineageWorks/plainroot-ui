#pragma once

#include "widgets_internal.hpp"

namespace plainroot::ui::widgets {

plainroot_ui_result_v1 rebuild_rich_text_internal(plainroot_ui_widget* widget,
                                                 float width);
size_t rich_text_cursor_from_xy_internal(const plainroot_ui_widget* widget,
                                         float x, float y);
bool rich_text_cursor_rtl_internal(const plainroot_ui_widget* widget);
size_t rich_text_line_index_internal(const plainroot_ui_widget* widget,
                                     size_t cursor);
void rich_text_line_bounds_internal(const plainroot_ui_widget* widget,
                                    size_t line_index, size_t* begin,
                                    size_t* end);
bool rich_text_link_fragment_internal(const plainroot_ui_widget* widget, size_t index,
                                      size_t& link_start, plainroot_ui_rect_v1& bounds);
size_t rich_text_link_at_internal(const plainroot_ui_widget* widget, float x,
                                  float y);
bool rich_text_activate_link_internal(plainroot_ui_widget* widget,
                                     size_t run_index);

}  // namespace plainroot::ui::widgets
