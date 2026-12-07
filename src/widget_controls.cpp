#include "widget_text_area_internal.hpp"
#include "widget_custom_input_internal.hpp"
#include "widgets_internal.hpp"
#include "widget_tree_view_internal.hpp"

#include <plainroot/ui/content.h>

#include <algorithm>
#include <cmath>
#include <new>

namespace {

plainroot_ui_widget* create_labeled_control(plainroot_ui_context* context,
                                          uint32_t role, const char* text,
                                          uint32_t length, float flex) {
  if (context == nullptr || (length != 0 && text == nullptr)) return nullptr;
  try {
    auto* widget = plainroot::ui::widgets::create_widget_internal(context, role,
                                                                  flex);
    if (widget == nullptr) return nullptr;
    if (role == PLAINROOT_UI_WIDGET_BUTTON ||
        role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON ||
        role == PLAINROOT_UI_WIDGET_MENU_ITEM)
      widget->label_text_scale = 14.0F / 16.0F;
    const auto result = plainroot::ui::widgets::set_widget_text_internal(
        widget, std::string(text == nullptr ? "" : text, length));
    return result == PLAINROOT_UI_RESULT_OK ? widget : nullptr;
  } catch (...) {
    return nullptr;
  }
}

void notify(plainroot_ui_widget* widget) {
  auto* group = (widget->role == PLAINROOT_UI_WIDGET_RADIO_BUTTON ||
                 widget->role == PLAINROOT_UI_WIDGET_LIST_BOX_OPTION)
                    ? widget->parent
                    : widget;
  plainroot::ui::widgets::notify_value_changed_internal(group);
}

bool is_utf8_boundary(const std::string& text, size_t offset) {
  return offset <= text.size() &&
         (offset == text.size() ||
          (static_cast<unsigned char>(text[offset]) & 0xc0U) != 0x80U);
}

}  // namespace

namespace plainroot::ui::widgets {

}  // namespace plainroot::ui::widgets

