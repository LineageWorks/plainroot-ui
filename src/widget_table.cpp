#include "widgets_internal.hpp"

#include <cmath>
#include <limits>
#include <new>

namespace {

constexpr uint32_t kMaximumTableColumns = 64;

void destroy_columns(std::vector<plainroot_ui_table_column_data>& columns) {
  for (auto& column : columns)
    plainroot_render_text_layout_destroy(column.header.layout);
  columns.clear();
}

void destroy_rows(std::vector<plainroot_ui_table_row_data>& rows) {
  for (auto& row : rows)
    for (auto& cell : row.cells)
      plainroot_render_text_layout_destroy(cell.layout);
  rows.clear();
}

}  // namespace

namespace plainroot::ui::widgets {

plainroot_ui_result_v1 ensure_table_text_direction_internal(
    const plainroot_ui_widget* table) {
  if (table == nullptr || table->role != PLAINROOT_UI_WIDGET_TABLE ||
      table->owner == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const uint32_t direction = text_direction_internal(table);
  auto refresh = [table, direction](plainroot_ui_table_text_data& text) {
    if (text.layout_direction == direction) return PLAINROOT_UI_RESULT_OK;
    plainroot_render_text_layout* layout = nullptr;
    plainroot_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    const auto result = make_text_layout(
        table->owner, text.text, table->owner->text_context, &layout, &metrics,
        direction);
    if (result != PLAINROOT_UI_RESULT_OK) return result;
    plainroot_render_text_layout_destroy(text.layout);
    text.layout = layout;
    text.metrics = metrics;
    text.layout_direction = direction;
    return PLAINROOT_UI_RESULT_OK;
  };
  auto* mutable_table = const_cast<plainroot_ui_widget*>(table);
  for (auto& column : mutable_table->table_columns) {
    const auto result = refresh(column.header);
    if (result != PLAINROOT_UI_RESULT_OK) return result;
  }
  for (auto* arrow : {&mutable_table->table_sort_ascending_text,
                      &mutable_table->table_sort_descending_text}) {
    if (arrow->layout == nullptr && arrow->text.empty()) continue;
    const auto result = refresh(*arrow);
    if (result != PLAINROOT_UI_RESULT_OK) return result;
  }
  for (auto& row : mutable_table->table_rows) {
    for (auto& cell : row.cells) {
      const auto result = refresh(cell);
      if (result != PLAINROOT_UI_RESULT_OK) return result;
    }
  }
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_rect_v1 table_column_bounds_internal(
    const plainroot_ui_widget* table, uint32_t column) {
  if (table == nullptr || table->role != PLAINROOT_UI_WIDGET_TABLE ||
      column >= table->table_columns.size())
    return {};
  const auto widths = table_column_widths_internal(table, table->bounds.width);
  if (widths.size() != table->table_columns.size()) return {};
  float x = table->bounds.x;
  if (text_direction_internal(table) == PLAINROOT_UI_TEXT_RTL) {
    x += table->bounds.width;
    for (uint32_t index = 0; index <= column; ++index) {
      x -= widths[index];
      if (index == column)
        return {sizeof(plainroot_ui_rect_v1), x, table->bounds.y,
                widths[index], table_row_height_internal(table)};
      x -= 1.0F;
    }
  } else {
    for (uint32_t index = 0; index <= column; ++index) {
      if (index == column)
        return {sizeof(plainroot_ui_rect_v1), x, table->bounds.y,
                widths[index], table_row_height_internal(table)};
      x += widths[index] + 1.0F;
    }
  }
  return {};
}

bool table_header_has_keyboard_focus_internal(
    const plainroot_ui_widget* table, size_t column) {
  return table->owner->focused == table && !table->owner->pointer_modality &&
         table->table_keyboard_column == column;
}

uint32_t table_column_at_internal(const plainroot_ui_widget* table, float x,
                                  float y) {
  if (table == nullptr || table->table_sort_changed == nullptr ||
      y < table->bounds.y ||
      y >= table->bounds.y + table_row_height_internal(table))
    return kTableNoColumn;
  const auto widths = table_column_widths_internal(table, table->bounds.width);
  const bool rtl = text_direction_internal(table) == PLAINROOT_UI_TEXT_RTL;
  float cell_x = rtl ? table->bounds.x + table->bounds.width
                     : table->bounds.x;
  for (uint32_t index = 0; index < widths.size(); ++index) {
    if (rtl) cell_x -= widths[index];
    if (x >= cell_x && x < cell_x + widths[index]) return index;
    if (rtl)
      cell_x -= 1.0F;
    else
      cell_x += widths[index] + 1.0F;
  }
  return kTableNoColumn;
}

bool table_sort_chip_contains_internal(const plainroot_ui_widget* table,
                                       uint32_t column, float x, float y) {
  if (table == nullptr || table->table_sort_changed == nullptr ||
      column >= table->table_columns.size())
    return false;
  const auto cell = table_column_bounds_internal(table, column);
  const float size = std::min(28.0F, cell.height - 8.0F);
  if (size <= 0.0F) return false;
  const float inset = spacing_token_internal(table->owner, PLAINROOT_UI_SPACE_3);
  const bool rtl = text_direction_internal(table) == PLAINROOT_UI_TEXT_RTL;
  const float chip_x = rtl ? cell.x + inset : cell.x + cell.width - inset - size;
  const float chip_y = cell.y + (cell.height - size) * 0.5F;
  return x >= chip_x && x < chip_x + size && y >= chip_y &&
         y < chip_y + size;
}

void update_table_header_hover_internal(plainroot_ui_context* context,
                                        float x, float y) {
  if (context == nullptr) return;
  bool changed = false;
  for (const auto& owned : context->widgets) {
    auto* table = owned.get();
    if (table->role != PLAINROOT_UI_WIDGET_TABLE ||
        table->table_sort_changed == nullptr)
      continue;
    const uint32_t hovered = table_column_at_internal(table, x, y);
    if (table->table_hover_column != hovered) {
      table->table_hover_column = hovered;
      changed = true;
    }
  }
  if (changed) mark_dirty(context);
}

bool table_handle_input_internal(plainroot_ui_context* context,
                                 plainroot_ui_widget* table,
                                 const plainroot_ui_event_v1* event) {
  if (context == nullptr || table == nullptr || event == nullptr ||
      table->role != PLAINROOT_UI_WIDGET_TABLE ||
      table->table_sort_changed == nullptr)
    return false;

  const auto notify = [table](uint32_t column, uint32_t direction) {
    table->table_sort_column = column;
    table->table_sort_direction = direction;
    table->table_keyboard_column = column;
    try {
      table->table_sort_changed(table->table_sort_user_data, table, column,
                                direction);
    } catch (...) {
      // A consumer callback must not unwind through the C UI API.
    }
  };

  if (event->type == PLAINROOT_UI_EVENT_FOCUS_LOST) {
    table->table_pressed_column = kTableNoColumn;
    table->table_pressed_sort_chip = false;
    table->table_keyboard_pressed_key = 0;
    table->table_hover_column = kTableNoColumn;
    return false;
  }

  if (event->type == PLAINROOT_UI_EVENT_POINTER_DOWN) {
    const uint32_t column = table_column_at_internal(table, event->x, event->y);
    if (column == kTableNoColumn) return false;
    table->table_pressed_column = column;
    table->table_pressed_sort_chip =
        table_sort_chip_contains_internal(table, column, event->x, event->y);
    table->table_keyboard_column = column;
    return true;
  }

  if (event->type == PLAINROOT_UI_EVENT_POINTER_UP) {
    const uint32_t pressed_column = table->table_pressed_column;
    const bool pressed_chip = table->table_pressed_sort_chip;
    table->table_pressed_column = kTableNoColumn;
    table->table_pressed_sort_chip = false;
    if (pressed_column == kTableNoColumn) return false;
    const uint32_t released_column =
        table_column_at_internal(table, event->x, event->y);
    const bool released_chip = released_column != kTableNoColumn &&
        table_sort_chip_contains_internal(table, released_column, event->x,
                                          event->y);
    if (released_column == pressed_column && released_chip == pressed_chip) {
      uint32_t direction = table->table_sort_direction;
      if (pressed_chip) {
        if (pressed_column == table->table_sort_column)
          direction = direction == PLAINROOT_UI_TABLE_SORT_ASCENDING
              ? PLAINROOT_UI_TABLE_SORT_DESCENDING
              : PLAINROOT_UI_TABLE_SORT_ASCENDING;
        else
          direction = PLAINROOT_UI_TABLE_SORT_ASCENDING;
      } else if (pressed_column != table->table_sort_column) {
        direction = PLAINROOT_UI_TABLE_SORT_ASCENDING;
      }
      notify(pressed_column, direction);
    }
    return true;
  }

  if (event->type != PLAINROOT_UI_EVENT_KEY_DOWN &&
      event->type != PLAINROOT_UI_EVENT_KEY_UP)
    return false;
  const uint32_t count = static_cast<uint32_t>(table->table_columns.size());
  if (count == 0) return false;
  if (event->type == PLAINROOT_UI_EVENT_KEY_UP) {
    if (table->table_keyboard_pressed_key != event->key) return false;
    const uint32_t pressed_key = table->table_keyboard_pressed_key;
    table->table_keyboard_pressed_key = 0;
    uint32_t direction = table->table_sort_direction;
    if (pressed_key == PLAINROOT_UI_KEY_SPACE) {
      if (table->table_keyboard_column == table->table_sort_column) {
        direction = direction == PLAINROOT_UI_TABLE_SORT_ASCENDING
            ? PLAINROOT_UI_TABLE_SORT_DESCENDING
            : PLAINROOT_UI_TABLE_SORT_ASCENDING;
      } else {
        direction = PLAINROOT_UI_TABLE_SORT_ASCENDING;
      }
    } else if (table->table_keyboard_column != table->table_sort_column) {
      direction = PLAINROOT_UI_TABLE_SORT_ASCENDING;
    }
    notify(table->table_keyboard_column, direction);
    mark_dirty(context);
    return true;
  }
  if (event->key == PLAINROOT_UI_KEY_LEFT ||
      event->key == PLAINROOT_UI_KEY_RIGHT) {
    const bool rtl = text_direction_internal(table) == PLAINROOT_UI_TEXT_RTL;
    const bool move_forward =
        (event->key == PLAINROOT_UI_KEY_RIGHT) != rtl;
    if (move_forward) {
      if (table->table_keyboard_column + 1 < count)
        ++table->table_keyboard_column;
    } else if (table->table_keyboard_column > 0) {
      --table->table_keyboard_column;
    }
    scroll_area_keep_visible_internal(context, table);
    mark_dirty(context);
    return true;
  }
  if (event->key != PLAINROOT_UI_KEY_ENTER &&
      event->key != PLAINROOT_UI_KEY_SPACE)
    return false;
  table->table_keyboard_pressed_key = event->key;
  scroll_area_keep_visible_internal(context, table);
  mark_dirty(context);
  return true;
}

}  // namespace plainroot::ui::widgets

extern "C" plainroot_ui_widget* plainroot_ui_table_create_v1(
    plainroot_ui_context* context,
    const plainroot_ui_table_column_v1* columns, uint32_t column_count,
    const char* accessible_name_utf8, uint32_t accessible_name_length,
    float flex_weight) {
  if (context == nullptr || columns == nullptr || column_count == 0 ||
      column_count > kMaximumTableColumns || accessible_name_utf8 == nullptr ||
      accessible_name_length == 0 || !std::isfinite(flex_weight) ||
      flex_weight < 0.0F)
    return nullptr;

  std::vector<plainroot_ui_table_column_data> prepared;
  std::string accessible_name;
  try {
    accessible_name.assign(accessible_name_utf8, accessible_name_length);
    prepared.reserve(column_count);
    double total_weight = 0.0;
    for (uint32_t index = 0; index < column_count; ++index) {
      const auto& input = columns[index];
      if (input.struct_size < sizeof(input) || input.header_utf8 == nullptr ||
          input.header_length == 0 || !std::isfinite(input.width_weight) ||
          input.width_weight < 0.0F) {
        destroy_columns(prepared);
        return nullptr;
      }
      total_weight += input.width_weight;
      if (!std::isfinite(total_weight)) {
        destroy_columns(prepared);
        return nullptr;
      }

      prepared.emplace_back();
      auto& column = prepared.back();
      column.width_weight = input.width_weight;
      column.header.text.assign(input.header_utf8, input.header_length);
      const auto result = plainroot::ui::widgets::make_text_layout(
          context, column.header.text, context->text_context,
          &column.header.layout, &column.header.metrics,
          context->text_direction);
      if (result != PLAINROOT_UI_RESULT_OK) {
        destroy_columns(prepared);
        return nullptr;
      }
      column.header.layout_direction = context->text_direction;
    }
    if (total_weight <= 0.0) {
      destroy_columns(prepared);
      return nullptr;
    }

    auto* table = plainroot::ui::widgets::create_widget_internal(
        context, PLAINROOT_UI_WIDGET_TABLE, flex_weight);
    if (table == nullptr) {
      destroy_columns(prepared);
      return nullptr;
    }
    table->table_columns = std::move(prepared);
    table->accessible_name = std::move(accessible_name);
    return table;
  } catch (...) {
    destroy_columns(prepared);
    return nullptr;
  }
}

extern "C" plainroot_ui_result_v1 plainroot_ui_table_set_rows_v1(
    plainroot_ui_widget* table, const plainroot_ui_table_cell_v1* cells,
    uint32_t row_count, uint32_t column_count) {
  if (table == nullptr || table->role != PLAINROOT_UI_WIDGET_TABLE ||
      !plainroot::ui::widgets::owns_widget(table->owner, table) ||
      column_count != table->table_columns.size() ||
      (row_count != 0 && cells == nullptr))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const size_t columns = table->table_columns.size();
  if (row_count != 0 && columns > std::numeric_limits<size_t>::max() / row_count)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  std::vector<plainroot_ui_table_row_data> replacement;
  try {
    replacement.reserve(row_count);
    for (uint32_t row_index = 0; row_index < row_count; ++row_index) {
      replacement.emplace_back();
      auto& row = replacement.back();
      row.cells.reserve(columns);
      for (size_t column_index = 0; column_index < columns; ++column_index) {
        const auto& input = cells[static_cast<size_t>(row_index) * columns +
                                  column_index];
        if (input.struct_size < sizeof(input) ||
            (input.utf8_length != 0 && input.utf8 == nullptr)) {
          destroy_rows(replacement);
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
        }
        row.cells.emplace_back();
        auto& cell = row.cells.back();
        cell.text.assign(input.utf8 == nullptr ? "" : input.utf8,
                         input.utf8_length);
        const auto result = plainroot::ui::widgets::make_text_layout(
            table->owner, cell.text, table->owner->text_context,
            &cell.layout, &cell.metrics, table->owner->text_direction);
        if (result != PLAINROOT_UI_RESULT_OK) {
          destroy_rows(replacement);
          return result;
        }
        cell.layout_direction = table->owner->text_direction;
      }
    }
  } catch (const std::bad_alloc&) {
    destroy_rows(replacement);
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    destroy_rows(replacement);
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }

  destroy_rows(table->table_rows);
  table->table_rows = std::move(replacement);
  plainroot::ui::widgets::mark_dirty(table->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_table_get_dimensions_v1(
    const plainroot_ui_widget* table, uint32_t* column_count,
    uint32_t* row_count) {
  if (table == nullptr || column_count == nullptr || row_count == nullptr ||
      table->role != PLAINROOT_UI_WIDGET_TABLE ||
      !plainroot::ui::widgets::owns_widget(table->owner, table))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *column_count = static_cast<uint32_t>(table->table_columns.size());
  *row_count = static_cast<uint32_t>(table->table_rows.size());
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_table_get_header_v1(
    const plainroot_ui_widget* table, uint32_t column, const char** utf8,
    uint32_t* utf8_length) {
  if (table == nullptr || utf8 == nullptr || utf8_length == nullptr ||
      table->role != PLAINROOT_UI_WIDGET_TABLE ||
      !plainroot::ui::widgets::owns_widget(table->owner, table) ||
      column >= table->table_columns.size())
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const auto& header = table->table_columns[column].header.text;
  *utf8 = header.data();
  *utf8_length = static_cast<uint32_t>(header.size());
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_table_get_cell_v1(
    const plainroot_ui_widget* table, uint32_t row, uint32_t column,
    const char** utf8, uint32_t* utf8_length) {
  if (table == nullptr || utf8 == nullptr || utf8_length == nullptr ||
      table->role != PLAINROOT_UI_WIDGET_TABLE ||
      !plainroot::ui::widgets::owns_widget(table->owner, table) ||
      row >= table->table_rows.size() ||
      column >= table->table_columns.size())
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const auto& cell = table->table_rows[row].cells[column].text;
  *utf8 = cell.data();
  *utf8_length = static_cast<uint32_t>(cell.size());
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_table_set_sort_callback_v1(
    plainroot_ui_widget* table,
    plainroot_ui_table_sort_changed_fn callback, void* user_data) {
  if (table == nullptr || table->role != PLAINROOT_UI_WIDGET_TABLE ||
      !plainroot::ui::widgets::owns_widget(table->owner, table))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  plainroot_ui_table_text_data ascending;
  plainroot_ui_table_text_data descending;
  try {
    if (callback != nullptr) {
      const auto create_arrow = [table](plainroot_ui_table_text_data* output,
                                        const char* text) {
        output->text = text;
        const auto result = plainroot::ui::widgets::make_text_layout(
            table->owner, output->text, table->owner->text_context,
            &output->layout, &output->metrics, PLAINROOT_UI_TEXT_LTR);
        if (result == PLAINROOT_UI_RESULT_OK)
          output->layout_direction = PLAINROOT_UI_TEXT_LTR;
        return result;
      };
      auto result = create_arrow(&ascending, "↑");
      if (result == PLAINROOT_UI_RESULT_OK)
        result = create_arrow(&descending, "↓");
      if (result != PLAINROOT_UI_RESULT_OK) {
        plainroot_render_text_layout_destroy(ascending.layout);
        plainroot_render_text_layout_destroy(descending.layout);
        return result;
      }
    }
  } catch (const std::bad_alloc&) {
    plainroot_render_text_layout_destroy(ascending.layout);
    plainroot_render_text_layout_destroy(descending.layout);
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    plainroot_render_text_layout_destroy(ascending.layout);
    plainroot_render_text_layout_destroy(descending.layout);
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }

  plainroot_render_text_layout_destroy(table->table_sort_ascending_text.layout);
  plainroot_render_text_layout_destroy(table->table_sort_descending_text.layout);
  table->table_sort_ascending_text = std::move(ascending);
  table->table_sort_descending_text = std::move(descending);
  table->table_sort_changed = callback;
  table->table_sort_user_data = callback == nullptr ? nullptr : user_data;
  table->table_hover_column = kTableNoColumn;
  table->table_pressed_column = kTableNoColumn;
  plainroot::ui::widgets::mark_dirty(table->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_table_set_sort_state_v1(
    plainroot_ui_widget* table, uint32_t column, uint32_t direction) {
  if (table == nullptr || table->role != PLAINROOT_UI_WIDGET_TABLE ||
      !plainroot::ui::widgets::owns_widget(table->owner, table) ||
      column >= table->table_columns.size() ||
      (direction != PLAINROOT_UI_TABLE_SORT_ASCENDING &&
       direction != PLAINROOT_UI_TABLE_SORT_DESCENDING))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  table->table_sort_column = column;
  table->table_sort_direction = direction;
  table->table_keyboard_column = column;
  plainroot::ui::widgets::mark_dirty(table->owner);
  return PLAINROOT_UI_RESULT_OK;
}
