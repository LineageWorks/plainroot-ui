#pragma once

#include "widgets_internal.hpp"

namespace plainroot::ui::widgets {

struct TextFieldView {
  plainroot_ui_rect_v1 viewport;
  plainroot_render_text_layout* layout;
  const plainroot_render_text_metrics_v1& metrics;
  float origin_x;
  float text_top;
};

TextFieldView text_field_view_internal(const plainroot_ui_widget* field);
size_t text_field_display_offset_internal(const plainroot_ui_widget* field, size_t source);
size_t text_field_source_offset_internal(const plainroot_ui_widget* field, size_t display);
float text_field_caret_x_internal(const plainroot_ui_widget* field, const TextFieldView& view);
void update_text_field_scroll_internal(plainroot_ui_widget* field);
void text_field_drag_scroll_internal(plainroot_ui_widget* field, float x);

}  // namespace plainroot::ui::widgets
