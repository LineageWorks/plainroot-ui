#include "widget_text_field_internal.hpp"

#include <algorithm>
#include <cmath>
#include <new>

namespace plainroot::ui::widgets {
namespace {

bool masked_field(const plainroot_ui_widget* field) {
  return field->field_mode == 2 && field->display_layout != nullptr;
}

float scroll_direction(const plainroot_ui_widget* field) {
  return text_direction_internal(field) == PLAINROOT_UI_TEXT_RTL ? 1.0F : -1.0F;
}

void set_field_scroll(plainroot_ui_widget* field, float offset) {
  if (field->text_field_scroll_x == offset) return;
  field->text_field_scroll_x = offset;
  if (field->field_mode != 2)
    queue_accessibility_change_internal(field->owner, field->accessibility_id,
                                       PLAINROOT_UI_ACCESSIBILITY_CHANGE_VALUE);
}

float maximum_scroll(const plainroot_ui_widget* field, const TextFieldView& view) {
  // Keep a caret-width of room at an overflowing line's far edge.
  const float advance = std::abs(view.metrics.advance_x);
  if (advance <= view.viewport.width) return 0.0F;
  return advance - view.viewport.width + std::max(1.0F, field->owner->theme.focus_width);
}

}  // namespace

TextFieldView text_field_view_internal(const plainroot_ui_widget* field) {
  const float padding = spacing_token_internal(field->owner, PLAINROOT_UI_SPACE_4);
  const float border = std::max(2.0F, field->owner->theme.focus_width);
  const float left = std::max(border, styled_padding_internal(field, 0, padding));
  const float right = std::max(border, styled_padding_internal(field, 2, padding));
  const plainroot_ui_rect_v1 viewport{sizeof(viewport), field->bounds.x + left,
      field->bounds.y + border, std::max(0.0F, field->bounds.width - left - right),
      std::max(0.0F, field->bounds.height - 2.0F * border)};
  const bool masked = masked_field(field);
  const auto& metrics = masked ? field->display_metrics : field->text_metrics;
  const float direction = scroll_direction(field);
  const float leading = direction > 0.0F
      ? viewport.x + viewport.width - std::abs(metrics.advance_x) : viewport.x;
  const float height = metrics.ascent + metrics.descent + metrics.line_gap;
  return {viewport, masked ? field->display_layout : field->text_layout,
          metrics, leading + direction * field->text_field_scroll_x,
          field->bounds.y + (field->bounds.height - height) * 0.5F};
}

size_t text_field_display_offset_internal(const plainroot_ui_widget* field, size_t source) {
  source = std::min(source, field->text.size());
  if (!masked_field(field)) return source;
  size_t bullets = 0;
  for (size_t i = 0; i < source; ++i)
    if ((static_cast<unsigned char>(field->text[i]) & 0xc0U) != 0x80U) ++bullets;
  return bullets * 3;
}

size_t text_field_source_offset_internal(const plainroot_ui_widget* field, size_t display) {
  if (!masked_field(field)) return std::min(display, field->text.size());
  size_t bullets = display / 3;
  for (size_t i = 0; i < field->text.size(); ++i) {
    if ((static_cast<unsigned char>(field->text[i]) & 0xc0U) == 0x80U) continue;
    if (bullets == 0) return i;
    --bullets;
  }
  return field->text.size();
}

float text_field_caret_x_internal(const plainroot_ui_widget* field, const TextFieldView& view) {
  return view.origin_x + text_layout_cursor_x_internal(
      view.layout, text_field_display_offset_internal(field, field->cursor),
      text_field_display_offset_internal(field, field->text.size()), field->cursor_affinity);
}

void update_text_field_scroll_internal(plainroot_ui_widget* field) {
  const auto view = text_field_view_internal(field);
  const auto maximum = maximum_scroll(field, view);
  if (field->owner->focused != field || maximum == 0.0F || view.viewport.width <= 0.0F) {
    set_field_scroll(field, 0.0F);
    return;
  }
  const float caret_width = std::max(1.0F, field->owner->theme.focus_width);
  const float caret_x = text_field_caret_x_internal(field, view);
  const float desired = std::clamp(caret_x, view.viewport.x,
      view.viewport.x + std::max(0.0F, view.viewport.width - caret_width));
  set_field_scroll(field, std::clamp(
      field->text_field_scroll_x + (desired - caret_x) * scroll_direction(field),
      0.0F, maximum));
}

void text_field_drag_scroll_internal(plainroot_ui_widget* field, float x) {
  const auto view = text_field_view_internal(field);
  const float edge = std::clamp(x, view.viewport.x, view.viewport.x + view.viewport.width);
  set_field_scroll(field, std::clamp(
      field->text_field_scroll_x + (edge - x) * scroll_direction(field),
      0.0F, maximum_scroll(field, view)));
}

}  // namespace plainroot::ui::widgets

extern "C" plainroot_ui_result_v1 plainroot_ui_text_field_set_submit_callback_v1(
    plainroot_ui_widget* widget, plainroot_ui_value_changed_fn submitted, void* user_data) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_TEXT_FIELD ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (widget->owner->keyboard_pressed == widget &&
      widget->owner->keyboard_pressed_key == PLAINROOT_UI_KEY_ENTER) {
    widget->owner->keyboard_pressed = nullptr;
    widget->owner->keyboard_pressed_key = 0;
    plainroot::ui::widgets::mark_dirty(widget->owner);
  }
  widget->text_submitted = submitted;
  widget->text_submit_data = submitted ? user_data : nullptr;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_context_get_selection_v1(
    plainroot_ui_context* context, const char** utf8,
    uint32_t* utf8_length) {
  if (context == nullptr || utf8 == nullptr || utf8_length == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *utf8 = "";
  *utf8_length = 0;
  try {
    context->selected_text.clear();
    const auto* focused = context->focused;
    if (focused == nullptr || focused->field_mode == 2 ||
        (focused->role != PLAINROOT_UI_WIDGET_TEXT_FIELD &&
         focused->role != PLAINROOT_UI_WIDGET_TEXT_AREA &&
         focused->role != PLAINROOT_UI_WIDGET_RICH_TEXT))
      return PLAINROOT_UI_RESULT_OK;
    const size_t begin = std::min(
        std::min(focused->cursor, focused->selection_anchor), focused->text.size());
    const size_t end = std::min(
        std::max(focused->cursor, focused->selection_anchor), focused->text.size());
    if (begin == end) return PLAINROOT_UI_RESULT_OK;
    context->selected_text.assign(focused->text, begin, end - begin);
    if (context->selected_text.size() > UINT32_MAX)
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    *utf8 = context->selected_text.c_str();
    *utf8_length = static_cast<uint32_t>(context->selected_text.size());
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}
