#pragma once

#include "widgets_internal.hpp"

#include <algorithm>

namespace plainroot::ui::widgets {

/* Lines without tabs keep source/display offsets identical and do not need
 * byte-sized mapping tables. Tab-expanded lines retain explicit maps. */
inline size_t text_line_display_length_internal(
    const plainroot_ui_text_line& line) noexcept {
  return line.source_to_display.empty() ? line.length
                                       : line.display_text.size();
}

inline size_t text_line_source_to_display_internal(
    const plainroot_ui_text_line& line, size_t source_offset) noexcept {
  source_offset = std::min(source_offset, line.length);
  return line.source_to_display.empty()
             ? source_offset
             : line.source_to_display[source_offset];
}

inline size_t text_line_display_to_source_internal(
    const plainroot_ui_text_line& line, size_t display_offset) noexcept {
  display_offset = std::min(display_offset,
                            text_line_display_length_internal(line));
  return line.display_to_source.empty()
             ? display_offset
             : line.display_to_source[display_offset];
}

inline bool text_line_display_boundary_internal(
    const plainroot_ui_text_line& line, size_t display_offset) noexcept {
  return line.display_source_boundary.empty() ||
         (display_offset < line.display_source_boundary.size() &&
          line.display_source_boundary[display_offset]);
}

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
struct TextAreaView {
  plainroot_ui_rect_v1 area;
  plainroot_ui_rect_v1 text_clip;
  float outline;
  float line_number_gutter;
  float line_number_x;
  float line_height;
  size_t first_line;
  size_t last_line;
  bool rtl;

  float line_x(float advance) const {
    return text_clip.x + (rtl ? std::max(0.0F, text_clip.width - advance) : 0.0F);
  }
};

TextAreaView text_area_view_internal(const plainroot_ui_widget* widget);
size_t text_area_visible_rows_internal(const plainroot_ui_widget* widget);
bool text_area_scroll_rows_internal(plainroot_ui_widget* widget, int32_t rows);
plainroot_ui_result_v1 reflow_text_area_internal(plainroot_ui_widget* widget);
void text_area_move_horizontal_internal(plainroot_ui_widget* widget, bool right,
                                        bool extend_selection);
void text_area_move_vertical_internal(plainroot_ui_widget* widget, bool down,
                                      bool extend_selection, size_t rows = 1);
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
