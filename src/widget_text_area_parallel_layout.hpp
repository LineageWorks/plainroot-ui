#pragma once

#include "widgets_internal.hpp"

namespace plainroot::ui::widgets {

struct TextLineRange final {
  size_t start = 0;
  size_t length = 0;
};

plainroot_ui_result_v1 append_text_area_line_layouts(
    plainroot_ui_widget* widget, const std::string& text,
    const std::vector<TextLineRange>& ranges,
    std::vector<plainroot_ui_text_line>& lines);
plainroot_ui_result_v1 wrap_text_area_lines(
    plainroot_ui_widget* widget, const std::string& text,
    std::vector<plainroot_ui_text_line>& lines);

}  // namespace plainroot::ui::widgets