extern "C" {

plainroot_ui_result_v1 plainroot_ui_text_area_set_color_ranges_v1(
    plainroot_ui_widget* text_area, const plainroot_ui_text_color_range_v1* ranges,
    size_t count) {
  if (!text_area || text_area->role != PLAINROOT_UI_WIDGET_TEXT_AREA ||
      (count && !ranges) || count > text_area->text.size())
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  size_t previous_end = 0;
  for (size_t index = 0; index < count; ++index) {
    const auto& range = ranges[index];
    if (range.struct_size != sizeof(range) ||
        range.color_role >= PLAINROOT_UI_COLOR_ROLE_COUNT_V5 ||
        range.begin_utf8_byte < previous_end || range.begin_utf8_byte >= range.end_utf8_byte ||
        !is_utf8_boundary(text_area->text, range.begin_utf8_byte) ||
        !is_utf8_boundary(text_area->text, range.end_utf8_byte))
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    previous_end = range.end_utf8_byte;
  }
  if (!count) {
    text_area->text_area_color_ranges.clear();
    return PLAINROOT_UI_RESULT_OK;
  }
  try {
    std::vector<plainroot_ui_text_color_range_v1> copy(ranges, ranges + count);
    text_area->text_area_color_ranges.swap(copy);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

plainroot_ui_widget* plainroot_ui_text_field_create_v1(
    plainroot_ui_context* context, const char* initial_utf8,
    uint32_t initial_length, const char* placeholder_utf8,
    uint32_t placeholder_length, uint32_t max_bytes, float flex_weight,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  if ((placeholder_length != 0 && placeholder_utf8 == nullptr) ||
      (max_bytes != 0 && initial_length > max_bytes))
    return nullptr;
  auto* widget = create_labeled_control(context, PLAINROOT_UI_WIDGET_TEXT_FIELD,
                                        initial_utf8, initial_length,
                                        flex_weight);
  if (widget == nullptr) return nullptr;
  try {
    widget->placeholder.assign(placeholder_utf8 == nullptr ? ""
                                                             : placeholder_utf8,
                               placeholder_length);
    widget->max_bytes = max_bytes;
    widget->display_metrics = widget->text_metrics;
    widget->cursor = widget->selection_anchor = widget->text.size();
    widget->value_changed = changed;
    widget->callback_data = user_data;
    if (!widget->placeholder.empty()) {
      auto result = plainroot::ui::widgets::make_text_layout(
          context, widget->placeholder, context->text_context,
          &widget->placeholder_layout, &widget->placeholder_metrics);
      if (result != PLAINROOT_UI_RESULT_OK) return nullptr;
    }
    return widget;
  } catch (...) {
    return nullptr;
  }
}

plainroot_ui_widget* plainroot_ui_text_area_create_v1(
    plainroot_ui_context* context, const char* initial_utf8,
    uint32_t initial_length, const char* placeholder_utf8,
    uint32_t placeholder_length, uint32_t max_bytes, uint32_t visible_lines,
    float flex_weight, plainroot_ui_value_changed_fn changed, void* user_data) {
  if (context == nullptr || (initial_length != 0 && initial_utf8 == nullptr) ||
      (placeholder_length != 0 && placeholder_utf8 == nullptr) ||
      (max_bytes != 0 && initial_length > max_bytes) || visible_lines == 0 ||
      visible_lines > 1000)
    return nullptr;
  auto* widget = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_TEXT_AREA, flex_weight);
  if (widget == nullptr) return nullptr;
  try {
    widget->max_bytes = max_bytes;
    widget->visible_lines = visible_lines;
    widget->placeholder.assign(placeholder_utf8 == nullptr ? ""
                                                             : placeholder_utf8,
                               placeholder_length);
    widget->value_changed = changed;
    widget->callback_data = user_data;
    if (widget->placeholder.find('\n') != std::string::npos) return nullptr;
    if (!widget->placeholder.empty()) {
      const auto result = plainroot::ui::widgets::make_text_layout(
          context, widget->placeholder, context->text_context,
          &widget->placeholder_layout, &widget->placeholder_metrics);
      if (result != PLAINROOT_UI_RESULT_OK) return nullptr;
    }
    std::string initial(initial_utf8 == nullptr ? "" : initial_utf8,
                        initial_length);
    if (plainroot::ui::widgets::set_text_area_internal(widget,
                                                       std::move(initial)) !=
        PLAINROOT_UI_RESULT_OK)
      return nullptr;
    widget->cursor = widget->selection_anchor = widget->text.size();
    plainroot::ui::widgets::ensure_text_area_cursor_visible_internal(widget);
    return widget;
  } catch (...) {
    return nullptr;
  }
}

plainroot_ui_widget* plainroot_ui_checkbox_create_v1(
    plainroot_ui_context* context, const char* label_utf8, uint32_t label_length,
    uint32_t checked, float flex_weight,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  if (checked > 1) return nullptr;
  auto* widget = create_labeled_control(context, PLAINROOT_UI_WIDGET_CHECKBOX,
                                        label_utf8, label_length, flex_weight);
  if (widget != nullptr) {
    widget->checked = checked != 0;
    widget->value_changed = changed;
    widget->callback_data = user_data;
  }
  return widget;
}

plainroot_ui_widget* plainroot_ui_radio_group_create_v1(
    plainroot_ui_context* context, float spacing, float flex_weight,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  if (!std::isfinite(spacing) || spacing < 0.0F) return nullptr;
  auto* group = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_RADIO_GROUP, flex_weight);
  if (group != nullptr) {
    group->axis = PLAINROOT_UI_AXIS_VERTICAL;
    group->spacing = spacing;
    group->value_changed = changed;
    group->callback_data = user_data;
  }
  return group;
}

plainroot_ui_widget* plainroot_ui_radio_button_create_v1(
    plainroot_ui_context* context, const char* label_utf8, uint32_t label_length,
    int32_t value, float flex_weight) {
  auto* button = create_labeled_control(context,
                                        PLAINROOT_UI_WIDGET_RADIO_BUTTON,
                                        label_utf8, label_length, flex_weight);
  if (button != nullptr) button->radio_value = value;
  return button;
}

plainroot_ui_widget* plainroot_ui_form_field_create_v1(
    plainroot_ui_context* context, const char* label_utf8,
    uint32_t label_length, const char* description_utf8,
    uint32_t description_length, float spacing, float flex_weight) {
  if ((label_length != 0 && label_utf8 == nullptr) ||
      (description_length != 0 && description_utf8 == nullptr) ||
      !std::isfinite(spacing) || spacing < 0.0F)
    return nullptr;
  auto* field = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_FORM_FIELD, flex_weight);
  if (field == nullptr) return nullptr;
  field->form_label.assign(label_utf8 == nullptr ? "" : label_utf8,
                           label_length);
  field->form_description.assign(
      description_utf8 == nullptr ? "" : description_utf8,
      description_length);
  field->axis = PLAINROOT_UI_AXIS_VERTICAL;
  field->spacing = spacing;
  auto* label = create_labeled_control(context, PLAINROOT_UI_WIDGET_LABEL,
                                        label_utf8, label_length, 0.0F);
  if (label == nullptr ||
      plainroot_ui_widget_add_child_v1(field, label) != PLAINROOT_UI_RESULT_OK)
    return nullptr;
  if (description_length != 0) {
    const bool multiline = field->form_description.contains('\n');
    auto* description = multiline ? plainroot_ui_rich_text_create_v1(context, 0, 0)
        : create_labeled_control(context, PLAINROOT_UI_WIDGET_LABEL, description_utf8, description_length, 0);
    if (description == nullptr ||
        (multiline && plainroot_ui_rich_text_append_v1(description, description_utf8, description_length,
            PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, 0, nullptr, 0, nullptr, nullptr) != PLAINROOT_UI_RESULT_OK)) {
      if (description != nullptr) (void)plainroot_ui_widget_destroy_subtree_v1(description);
      (void)plainroot_ui_widget_destroy_subtree_v1(field);
      return nullptr;
    }
    description->color_role = PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3;
    description->form_supporting_text = true;
    if (plainroot_ui_widget_add_child_v1(field, description) != PLAINROOT_UI_RESULT_OK) {
      (void)plainroot_ui_widget_destroy_subtree_v1(description);
      (void)plainroot_ui_widget_destroy_subtree_v1(field);
      return nullptr;
    }
  }
  return field;
}

