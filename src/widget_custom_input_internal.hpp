#pragma once

#include "widgets_internal.hpp"

namespace plainroot::ui::widgets {

plainroot_ui_result_v1 dispatch_custom_input_internal(
    plainroot_ui_context *context, plainroot_ui_widget *widget,
    const plainroot_ui_event_v1 *event, bool *handled);
plainroot_ui_result_v1 dispatch_custom_text_input_internal(
    plainroot_ui_context *context, plainroot_ui_widget *widget,
    const char *utf8, uint32_t utf8_length, bool *handled);
plainroot_ui_result_v1
dispatch_custom_scroll_internal(plainroot_ui_context *context,
                                plainroot_ui_widget *widget, float delta_x,
                                float delta_y, bool *handled);

} // namespace plainroot::ui::widgets
