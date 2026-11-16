#pragma once

#include "widgets_internal.hpp"

namespace plainroot::ui::widgets {

bool text_area_paragraph_summaries_equal_internal(
    const std::vector<plainroot_ui_text_area_paragraph_summary_data>& lhs,
    const std::vector<plainroot_ui_text_area_paragraph_summary_data>& rhs)
    noexcept;

}  // namespace plainroot::ui::widgets