plainroot_ui_result_v1 plainroot_ui_text_field_get_text_v1(
    const plainroot_ui_widget* widget, const char** utf8,
    uint32_t* utf8_length) {
  if (widget == nullptr || utf8 == nullptr || utf8_length == nullptr ||
      (widget->role != PLAINROOT_UI_WIDGET_TEXT_FIELD &&
       widget->role != PLAINROOT_UI_WIDGET_TEXT_AREA) ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *utf8 = widget->text.c_str();
  *utf8_length = static_cast<uint32_t>(widget->text.size());
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_text_area_get_selection_v1(
    const plainroot_ui_widget* text_area, size_t* anchor_utf8_byte,
    size_t* cursor_utf8_byte) {
  if (text_area == nullptr || anchor_utf8_byte == nullptr ||
      cursor_utf8_byte == nullptr ||
      text_area->role != PLAINROOT_UI_WIDGET_TEXT_AREA ||
      !plainroot::ui::widgets::owns_widget(text_area->owner, text_area))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *anchor_utf8_byte = text_area->selection_anchor;
  *cursor_utf8_byte = text_area->cursor;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_text_area_get_selection_v2(
    const plainroot_ui_widget* text_area, size_t* anchor_utf8_byte,
    size_t* cursor_utf8_byte, uint32_t* anchor_affinity,
    uint32_t* cursor_affinity) {
  if (text_area == nullptr || anchor_utf8_byte == nullptr ||
      cursor_utf8_byte == nullptr || anchor_affinity == nullptr ||
      cursor_affinity == nullptr ||
      text_area->role != PLAINROOT_UI_WIDGET_TEXT_AREA ||
      !plainroot::ui::widgets::owns_widget(text_area->owner, text_area))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *anchor_utf8_byte = text_area->selection_anchor;
  *cursor_utf8_byte = text_area->cursor;
  *anchor_affinity = text_area->selection_anchor_affinity;
  *cursor_affinity = text_area->cursor_affinity;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_text_area_set_selection_v1(
    plainroot_ui_widget* text_area, size_t anchor_utf8_byte,
    size_t cursor_utf8_byte) {
  return plainroot_ui_text_area_set_selection_v2(
      text_area, anchor_utf8_byte, cursor_utf8_byte,
      PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING,
      PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING);
}

plainroot_ui_result_v1 plainroot_ui_text_area_set_selection_v2(
    plainroot_ui_widget* text_area, size_t anchor_utf8_byte,
    size_t cursor_utf8_byte, uint32_t anchor_affinity,
    uint32_t cursor_affinity) {
  if (text_area == nullptr ||
      text_area->role != PLAINROOT_UI_WIDGET_TEXT_AREA ||
      !plainroot::ui::widgets::owns_widget(text_area->owner, text_area) ||
      !is_utf8_boundary(text_area->text, anchor_utf8_byte) ||
      !is_utf8_boundary(text_area->text, cursor_utf8_byte) ||
      (anchor_affinity != PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING &&
       anchor_affinity != PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING) ||
      (cursor_affinity != PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING &&
       cursor_affinity != PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool changed = text_area->selection_anchor != anchor_utf8_byte ||
                       text_area->cursor != cursor_utf8_byte;
  text_area->selection_anchor = anchor_utf8_byte;
  text_area->cursor = cursor_utf8_byte;
  text_area->selection_anchor_affinity = anchor_affinity;
  text_area->cursor_affinity = cursor_affinity;
  plainroot::ui::widgets::text_area_reset_preferred_x_internal(text_area);
  plainroot::ui::widgets::ensure_text_area_cursor_visible_internal(text_area);
  plainroot::ui::widgets::mark_dirty(text_area->owner);
  if (changed && text_area->text_area_selection_changed) {
    plainroot::ui::widgets::context_operation_scope operation(text_area->owner);
    text_area->text_area_selection_changed(text_area->text_area_selection_data,
                                           text_area);
  }
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_text_area_set_selection_callback_v1(
    plainroot_ui_widget* text_area, plainroot_ui_value_changed_fn changed,
    void* user_data) {
  if (text_area == nullptr || text_area->role != PLAINROOT_UI_WIDGET_TEXT_AREA ||
      !plainroot::ui::widgets::owns_widget(text_area->owner, text_area))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  text_area->text_area_selection_changed = changed;
  text_area->text_area_selection_data = user_data;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_checkbox_get_checked_v1(
    const plainroot_ui_widget* widget, uint32_t* checked) {
  if (widget == nullptr || checked == nullptr ||
      widget->role != PLAINROOT_UI_WIDGET_CHECKBOX ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *checked = widget->checked ? 1u : 0u;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_checkbox_set_checked_v1(
    plainroot_ui_widget* widget, uint32_t checked) {
  if (widget == nullptr || checked > 1 ||
      widget->role != PLAINROOT_UI_WIDGET_CHECKBOX ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (widget->checked != (checked != 0)) {
    widget->checked = checked != 0;
    notify(widget);
    plainroot::ui::widgets::mark_dirty(widget->owner);
  }
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_radio_group_get_value_v1(
    const plainroot_ui_widget* group, int32_t* value, uint32_t* has_value) {
  if (group == nullptr || value == nullptr || has_value == nullptr ||
      (group->role != PLAINROOT_UI_WIDGET_RADIO_GROUP &&
       group->role != PLAINROOT_UI_WIDGET_LIST_BOX) ||
      !plainroot::ui::widgets::owns_widget(group->owner, group))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *value = group->selected_value;
  *has_value = group->has_selected_value ? 1u : 0u;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_radio_group_set_value_v1(
    plainroot_ui_widget* group, int32_t value) {
  if (group == nullptr ||
      (group->role != PLAINROOT_UI_WIDGET_RADIO_GROUP &&
       group->role != PLAINROOT_UI_WIDGET_LIST_BOX) ||
      !plainroot::ui::widgets::owns_widget(group->owner, group))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  bool found = false;
  for (const auto* child : group->children)
    found |= (child->role == PLAINROOT_UI_WIDGET_RADIO_BUTTON ||
              child->role == PLAINROOT_UI_WIDGET_LIST_BOX_OPTION) &&
             child->radio_value == value;
  if (!found) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (!group->has_selected_value || group->selected_value != value) {
    group->selected_value = value;
    group->has_selected_value = true;
    notify(group);
    plainroot::ui::widgets::mark_dirty(group->owner);
  }
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_text_area_get_line_numbers_v1(
    const plainroot_ui_widget* text_area, uint32_t* enabled) {
  if (text_area == nullptr || enabled == nullptr ||
      text_area->role != PLAINROOT_UI_WIDGET_TEXT_AREA ||
      !plainroot::ui::widgets::owns_widget(text_area->owner, text_area))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *enabled = text_area->text_area_line_numbers ? 1U : 0U;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_text_area_set_line_numbers_v1(
    plainroot_ui_widget* text_area, uint32_t enabled) {
  if (text_area == nullptr || enabled > 1 ||
      text_area->role != PLAINROOT_UI_WIDGET_TEXT_AREA ||
      !plainroot::ui::widgets::owns_widget(text_area->owner, text_area))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool show = enabled != 0;
  if (text_area->text_area_line_numbers == show)
    return PLAINROOT_UI_RESULT_OK;
  text_area->text_area_line_numbers = show;
  if (show) {
    const auto result =
        plainroot::ui::widgets::ensure_text_area_line_number_layouts_internal(
            text_area);
    if (result != PLAINROOT_UI_RESULT_OK) {
      text_area->text_area_line_numbers = false;
      plainroot::ui::widgets::reset_text_area_line_number_layouts_internal(
          text_area);
      return result;
    }
  } else {
    plainroot::ui::widgets::reset_text_area_line_number_layouts_internal(
        text_area);
  }
  plainroot::ui::widgets::mark_dirty(text_area->owner);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_text_area_set_wrap_column_v1(
    plainroot_ui_widget* text_area, uint32_t column) {
  uint32_t previous = 0;
  if (column > 1000 ||
      plainroot_ui_text_area_get_wrap_column_v1(text_area, &previous) != PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (previous != column) {
    text_area->text_area_wrap_column = column;
    plainroot::ui::widgets::mark_dirty(text_area->owner);
  }
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_text_area_get_wrap_column_v1(
    const plainroot_ui_widget* text_area, uint32_t* column) {
  if (text_area == nullptr || column == nullptr ||
      text_area->role != PLAINROOT_UI_WIDGET_TEXT_AREA ||
      !plainroot::ui::widgets::owns_widget(text_area->owner, text_area))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *column = text_area->text_area_wrap_column;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_text_area_scroll_wrapped_rows_v1(
    plainroot_ui_widget* text_area, int32_t rows, uint32_t* moved) {
  uint32_t column = 0;
  if (moved == nullptr ||
      plainroot_ui_text_area_get_wrap_column_v1(text_area, &column) != PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const auto& lines = text_area->text_lines;
  *moved = !lines.empty() && lines.size() > lines.back().logical_number &&
      plainroot::ui::widgets::text_area_scroll_rows_internal(text_area, rows);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_context_insert_text_v1(
    plainroot_ui_context* context, const char* utf8, uint32_t utf8_length) {
  if (context == nullptr || (utf8_length != 0 && utf8 == nullptr))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot::ui::widgets::context_operation_scope operation(context);
  try {
    if (plainroot::ui::widgets::popup_handle_text_internal(context, utf8, utf8_length) ||
        plainroot::ui::widgets::tree_view_handle_text_internal(context, utf8, utf8_length))
      return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
  auto* field = context->focused;
  if (field != nullptr && field->text_input_callback != nullptr) {
    bool handled = false;
    const auto result = plainroot::ui::widgets::
        dispatch_custom_text_input_internal(context, field, utf8,
                                             utf8_length, &handled);
    if (result != PLAINROOT_UI_RESULT_OK || handled) return result;
  }
  if (field == nullptr ||
      (field->role != PLAINROOT_UI_WIDGET_TEXT_FIELD &&
       field->role != PLAINROOT_UI_WIDGET_TEXT_AREA))
    return PLAINROOT_UI_RESULT_OK;
  try {
    const size_t begin = std::min(field->cursor, field->selection_anchor);
    const size_t end = std::max(field->cursor, field->selection_anchor);
    const size_t new_size = field->text.size() - (end - begin) + utf8_length;
    if (field->max_bytes != 0 && new_size > field->max_bytes)
      return PLAINROOT_UI_RESULT_OK;
    std::string next = field->text;
    next.replace(begin, end - begin, utf8 == nullptr ? "" : utf8,
                 utf8_length);
    const auto result = field->role == PLAINROOT_UI_WIDGET_TEXT_AREA
        ? plainroot::ui::widgets::set_text_area_internal(field,
                                                          std::move(next))
        : plainroot::ui::widgets::set_widget_text_internal(field, next);
    if (result != PLAINROOT_UI_RESULT_OK) return result;
    field->cursor = field->selection_anchor = begin + utf8_length;
    if (field->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
      field->cursor_affinity =
          PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING;
      field->selection_anchor_affinity = field->cursor_affinity;
      plainroot::ui::widgets::text_area_reset_preferred_x_internal(field);
    }
    plainroot::ui::widgets::ensure_text_area_cursor_visible_internal(field);
    plainroot::ui::widgets::notify_value_changed_internal(field);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

}  // extern "C"
