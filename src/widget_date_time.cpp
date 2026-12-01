#include "widgets_internal.hpp"
#include "accessibility_private.hpp"

#include <plainroot/render/commands.hpp>
#include "calendar_internal.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <limits>
#include <new>
#include <string>

namespace {

using Date = plainroot_core_civil_date_v1;
using namespace std::chrono;
namespace calendar = plainroot::ui::widgets::calendar_internal;

using calendar::valid_date;

sys_days as_days(const Date& date) {
  return sys_days{year{date.year} / month{date.month} / day{date.day}};
}

Date as_date(sys_days value) {
  const year_month_day ymd{value};
  Date result{};
  result.struct_size = sizeof(result);
  result.year = static_cast<int32_t>(ymd.year());
  result.month = static_cast<uint32_t>(ymd.month());
  result.day = static_cast<uint32_t>(ymd.day());
  return result;
}

bool same_date(const Date& left, const Date& right) {
  return left.year == right.year && left.month == right.month &&
         left.day == right.day;
}

bool date_in_range(const plainroot_ui_widget* widget, const Date& date) {
  if (!valid_date(date)) return false;
  if (widget->picker_has_minimum_date &&
      as_days(date) < as_days(widget->picker_minimum_date)) return false;
  if (widget->picker_has_maximum_date &&
      as_days(date) > as_days(widget->picker_maximum_date)) return false;
  return true;
}

bool copy_string(plainroot_ui_string_v1 value, std::string& output,
                 bool allow_empty = false) {
  if ((value.utf8 == nullptr && value.utf8_length != 0) ||
      (!allow_empty && (value.utf8 == nullptr || value.utf8_length == 0)))
    return false;
  if (value.utf8 == nullptr) {
    output.clear();
    return allow_empty;
  }
  const auto* bytes = reinterpret_cast<const unsigned char*>(value.utf8);
  for (uint32_t index = 0; index < value.utf8_length;) {
    const unsigned char first = bytes[index++];
    if (first < 0x80) {
      if (first == 0) return false;
      continue;
    }
    uint32_t codepoint = 0;
    uint32_t continuation_count = 0;
    if (first >= 0xc2 && first <= 0xdf) {
      codepoint = first & 0x1fU;
      continuation_count = 1;
    } else if (first >= 0xe0 && first <= 0xef) {
      codepoint = first & 0x0fU;
      continuation_count = 2;
    } else if (first >= 0xf0 && first <= 0xf4) {
      codepoint = first & 0x07U;
      continuation_count = 3;
    } else {
      return false;
    }
    if (continuation_count > value.utf8_length - index) return false;
    for (uint32_t continuation = 0; continuation < continuation_count;
         ++continuation) {
      const unsigned char next = bytes[index++];
      if ((next & 0xc0U) != 0x80U) return false;
      codepoint = (codepoint << 6U) | (next & 0x3fU);
    }
    if ((continuation_count == 1 && codepoint < 0x80U) ||
        (continuation_count == 2 && codepoint < 0x800U) ||
        (continuation_count == 3 && codepoint < 0x10000U) ||
        codepoint > 0x10ffffU || (codepoint >= 0xd800U && codepoint <= 0xdfffU))
      return false;
  }
  output.assign(value.utf8, value.utf8_length);
  return true;
}

uint32_t date_number(const Date& date) {
  return static_cast<uint32_t>(date.year) * 10000U + date.month * 100U +
         date.day;
}

std::string number_text(const plainroot_ui_context* context, uint32_t value,
                        uint32_t width = 0) {
  return plainroot::ui::widgets::format_number_internal(
      context, static_cast<double>(value), width, 0, 0, false);
}

std::string time_digit_buffer_text(const plainroot_ui_context* context,
                                   const std::string& digit_buffer) {
  uint32_t value = 0;
  const auto parsed = std::from_chars(
      digit_buffer.data(), digit_buffer.data() + digit_buffer.size(), value);
  if (parsed.ec != std::errc{} || parsed.ptr !=
          digit_buffer.data() + digit_buffer.size())
    return digit_buffer;
  return number_text(context, value,
                     static_cast<uint32_t>(digit_buffer.size()));
}

bool digit_from_key(uint32_t key, uint32_t* digit) {
  if (digit == nullptr || key < PLAINROOT_UI_KEY_CHARACTER_BASE_V1)
    return false;
  const uint32_t codepoint = key - PLAINROOT_UI_KEY_CHARACTER_BASE_V1;
  if (codepoint >= '0' && codepoint <= '9')
    *digit = codepoint - '0';
  else if (codepoint >= 0x0660U && codepoint <= 0x0669U)
    *digit = codepoint - 0x0660U;
  else if (codepoint >= 0x06f0U && codepoint <= 0x06f9U)
    *digit = codepoint - 0x06f0U;
  else if (codepoint >= 0xff10U && codepoint <= 0xff19U)
    *digit = codepoint - 0xff10U;
  else
    return false;
  return true;
}

bool picker_string_layout(plainroot_ui_context* context,
                          plainroot_ui_widget* widget,
                          const std::string& text,
                          uint32_t direction,
                          plainroot_ui_cached_text** output) {
  const float font_size = context->theme.font_size;
  auto found = std::find_if(widget->picker_text_cache.begin(),
      widget->picker_text_cache.end(), [&](const auto& cached) {
        return cached.text == text && cached.direction == direction &&
               std::abs(cached.font_size - font_size) < 0.001F;
      });
  if (found == widget->picker_text_cache.end()) {
    constexpr size_t kMaximumCachedPickerLayouts = 128;
    if (widget->picker_text_cache.size() >= kMaximumCachedPickerLayouts) {
      plainroot_render_text_layout_destroy(
          widget->picker_text_cache.front().layout);
      widget->picker_text_cache.erase(widget->picker_text_cache.begin());
    }
    plainroot_ui_cached_text cached{};
    cached.text = text;
    cached.font_size = font_size;
    cached.direction = direction;
    cached.metrics.struct_size = sizeof(cached.metrics);
    const auto result = plainroot::ui::widgets::make_text_layout(
        context, cached.text, context->text_context, &cached.layout,
        &cached.metrics, direction);
    if (result != PLAINROOT_UI_RESULT_OK) return false;
    widget->picker_text_cache.push_back(std::move(cached));
    found = std::prev(widget->picker_text_cache.end());
  }
  *output = &*found;
  return true;
}

bool emit_picker_text(plainroot_ui_context* context,
                      plainroot_ui_widget* widget,
                      plainroot_render_command_list_v2* commands,
                      const std::string& text, uint32_t color_role,
                      float center_x, float center_y,
                      uint32_t text_direction =
                          PLAINROOT_UI_TEXT_DIRECTION_INHERIT) {
  const uint32_t direction = text_direction ==
          PLAINROOT_UI_TEXT_DIRECTION_INHERIT
      ? plainroot::ui::widgets::text_direction_internal(widget)
      : text_direction;
  plainroot_ui_cached_text* cached = nullptr;
  if (!picker_string_layout(context, widget, text, direction, &cached))
    return false;
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT;
  std::copy(context->semantic_colors[color_role].begin(),
            context->semantic_colors[color_role].end(), command.base.color);
  command.base.x = center_x - cached->metrics.advance_x * 0.5F;
  command.base.y = center_y +
      (cached->metrics.ascent - cached->metrics.descent) * 0.5F;
  command.layout = cached->layout;
  if (context->has_active_clip) {
    command.base.has_clip = 1;
    command.base.clip_x = context->active_clip.x;
    command.base.clip_y = context->active_clip.y;
    command.base.clip_width = context->active_clip.width;
    command.base.clip_height = context->active_clip.height;
  }
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_picker_rectangle(plainroot_ui_context* context,
                           plainroot_render_command_list_v2* commands,
                           uint32_t color_role,
                           const plainroot_ui_rect_v1& bounds, float radius) {
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_RECTANGLE;
  std::copy(context->semantic_colors[color_role].begin(),
            context->semantic_colors[color_role].end(), command.base.color);
  command.base.x = bounds.x;
  command.base.y = bounds.y;
  command.base.width = bounds.width;
  command.base.height = bounds.height;
  command.base.corner_radius = radius;
  if (context->has_active_clip) {
    command.base.has_clip = 1;
    command.base.clip_x = context->active_clip.x;
    command.base.clip_y = context->active_clip.y;
    command.base.clip_width = context->active_clip.width;
    command.base.clip_height = context->active_clip.height;
  }
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_picker_ellipse(plainroot_ui_context* context,
                         plainroot_render_command_list_v2* commands,
                         uint32_t color_role,
                         const plainroot_ui_rect_v1& bounds) {
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_ELLIPSE;
  std::copy(context->semantic_colors[color_role].begin(),
            context->semantic_colors[color_role].end(), command.base.color);
  command.base.x = bounds.x;
  command.base.y = bounds.y;
  command.base.width = bounds.width;
  command.base.height = bounds.height;
  if (context->has_active_clip) {
    command.base.has_clip = 1;
    command.base.clip_x = context->active_clip.x;
    command.base.clip_y = context->active_clip.y;
    command.base.clip_width = context->active_clip.width;
    command.base.clip_height = context->active_clip.height;
  }
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_picker_border(plainroot_ui_context* context,
                        plainroot_render_command_list_v2* commands,
                        const plainroot_ui_rect_v1& bounds, float thickness,
                        float radius, uint32_t color_role) {
  if (bounds.width <= 0.0F || bounds.height <= 0.0F || thickness <= 0.0F)
    return true;
  const float edge = std::min(thickness, std::min(bounds.width, bounds.height));
  const plainroot_ui_rect_v1 top{sizeof(top), bounds.x, bounds.y,
      bounds.width, edge};
  const plainroot_ui_rect_v1 bottom{sizeof(bottom), bounds.x,
      bounds.y + bounds.height - edge, bounds.width, edge};
  const plainroot_ui_rect_v1 left{sizeof(left), bounds.x,
      bounds.y + edge, edge, std::max(0.0F, bounds.height - 2.0F * edge)};
  const plainroot_ui_rect_v1 right{sizeof(right), bounds.x + bounds.width - edge,
      bounds.y + edge, edge, std::max(0.0F, bounds.height - 2.0F * edge)};
  return emit_picker_rectangle(context, commands, color_role, top, radius) &&
      emit_picker_rectangle(context, commands, color_role, bottom, radius) &&
      emit_picker_rectangle(context, commands, color_role, left, 0.0F) &&
      emit_picker_rectangle(context, commands, color_role, right, 0.0F);
}

bool emit_picker_arc(plainroot_ui_context* context,
                     plainroot_render_command_list_v2* commands,
                     const plainroot_ui_rect_v1& bounds, float stroke,
                     uint32_t color_role) {
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_ARC;
  std::copy(context->semantic_colors[color_role].begin(),
            context->semantic_colors[color_role].end(), command.base.color);
  command.base.x = bounds.x;
  command.base.y = bounds.y;
  command.base.width = bounds.width;
  command.base.height = bounds.height;
  command.base.corner_radius = stroke;
  command.uv[0] = 0.0F;
  command.uv[1] = 1.0F;
  if (context->has_active_clip) {
    command.base.has_clip = 1;
    command.base.clip_x = context->active_clip.x;
    command.base.clip_y = context->active_clip.y;
    command.base.clip_width = context->active_clip.width;
    command.base.clip_height = context->active_clip.height;
  }
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_hand(plainroot_ui_context* context,
               plainroot_render_command_list_v2* commands,
               float cx, float cy, float x, float y, float width,
               uint32_t color_role) {
  const float dx = x - cx;
  const float dy = y - cy;
  const float length = std::sqrt(dx * dx + dy * dy);
  if (length < 1.0F) return true;
  const float nx = -dy / length * width * 0.5F;
  const float ny = dx / length * width * 0.5F;
  const std::array<plainroot::render::Point, 4> points{{
      {cx + nx, cy + ny}, {cx - nx, cy - ny},
      {x - nx, y - ny}, {x + nx, y + ny}}};
  plainroot_render_command_v1 common{};
  common.struct_size = sizeof(common);
  std::copy(context->semantic_colors[color_role].begin(),
            context->semantic_colors[color_role].end(), common.color);
  double bounds_min_x = points[0].x;
  double bounds_max_x = points[0].x;
  double bounds_min_y = points[0].y;
  double bounds_max_y = points[0].y;
  for (uint32_t index = 1; index < 4; ++index) {
    bounds_min_x = std::min(bounds_min_x, points[index].x);
    bounds_max_x = std::max(bounds_max_x, points[index].x);
    bounds_min_y = std::min(bounds_min_y, points[index].y);
    bounds_max_y = std::max(bounds_max_y, points[index].y);
  }
  common.x = static_cast<float>(bounds_min_x);
  common.y = static_cast<float>(bounds_min_y);
  common.width = std::max(1.0F, static_cast<float>(bounds_max_x - bounds_min_x));
  common.height = std::max(1.0F, static_cast<float>(bounds_max_y - bounds_min_y));
  if (context->has_active_clip) {
    common.has_clip = 1;
    common.clip_x = context->active_clip.x;
    common.clip_y = context->active_clip.y;
    common.clip_width = context->active_clip.width;
    common.clip_height = context->active_clip.height;
  }
  std::vector<double> packed_points;
  plainroot_render_command_v2 command{};
  if (!plainroot::render::make_convex_polygon(
          common, points, &command, packed_points))
    return false;
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

Date date_for_cell(const plainroot_ui_widget* widget, uint32_t cell) {
  if (widget->picker_calendar_system != PLAINROOT_UI_CALENDAR_GREGORIAN)
    return widget->picker_calendar_cells[cell];
  const Date first{sizeof(Date), static_cast<int32_t>(widget->picker_display_year),
                   widget->picker_display_month, 1};
  const uint32_t weekday_index = std::chrono::weekday{as_days(first)}.c_encoding();
  const uint32_t offset =
      (weekday_index + 7U - widget->picker_first_day_of_week) % 7U;
  return as_date(as_days(first) + days{static_cast<int64_t>(cell) - offset});
}

bool build_calendar_page(plainroot_ui_widget* widget, uint32_t calendar_system,
                         uint32_t year_value, uint32_t month_value,
                         calendar::MonthPage* page) {
  if (widget == nullptr || page == nullptr || year_value == 0 ||
      year_value > static_cast<uint32_t>(std::numeric_limits<int32_t>::max()))
    return false;
  const char* locale = widget->picker_calendar_locale.empty()
      ? "en-US" : widget->picker_calendar_locale.c_str();
  return calendar::build_month_page(
      calendar_system, locale, static_cast<int32_t>(year_value), month_value,
      widget->picker_first_day_of_week, page);
}

bool set_calendar_page(plainroot_ui_widget* widget, uint32_t year_value,
                       uint32_t month_value) {
  try {
    calendar::MonthPage page;
    if (!build_calendar_page(widget, widget->picker_calendar_system, year_value,
                             month_value, &page))
      return false;
    widget->picker_display_year = year_value;
    widget->picker_display_month = month_value;
    widget->picker_calendar_title = std::move(page.title);
    widget->picker_calendar_cells = std::move(page.dates);
    widget->picker_calendar_cell_days = std::move(page.day_numbers);
    widget->picker_calendar_cell_in_month = std::move(page.in_month);
    return true;
  } catch (...) {
    return false;
  }
}

bool set_calendar_page_for_date(plainroot_ui_widget* widget, const Date& date) {
  if (widget->picker_calendar_system == PLAINROOT_UI_CALENDAR_GREGORIAN) {
    widget->picker_display_year = static_cast<uint32_t>(date.year);
    widget->picker_display_month = date.month;
    return true;
  }
  const char* locale = widget->picker_calendar_locale.empty()
      ? "en-US" : widget->picker_calendar_locale.c_str();
  int32_t year_value = 0;
  uint32_t month_value = 0;
  uint32_t day_value = 0;
  try {
    if (!calendar::fields_for_date(widget->picker_calendar_system, locale, date,
                                   &year_value, &month_value, &day_value) ||
        year_value < 1 || year_value > 9999)
      return false;
    return set_calendar_page(widget, static_cast<uint32_t>(year_value),
                             month_value);
  } catch (...) {
    return false;
  }
}

uint32_t cell_index_at(const plainroot_ui_widget* widget, float x, float y) {
  const float cell = std::min(44.0F, std::max(32.0F,
      (widget->bounds.width - 24.0F) / 7.0F));
  const float inner_x = widget->bounds.x + (widget->bounds.width - cell * 7.0F) * 0.5F;
  const float inner_y = widget->bounds.y + 104.0F;
  const float colf = (x - inner_x) / cell;
  const float rowf = (y - inner_y) / cell;
  if (colf < 0.0F || colf >= 7.0F || rowf < 0.0F || rowf >= 6.0F)
    return std::numeric_limits<uint32_t>::max();
  const uint32_t visual_col = static_cast<uint32_t>(colf);
  const uint32_t column =
      plainroot::ui::widgets::text_direction_internal(widget) ==
              PLAINROOT_UI_TEXT_RTL
          ? 6U - visual_col : visual_col;
  return static_cast<uint32_t>(rowf) * 7U + column;
}

void change_displayed_month(plainroot_ui_widget* widget, int delta) {
  if (widget->picker_calendar_system != PLAINROOT_UI_CALENDAR_GREGORIAN) {
    try {
      const char* locale = widget->picker_calendar_locale.empty()
          ? "en-US" : widget->picker_calendar_locale.c_str();
      Date first_day{};
      Date next_month{};
      int32_t next_year = 0;
      uint32_t next_month_number = 0;
      uint32_t next_day = 0;
      if (!calendar::date_for_fields(widget->picker_calendar_system, locale,
              static_cast<int32_t>(widget->picker_display_year),
              widget->picker_display_month, 1, &first_day) ||
          !calendar::add_months(widget->picker_calendar_system, locale,
              first_day, delta, false, &next_month) ||
          !calendar::fields_for_date(widget->picker_calendar_system, locale,
              next_month, &next_year, &next_month_number, &next_day) ||
          next_year < 1 || next_year > 9999 ||
          !set_calendar_page(widget, static_cast<uint32_t>(next_year),
                             next_month_number))
        return;
      plainroot::ui::widgets::mark_dirty(widget->owner);
      return;
    } catch (...) {
      return;
    }
  }
  const year_month current{year{static_cast<int>(widget->picker_display_year)},
                           month{widget->picker_display_month}};
  const year_month next = current + months{delta};
  if (!next.ok() || static_cast<int>(next.year()) < 1 ||
      static_cast<int>(next.year()) > 9999) return;
  widget->picker_display_year = static_cast<uint32_t>(static_cast<int>(next.year()));
  widget->picker_display_month = static_cast<uint32_t>(next.month());
  plainroot::ui::widgets::mark_dirty(widget->owner);
}

plainroot_ui_result_v1 set_date_selected(plainroot_ui_widget* widget,
                                         const Date& date, bool notify) {
  const bool changed = !widget->picker_has_selected_date ||
      !same_date(widget->picker_selected_date, date);
  uint32_t display_year = static_cast<uint32_t>(date.year);
  uint32_t display_month = date.month;
  calendar::MonthPage page;
  std::string accessibility_value;
  try {
    if (widget->picker_calendar_system != PLAINROOT_UI_CALENDAR_GREGORIAN) {
      const char* locale = widget->picker_calendar_locale.empty()
          ? "en-US" : widget->picker_calendar_locale.c_str();
      int32_t calendar_year = 0;
      uint32_t calendar_month = 0;
      uint32_t calendar_day = 0;
      if (!calendar::fields_for_date(widget->picker_calendar_system, locale,
              date, &calendar_year, &calendar_month, &calendar_day) ||
          calendar_year < 1 || calendar_year > 9999 ||
          !build_calendar_page(widget, widget->picker_calendar_system,
              static_cast<uint32_t>(calendar_year), calendar_month, &page))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      display_year = static_cast<uint32_t>(calendar_year);
      display_month = calendar_month;
      if (!calendar::format_date(widget->picker_calendar_system, locale, date,
                                 &accessibility_value))
        accessibility_value = number_text(widget->owner,
            static_cast<uint32_t>(date.year), 4) + "-" +
            number_text(widget->owner, date.month, 2) + "-" +
            number_text(widget->owner, date.day, 2);
    } else {
      accessibility_value = number_text(widget->owner,
          static_cast<uint32_t>(date.year), 4) + "-" +
          number_text(widget->owner, date.month, 2) + "-" +
          number_text(widget->owner, date.day, 2);
    }
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }

  widget->picker_selected_date = date;
  widget->picker_focused_date = date;
  widget->picker_has_selected_date = true;
  widget->picker_display_year = display_year;
  widget->picker_display_month = display_month;
  if (widget->picker_calendar_system != PLAINROOT_UI_CALENDAR_GREGORIAN) {
    widget->picker_calendar_title = std::move(page.title);
    widget->picker_calendar_cells = std::move(page.dates);
    widget->picker_calendar_cell_days = std::move(page.day_numbers);
    widget->picker_calendar_cell_in_month = std::move(page.in_month);
  }
  widget->accessibility_value = std::move(accessibility_value);
  plainroot::ui::widgets::mark_dirty(widget->owner);
  if (notify && changed)
    plainroot::ui::widgets::notify_value_changed_internal(widget);
  return PLAINROOT_UI_RESULT_OK;
}

bool time_in_range(const plainroot_ui_widget* widget, uint32_t hour, uint32_t minute) {
  const uint32_t minute_of_day = hour * 60U + minute;
  return minute_of_day >= widget->picker_minimum_minute_of_day &&
         minute_of_day <= widget->picker_maximum_minute_of_day;
}

bool hour_in_range(const plainroot_ui_widget* widget, uint32_t hour) {
  const uint32_t start = hour * 60U;
  return start <= widget->picker_maximum_minute_of_day &&
         start + 59U >= widget->picker_minimum_minute_of_day;
}

plainroot_ui_result_v1 set_time(plainroot_ui_widget* widget, uint32_t hour,
                                uint32_t minute, bool notify) {
  if (!time_in_range(widget, hour, minute))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool changed = widget->picker_hour != hour ||
                       widget->picker_minute != minute;
  std::string accessibility_value;
  try {
    const uint32_t display_hour = widget->picker_use_24_hour_time
        ? hour : ((hour + 11U) % 12U) + 1U;
    accessibility_value = number_text(widget->owner, display_hour, 2) +
        ":" + number_text(widget->owner, minute, 2);
    if (!widget->picker_use_24_hour_time)
      accessibility_value += hour < 12
          ? " " + widget->picker_am_label : " " + widget->picker_pm_label;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
  widget->picker_hour = hour;
  widget->picker_minute = minute;
  widget->picker_second = 0;
  widget->picker_nanosecond = 0;
  widget->picker_time_digit_buffer.clear();
  widget->accessibility_value = std::move(accessibility_value);
  plainroot::ui::widgets::mark_dirty(widget->owner);
  if (notify && changed)
    plainroot::ui::widgets::notify_value_changed_internal(widget);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 select_hour(plainroot_ui_widget* widget, uint32_t hour) {
  const uint32_t start = hour * 60U;
  const uint32_t minimum = std::max(start, widget->picker_minimum_minute_of_day);
  const uint32_t maximum = std::min(start + 59U, widget->picker_maximum_minute_of_day);
  if (minimum > maximum) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const uint32_t selected = std::clamp(start + widget->picker_minute, minimum, maximum);
  return set_time(widget, hour, selected - start, true);
}

bool valid_time(const plainroot_core_time_of_day_v1& time) {
  return time.struct_size >= sizeof(time) && time.hour < 24 &&
         time.minute < 60 && time.second == 0 && time.nanoseconds == 0;
}

bool emit_calendar(plainroot_ui_context* context, plainroot_ui_widget* widget,
                   plainroot_render_command_list_v2* commands) {
  const auto& bounds = widget->bounds;
  const float cell = std::min(44.0F, std::max(32.0F,
      (bounds.width - 24.0F) / 7.0F));
  const float grid_width = cell * 7.0F;
  const float left = bounds.x + (bounds.width - grid_width) * 0.5F;
  const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                   PLAINROOT_UI_TEXT_RTL;
  const auto bg = plainroot_ui_rect_v1{sizeof(bounds), bounds.x, bounds.y,
                                       bounds.width, bounds.height};
  if (!emit_picker_rectangle(context, commands,
          PLAINROOT_UI_COLOR_SURFACE_CONTAINER_V3, bg,
          widget->owner->theme.control_radius)) return false;

  const std::string title =
      widget->picker_calendar_system == PLAINROOT_UI_CALENDAR_GREGORIAN
          ? widget->picker_month_names[widget->picker_display_month - 1] + " " +
                number_text(context, widget->picker_display_year)
          : widget->picker_calendar_title;
  if (!emit_picker_text(context, widget, commands, title,
          PLAINROOT_UI_COLOR_ON_SURFACE_V3,
          bounds.x + bounds.width * 0.5F, bounds.y + 28.0F)) return false;

  const float prev_x = rtl ? bounds.x + bounds.width - 36.0F : bounds.x + 36.0F;
  const float next_x = rtl ? bounds.x + 36.0F : bounds.x + bounds.width - 36.0F;
  if (!emit_picker_text(context, widget, commands, rtl ? "›" : "‹",
          PLAINROOT_UI_COLOR_ON_SURFACE_V3, prev_x, bounds.y + 28.0F,
          PLAINROOT_UI_TEXT_LTR) ||
      !emit_picker_text(context, widget, commands, rtl ? "‹" : "›",
          PLAINROOT_UI_COLOR_ON_SURFACE_V3, next_x, bounds.y + 28.0F,
          PLAINROOT_UI_TEXT_LTR)) return false;

  for (uint32_t logical_col = 0; logical_col < 7; ++logical_col) {
    const uint32_t weekday = (widget->picker_first_day_of_week + logical_col) % 7U;
    const uint32_t visual_col = rtl ? 6U - logical_col : logical_col;
    const float cx = left + (static_cast<float>(visual_col) + 0.5F) * cell;
    if (!emit_picker_text(context, widget, commands,
            widget->picker_weekday_names[weekday],
            PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
            cx, bounds.y + 68.0F)) return false;
  }

  for (uint32_t index = 0; index < 42; ++index) {
    const Date date = date_for_cell(widget, index);
    const uint32_t logical_col = index % 7U;
    const uint32_t visual_col = rtl ? 6U - logical_col : logical_col;
    const uint32_t row = index / 7U;
    const float cx = left + (static_cast<float>(visual_col) + 0.5F) * cell;
    const float cy = bounds.y + 104.0F + (static_cast<float>(row) + 0.5F) * cell;
    const float radius = cell * 0.5F;
    const bool selected = widget->picker_has_selected_date &&
        same_date(date, widget->picker_selected_date);
    const bool today = widget->picker_has_today &&
        same_date(date, widget->picker_today);
    const bool enabled = date_in_range(widget, date);
    const bool focused = same_date(date, widget->picker_focused_date) &&
                         context->focused == widget && !context->pointer_modality;
    const bool hovered = date_number(date) == widget->picker_hover_date;
    const bool in_month =
        widget->picker_calendar_system == PLAINROOT_UI_CALENDAR_GREGORIAN
            ? date.year == static_cast<int32_t>(widget->picker_display_year) &&
                  date.month == widget->picker_display_month
            : widget->picker_calendar_cell_in_month[index];
    const plainroot_ui_rect_v1 dot{sizeof(dot), cx - radius + 2.0F,
        cy - radius + 2.0F, cell - 4.0F, cell - 4.0F};
    if (selected) {
      if (!emit_picker_ellipse(context, commands,
              PLAINROOT_UI_COLOR_PRIMARY_V3, dot)) return false;
    } else if (hovered || focused) {
      if (!emit_picker_ellipse(context, commands,
              PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGH_V3, dot)) return false;
    }
    if (today && !selected) {
      const plainroot_ui_rect_v1 outline{sizeof(outline), dot.x + 1.0F,
          dot.y + 1.0F, dot.width - 2.0F, dot.height - 2.0F};
      if (!emit_picker_arc(context, commands, outline, 1.0F,
              PLAINROOT_UI_COLOR_PRIMARY_V3)) return false;
    }
    const uint32_t color = !enabled || (!in_month && !selected)
        ? PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3
        : selected ? PLAINROOT_UI_COLOR_ON_PRIMARY_V3
                   : PLAINROOT_UI_COLOR_ON_SURFACE_V3;
    const uint32_t day_number =
        widget->picker_calendar_system == PLAINROOT_UI_CALENDAR_GREGORIAN
            ? date.day : widget->picker_calendar_cell_days[index];
    const auto day_text = number_text(context, day_number);
    if (!emit_picker_text(context, widget, commands, day_text, color, cx, cy))
      return false;
  }
  if (context->focused == widget && !context->pointer_modality) {
    const plainroot_ui_rect_v1 focus{sizeof(focus), bounds.x + 1.0F,
        bounds.y + 1.0F, bounds.width - 2.0F, bounds.height - 2.0F};
    if (!emit_picker_border(context, commands, focus, 2.0F,
            widget->owner->theme.control_radius - 1.0F,
            PLAINROOT_UI_COLOR_OUTLINE_V3)) return false;
  }
  return true;
}

struct TimeHeaderLayout {
  float block_left = 0.0F;
  float block_width = 0.0F;
  float hour_left = 0.0F;
  float minute_left = 0.0F;
  float segment_width = 0.0F;
  float period_left = 0.0F;
  float period_width = 0.0F;
};

TimeHeaderLayout time_header_layout(const plainroot_ui_widget* widget) {
  const auto& bounds = widget->bounds;
  const float center_x = bounds.x + bounds.width * 0.5F;
  const float block_width = std::min(bounds.width - 24.0F, 240.0F);
  const float period_width = widget->picker_use_24_hour_time ? 0.0F : 72.0F;
  const float group_left = center_x - (block_width + period_width) * 0.5F;
  const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                   PLAINROOT_UI_TEXT_RTL;
  const float block_left = group_left + (rtl ? period_width : 0.0F);
  return {block_left, block_width,
          block_left,
          block_left + block_width * 0.56F,
          block_width * 0.42F,
          rtl ? group_left : group_left + block_width,
          period_width};
}

bool emit_time_picker(plainroot_ui_context* context, plainroot_ui_widget* widget,
                      plainroot_render_command_list_v2* commands) {
  const auto& bounds = widget->bounds;
  const plainroot_ui_rect_v1 bg{sizeof(bg), bounds.x, bounds.y,
      bounds.width, bounds.height};
  if (!emit_picker_rectangle(context, commands,
          PLAINROOT_UI_COLOR_SURFACE_CONTAINER_V3, bg,
          widget->owner->theme.control_radius)) return false;
  const float header_y = bounds.y + 48.0F;
  const float center_x = bounds.x + bounds.width * 0.5F;
  const uint32_t hour_display = widget->picker_use_24_hour_time
      ? widget->picker_hour : ((widget->picker_hour + 11U) % 12U) + 1U;
  const std::string hour = widget->picker_time_mode ==
          PLAINROOT_UI_TIME_PICKER_INPUT &&
          widget->picker_time_segment == 0 &&
          !widget->picker_time_digit_buffer.empty()
      ? time_digit_buffer_text(context, widget->picker_time_digit_buffer)
      : number_text(context, hour_display, 2);
  const std::string minute = widget->picker_time_mode ==
          PLAINROOT_UI_TIME_PICKER_INPUT &&
          widget->picker_time_segment == 1 &&
          !widget->picker_time_digit_buffer.empty()
      ? time_digit_buffer_text(context, widget->picker_time_digit_buffer)
      : number_text(context, widget->picker_minute, 2);
  const auto header = time_header_layout(widget);
  const auto hour_box = plainroot_ui_rect_v1{sizeof(plainroot_ui_rect_v1),
      header.hour_left, header_y - 32.0F, header.segment_width, 64.0F};
  const auto minute_box = plainroot_ui_rect_v1{sizeof(plainroot_ui_rect_v1),
      header.minute_left, header_y - 32.0F, header.segment_width, 64.0F};
  if (!emit_picker_rectangle(context, commands,
          widget->picker_time_segment == 0
              ? PLAINROOT_UI_COLOR_PRIMARY_CONTAINER_V3
              : PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGH_V3,
          hour_box, 8.0F) ||
      !emit_picker_rectangle(context, commands,
          widget->picker_time_segment == 1
              ? PLAINROOT_UI_COLOR_PRIMARY_CONTAINER_V3
              : PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGH_V3,
          minute_box, 8.0F)) return false;
  const uint32_t hour_color = widget->picker_time_segment == 0
      ? PLAINROOT_UI_COLOR_ON_PRIMARY_CONTAINER_V3
      : PLAINROOT_UI_COLOR_ON_SURFACE_V3;
  const uint32_t minute_color = widget->picker_time_segment == 1
      ? PLAINROOT_UI_COLOR_ON_PRIMARY_CONTAINER_V3
      : PLAINROOT_UI_COLOR_ON_SURFACE_V3;
  if (!emit_picker_text(context, widget, commands, hour, hour_color,
          header.hour_left + header.segment_width * 0.5F, header_y,
          PLAINROOT_UI_TEXT_LTR) ||
      !emit_picker_text(context, widget, commands, ":",
          PLAINROOT_UI_COLOR_ON_SURFACE_V3,
          header.block_left + header.block_width * 0.51F, header_y,
          PLAINROOT_UI_TEXT_LTR) ||
      !emit_picker_text(context, widget, commands, minute, minute_color,
          header.minute_left + header.segment_width * 0.5F, header_y,
          PLAINROOT_UI_TEXT_LTR))
    return false;
  if (!widget->picker_use_24_hour_time) {
    const std::string& period = widget->picker_hour < 12
        ? widget->picker_am_label : widget->picker_pm_label;
    const auto period_box = plainroot_ui_rect_v1{sizeof(plainroot_ui_rect_v1),
        header.period_left + 8.0F, header_y - 32.0F,
        header.period_width - 8.0F, 64.0F};
    if (!emit_picker_rectangle(context, commands,
            widget->picker_time_segment == 2
                ? PLAINROOT_UI_COLOR_PRIMARY_CONTAINER_V3
                : PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGH_V3,
            period_box, 8.0F) ||
        !emit_picker_text(context, widget, commands, period,
            widget->picker_time_segment == 2
                ? PLAINROOT_UI_COLOR_ON_PRIMARY_CONTAINER_V3
                : PLAINROOT_UI_COLOR_ON_SURFACE_V3,
            period_box.x + period_box.width * 0.5F,
            period_box.y + period_box.height * 0.5F)) return false;
  }

  const std::string& mode_label = widget->picker_time_mode ==
          PLAINROOT_UI_TIME_PICKER_DIAL
      ? widget->picker_input_mode_name : widget->picker_dial_mode_name;
  const float mode_y = bounds.y + bounds.height - 24.0F;
  const plainroot_ui_rect_v1 mode_bounds{sizeof(mode_bounds),
      center_x - 68.0F, bounds.y + bounds.height - 48.0F, 136.0F, 40.0F};
  if (widget->picker_time_hover_index == 3U &&
      !emit_picker_rectangle(context, commands,
          PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGH_V3, mode_bounds, 20.0F))
    return false;
  if (!emit_picker_text(context, widget, commands, mode_label,
          PLAINROOT_UI_COLOR_PRIMARY_V3, center_x, mode_y)) return false;

  if (widget->picker_time_mode == PLAINROOT_UI_TIME_PICKER_DIAL) {
    const float diameter = std::min(232.0F, bounds.width - 40.0F);
    const float radius = diameter * 0.5F;
    const float cx = center_x;
    const float cy = bounds.y + 244.0F;
    const plainroot_ui_rect_v1 dial{sizeof(dial), cx - radius, cy - radius,
                                    diameter, diameter};
    if (diameter < 80.0F || !emit_picker_ellipse(context, commands,
            PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGH_V3, dial)) return false;
    const float outer_text_radius = radius * 0.76F;
    const float inner_text_radius = radius * 0.44F;
    const uint32_t item_count = 12U;
    for (uint32_t index = 0; index < item_count; ++index) {
      const float angle = static_cast<float>(index) * 6.28318530718F / 12.0F -
                          1.57079632679F;
      uint32_t value = 0;
      if (widget->picker_time_segment == 0) {
        if (widget->picker_use_24_hour_time) {
          const uint32_t outer_value = index == 0 ? 12U : index;
          const uint32_t inner_value = index == 0 ? 0U : index + 12U;
          const auto draw_hour = [&](uint32_t hour_value, float text_radius) {
            const float px = cx + std::cos(angle) * text_radius;
            const float py = cy + std::sin(angle) * text_radius;
            const bool selected = widget->picker_hour == hour_value;
            const bool available = hour_in_range(widget, hour_value);
            const float dot_size = 34.0F;
            const plainroot_ui_rect_v1 dot{sizeof(dot), px - dot_size * 0.5F,
                py - dot_size * 0.5F, dot_size, dot_size};
            return (!selected || emit_picker_ellipse(context, commands,
                    PLAINROOT_UI_COLOR_PRIMARY_V3, dot)) &&
                emit_picker_text(context, widget, commands,
                    number_text(context, hour_value, 2),
                    !available ? PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3
                        : selected ? PLAINROOT_UI_COLOR_ON_PRIMARY_V3
                                   : PLAINROOT_UI_COLOR_ON_SURFACE_V3,
                    px, py, PLAINROOT_UI_TEXT_LTR);
          };
          if (!draw_hour(outer_value, outer_text_radius) ||
              !draw_hour(inner_value, inner_text_radius)) return false;
          continue;
        } else {
          value = index == 0 ? 12U : index;
        }
      } else {
        value = index * 5U;
      }
      const float px = cx + std::cos(angle) * outer_text_radius;
      const float py = cy + std::sin(angle) * outer_text_radius;
      const bool selected = widget->picker_time_segment == 0
          ? hour_display == value : widget->picker_minute == value;
      const bool available = widget->picker_time_segment == 0
          ? hour_in_range(widget, (widget->picker_hour / 12U) * 12U + value % 12U)
          : time_in_range(widget, widget->picker_hour, value);
      const float dot_size = 34.0F;
      const plainroot_ui_rect_v1 dot{sizeof(dot), px - dot_size * 0.5F,
          py - dot_size * 0.5F, dot_size, dot_size};
      if (selected && !emit_picker_ellipse(context, commands,
              PLAINROOT_UI_COLOR_PRIMARY_V3, dot)) return false;
      if (!emit_picker_text(context, widget, commands,
              number_text(context, value, 2),
              !available ? PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3
                  : selected ? PLAINROOT_UI_COLOR_ON_PRIMARY_V3
                             : PLAINROOT_UI_COLOR_ON_SURFACE_V3,
              px, py, PLAINROOT_UI_TEXT_LTR)) return false;
    }
    const float hand_value = widget->picker_time_segment == 0
        ? static_cast<float>(widget->picker_use_24_hour_time
              ? (widget->picker_hour == 0 ? 0U
                   : widget->picker_hour <= 12 ? widget->picker_hour % 12U
                                               : widget->picker_hour - 12U)
              : hour_display % 12U)
        : static_cast<float>(widget->picker_minute) / 5.0F;
    const float hand_angle = hand_value * 6.28318530718F / 12.0F -
                             1.57079632679F;
    const float hand_radius = widget->picker_time_segment == 0 &&
            widget->picker_use_24_hour_time &&
            (widget->picker_hour == 0 || widget->picker_hour > 12)
        ? inner_text_radius : outer_text_radius;
    if (!emit_hand(context, commands, cx, cy,
            cx + std::cos(hand_angle) * hand_radius,
            cy + std::sin(hand_angle) * hand_radius,
            2.0F, PLAINROOT_UI_COLOR_PRIMARY_V3)) return false;
    const plainroot_ui_rect_v1 center{sizeof(center), cx - 4.0F, cy - 4.0F,
                                      8.0F, 8.0F};
    if (!emit_picker_ellipse(context, commands,
            PLAINROOT_UI_COLOR_PRIMARY_V3, center)) return false;
  } else {
    const std::string hint = widget->picker_use_24_hour_time
        ? number_text(context, widget->picker_hour, 2) + " : " + minute
        : number_text(context, hour_display, 2) + " : " + minute;
    if (!emit_picker_text(context, widget, commands, hint,
            PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, center_x,
            bounds.y + bounds.height * 0.64F,
            PLAINROOT_UI_TEXT_LTR)) return false;
  }
  if (context->focused == widget && !context->pointer_modality) {
    const plainroot_ui_rect_v1 focus{sizeof(focus), bounds.x + 1.0F,
        bounds.y + 1.0F, bounds.width - 2.0F, bounds.height - 2.0F};
    if (!emit_picker_border(context, commands, focus, 2.0F,
            widget->owner->theme.control_radius - 1.0F,
            PLAINROOT_UI_COLOR_OUTLINE_V3)) return false;
  }
  return true;
}

bool date_picker_valid(const plainroot_ui_widget* widget) {
  return widget != nullptr &&
      widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER &&
      plainroot::ui::widgets::owns_widget(widget->owner, widget);
}

bool time_picker_valid(const plainroot_ui_widget* widget) {
  return widget != nullptr &&
      widget->role == PLAINROOT_UI_WIDGET_TIME_PICKER &&
      plainroot::ui::widgets::owns_widget(widget->owner, widget);
}

}  // namespace

namespace plainroot::ui::widgets {

plainroot_ui_result_v1 visit_accessible_dates(const plainroot_ui_widget *widget,
    plainroot_ui_accessible_part_fn visit, void *data) {
  for (uint32_t i = 0; i < 42; ++i) {
    auto date = date_for_cell(widget, i);
    if (!valid_date(date)) continue;
    plainroot_ui_accessible_part_v1 part{};
    part.struct_size = sizeof(part);
    part.role = PLAINROOT_UI_ACCESSIBLE_DATE;
    part.row = i / 7;
    part.column = i % 7;
    part.key = date_number(date);
    const auto &b = widget->bounds;
    const float cell = std::clamp((b.width - 24.0F) / 7.0F, 32.0F, 44.0F);
    const bool rtl = text_direction_internal(widget) == PLAINROOT_UI_TEXT_RTL;
    part.bounds = {sizeof(part.bounds), b.x + (b.width - 7 * cell) / 2 +
        (rtl ? 6 - part.column : part.column) * cell, b.y + 104 + part.row * cell, cell, cell};
    for (auto *parent = widget->parent; parent; parent = parent->parent)
      scroll_project_rect_internal(parent, part.bounds);
    part.actionable = date_in_range(widget, date);
    part.state = part.actionable ? PLAINROOT_UI_WIDGET_STATE_ENABLED : PLAINROOT_UI_WIDGET_STATE_DISABLED;
    if (widget->picker_has_selected_date && same_date(date, widget->picker_selected_date))
      part.state |= PLAINROOT_UI_WIDGET_STATE_SELECTED;
    if (widget->owner->focused == widget && same_date(date, widget->picker_focused_date))
      part.state |= PLAINROOT_UI_WIDGET_STATE_FOCUSED;
    std::string label;
    auto locale = widget->picker_calendar_locale.empty() ? widget->owner->language.c_str() : widget->picker_calendar_locale.c_str();
    if (!calendar::format_date(widget->picker_calendar_system, locale, date, &label))
      return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
    part.name_utf8 = label.c_str();
    part.name_length = label.size();
    visit(data, &part);
  }
  return PLAINROOT_UI_RESULT_OK;
}
plainroot_ui_result_v1 activate_accessible_date(plainroot_ui_widget *widget, uint64_t key) {
  for (uint32_t i = 0; i < 42; ++i) {
    auto date = date_for_cell(widget, i);
    if (date_number(date) == key && date_in_range(widget, date)) return set_date_selected(widget, date, true);
  }
  return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
}
plainroot_ui_result_v1 set_accessible_time(plainroot_ui_widget *widget, double value) {
  if (value < 0 || value >= 1440 || std::floor(value) != value)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const auto minute = static_cast<uint32_t>(value);
  return set_time(widget, minute / 60, minute % 60, true);
}

plainroot_ui_natural_size date_time_picker_natural_size_internal(
    const plainroot_ui_widget* widget) {
  return widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER
      ? plainroot_ui_natural_size{344.0F, 368.0F}
      : plainroot_ui_natural_size{352.0F, 408.0F};
}

float date_time_picker_minimum_width_internal(
    const plainroot_ui_widget* widget) {
  if (widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER)
    return 24.0F + 7.0F * 32.0F;
  return 240.0F + (widget->picker_use_24_hour_time ? 24.0F : 72.0F);
}

bool emit_date_time_picker_internal(
    plainroot_ui_context* context, plainroot_ui_widget* widget,
    plainroot_render_command_list_v2* commands) {
  return widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER
      ? emit_calendar(context, widget, commands)
      : emit_time_picker(context, widget, commands);
}

bool date_time_picker_pointer_internal(plainroot_ui_context* context,
                                       plainroot_ui_widget* widget,
                                       uint32_t event_type, float x, float y) {
  if (widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER) {
    if (event_type == PLAINROOT_UI_EVENT_POINTER_MOVE) {
      const uint32_t cell = cell_index_at(widget, x, y);
      const uint32_t next = cell < 42 ? date_number(date_for_cell(widget, cell)) : 0;
      if (widget->picker_hover_date != next) {
        widget->picker_hover_date = next;
        plainroot::ui::widgets::mark_dirty(context);
      }
      return true;
    }
    if (event_type != PLAINROOT_UI_EVENT_POINTER_UP) return true;
    const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                     PLAINROOT_UI_TEXT_RTL;
    if (y < widget->bounds.y + 52.0F) {
      const float previous_x = rtl
          ? widget->bounds.x + widget->bounds.width - 60.0F
          : widget->bounds.x + 60.0F;
      const float next_x = rtl
          ? widget->bounds.x + 60.0F
          : widget->bounds.x + widget->bounds.width - 60.0F;
      if (std::abs(x - previous_x) < 32.0F) change_displayed_month(widget, -1);
      else if (std::abs(x - next_x) < 32.0F) change_displayed_month(widget, 1);
      return true;
    }
    const uint32_t cell = cell_index_at(widget, x, y);
    if (cell < 42) {
      const Date date = date_for_cell(widget, cell);
      if (date_in_range(widget, date))
        (void)set_date_selected(widget, date, true);
    }
    return true;
  }

  if (event_type == PLAINROOT_UI_EVENT_POINTER_MOVE) {
      const bool over_mode = y >= widget->bounds.y + widget->bounds.height - 48.0F &&
          std::abs(x - (widget->bounds.x + widget->bounds.width * 0.5F)) < 72.0F;
      const uint32_t hover = over_mode ? 3U
        : y >= widget->bounds.y + 24.0F &&
        y <= widget->bounds.y + 72.0F
        ? (x < widget->bounds.x + widget->bounds.width * 0.43F ? 0U
           : x > widget->bounds.x + widget->bounds.width * 0.68F ? 1U : 2U)
        : std::numeric_limits<uint32_t>::max();
    if (hover != widget->picker_time_hover_index) {
      widget->picker_time_hover_index = hover;
      plainroot::ui::widgets::mark_dirty(context);
    }
    return true;
  }
  if (event_type != PLAINROOT_UI_EVENT_POINTER_UP) return true;
  const auto& bounds = widget->bounds;
  if (y > bounds.y + bounds.height - 48.0F &&
      std::abs(x - (bounds.x + bounds.width * 0.5F)) < 72.0F) {
    const uint32_t mode = widget->picker_time_mode == PLAINROOT_UI_TIME_PICKER_DIAL
        ? PLAINROOT_UI_TIME_PICKER_INPUT : PLAINROOT_UI_TIME_PICKER_DIAL;
    widget->picker_time_mode = mode;
    widget->picker_time_digit_buffer.clear();
    plainroot::ui::widgets::mark_dirty(context);
    return true;
  }
  const auto header = time_header_layout(widget);
  if (y < bounds.y + 84.0F) {
    if (!widget->picker_use_24_hour_time && x >= header.period_left &&
        x < header.period_left + header.period_width) {
      widget->picker_time_segment = 2;
      select_hour(widget, (widget->picker_hour + 12U) % 24U);
    } else if (x >= header.hour_left &&
               x <= header.hour_left + header.segment_width) {
      widget->picker_time_segment = 0;
    } else if (x >= header.minute_left &&
               x <= header.minute_left + header.segment_width) {
      widget->picker_time_segment = 1;
    } else {
      const bool left_half = x < header.block_left + header.block_width * 0.51F;
      widget->picker_time_segment = left_half ? 0U : 1U;
    }
    plainroot::ui::widgets::mark_dirty(context);
    return true;
  }
  if (widget->picker_time_mode != PLAINROOT_UI_TIME_PICKER_DIAL) return true;
  const float diameter = std::min(232.0F, bounds.width - 40.0F);
  const float cx = bounds.x + bounds.width * 0.5F;
  const float cy = bounds.y + 244.0F;
  const float dx = x - cx;
  const float dy = y - cy;
  const float radius = std::sqrt(dx * dx + dy * dy);
  if (radius > diameter * 0.5F || radius < 24.0F) return true;
  float angle = std::atan2(dy, dx) + 1.57079632679F;
  if (angle < 0.0F) angle += 6.28318530718F;
  const uint32_t index = static_cast<uint32_t>(std::lround(
      angle * 12.0F / 6.28318530718F)) % 12U;
  if (widget->picker_time_segment == 0) {
    uint32_t hour = (widget->picker_hour / 12U) * 12U + index;
    if (widget->picker_use_24_hour_time) {
      hour = radius < diameter * 0.33F
          ? (index == 0 ? 0U : index + 12U)
          : (index == 0 ? 12U : index);
    }
    if (select_hour(widget, hour) == PLAINROOT_UI_RESULT_OK)
      widget->picker_time_segment = 1;
  } else {
    const uint32_t minute = static_cast<uint32_t>(std::lround(
        angle * 60.0F / 6.28318530718F)) % 60U;
    set_time(widget, widget->picker_hour, minute, true);
  }
  plainroot::ui::widgets::mark_dirty(context);
  return true;
}

bool date_time_picker_consumes_key_internal(const plainroot_ui_widget* widget,
                                            uint32_t key) {
  if (widget == nullptr) return false;
  const bool selection_key = key == PLAINROOT_UI_KEY_LEFT ||
      key == PLAINROOT_UI_KEY_RIGHT || key == PLAINROOT_UI_KEY_UP ||
      key == PLAINROOT_UI_KEY_DOWN || key == PLAINROOT_UI_KEY_ENTER ||
      key == PLAINROOT_UI_KEY_SPACE;
  if (widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER)
    return selection_key || key == PLAINROOT_UI_KEY_HOME ||
        key == PLAINROOT_UI_KEY_END || key == PLAINROOT_UI_KEY_PAGE_UP ||
        key == PLAINROOT_UI_KEY_PAGE_DOWN;
  if (widget->role != PLAINROOT_UI_WIDGET_TIME_PICKER) return false;
  uint32_t digit = 0;
  return selection_key || (widget->picker_time_mode == PLAINROOT_UI_TIME_PICKER_INPUT &&
                           digit_from_key(key, &digit));
}

bool date_time_picker_key_internal(plainroot_ui_context* context,
                                   plainroot_ui_widget* widget,
                                   const plainroot_ui_event_v1* event) {
  if (event->type != PLAINROOT_UI_EVENT_KEY_DOWN) return false;
  if (widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER) {
    Date focus = widget->picker_focused_date;
    if (!valid_date(focus))
      focus = widget->picker_has_selected_date ? widget->picker_selected_date
          : Date{sizeof(Date), static_cast<int32_t>(widget->picker_display_year),
                 widget->picker_display_month, 1};
    const uint32_t key = event->key;
    if (key == PLAINROOT_UI_KEY_LEFT || key == PLAINROOT_UI_KEY_RIGHT) {
      const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                       PLAINROOT_UI_TEXT_RTL;
      int delta = key == PLAINROOT_UI_KEY_RIGHT ? 1 : -1;
      if (rtl) delta = -delta;
      focus = as_date(as_days(focus) + days{delta});
    } else if (key == PLAINROOT_UI_KEY_UP || key == PLAINROOT_UI_KEY_DOWN) {
      focus = as_date(as_days(focus) + days{
          key == PLAINROOT_UI_KEY_DOWN ? 7 : -7});
    } else if (key == PLAINROOT_UI_KEY_HOME || key == PLAINROOT_UI_KEY_END) {
      const uint32_t weekday_index =
          std::chrono::weekday{as_days(focus)}.c_encoding();
      const uint32_t offset = (weekday_index + 7U -
          widget->picker_first_day_of_week) % 7U;
      focus = as_date(as_days(focus) + days{
          key == PLAINROOT_UI_KEY_HOME ? -static_cast<int64_t>(offset)
              : static_cast<int64_t>(6U - offset)});
    } else if (key == PLAINROOT_UI_KEY_PAGE_UP ||
               key == PLAINROOT_UI_KEY_PAGE_DOWN) {
      const int delta = (key == PLAINROOT_UI_KEY_PAGE_UP ? -1 : 1) *
          ((event->modifiers & PLAINROOT_UI_MODIFIER_SHIFT) != 0 ? 12 : 1);
      if (widget->picker_calendar_system == PLAINROOT_UI_CALENDAR_GREGORIAN) {
        const auto current_month =
            year_month{year{focus.year}, month{focus.month}};
        const auto next_month = current_month + months{delta};
        if (next_month.ok()) {
          const auto last = year_month_day_last{
              next_month.year(), month_day_last{next_month.month()}};
          const uint32_t day_value = std::min(
              focus.day, static_cast<uint32_t>(last.day()));
          focus = Date{sizeof(Date), static_cast<int32_t>(next_month.year()),
                       static_cast<uint32_t>(next_month.month()), day_value};
        }
      } else {
        const char* locale = widget->picker_calendar_locale.empty()
            ? "en-US" : widget->picker_calendar_locale.c_str();
        Date shifted{};
        const bool shift_year =
            (event->modifiers & PLAINROOT_UI_MODIFIER_SHIFT) != 0;
        if (calendar::add_months(widget->picker_calendar_system, locale, focus,
                                 shift_year ? (delta / 12) : delta, shift_year,
                                 &shifted))
          focus = shifted;
      }
    } else if (key == PLAINROOT_UI_KEY_ENTER || key == PLAINROOT_UI_KEY_SPACE) {
      if (date_in_range(widget, focus))
        (void)set_date_selected(widget, focus, true);
      return true;
    } else {
      return false;
    }
    if (valid_date(focus) && date_in_range(widget, focus)) {
      widget->picker_focused_date = focus;
      (void)set_calendar_page_for_date(widget, focus);
      plainroot::ui::widgets::mark_dirty(context);
    }
    return true;
  }

  const uint32_t key = event->key;
  if (key == PLAINROOT_UI_KEY_LEFT || key == PLAINROOT_UI_KEY_RIGHT) {
    const uint32_t count = widget->picker_use_24_hour_time ? 2U : 3U;
    int direction = key == PLAINROOT_UI_KEY_LEFT ? -1 : 1;
    if (plainroot::ui::widgets::text_direction_internal(widget) ==
        PLAINROOT_UI_TEXT_RTL)
      direction = -direction;
    widget->picker_time_segment = static_cast<uint32_t>(
        (static_cast<int>(widget->picker_time_segment) +
         static_cast<int>(count) + direction) % static_cast<int>(count));
  } else if (key == PLAINROOT_UI_KEY_UP || key == PLAINROOT_UI_KEY_DOWN) {
    const int direction = key == PLAINROOT_UI_KEY_UP ? 1 : -1;
    if (widget->picker_time_segment == 0)
      select_hour(widget, (widget->picker_hour + 24U + direction) % 24U);
    else if (widget->picker_time_segment == 1)
      set_time(widget, widget->picker_hour,
               (widget->picker_minute + 60U + direction) % 60U, true);
    else
      select_hour(widget, (widget->picker_hour + 12U) % 24U);
    return true;
  } else if (key == PLAINROOT_UI_KEY_ENTER || key == PLAINROOT_UI_KEY_SPACE) {
    widget->picker_time_mode = widget->picker_time_mode ==
            PLAINROOT_UI_TIME_PICKER_DIAL
        ? PLAINROOT_UI_TIME_PICKER_INPUT : PLAINROOT_UI_TIME_PICKER_DIAL;
    widget->picker_time_digit_buffer.clear();
  } else if (widget->picker_time_mode == PLAINROOT_UI_TIME_PICKER_INPUT) {
    uint32_t digit = 0;
    if (!digit_from_key(key, &digit)) return false;
    const auto now = std::chrono::steady_clock::now();
    if (widget->picker_time_digit_segment != widget->picker_time_segment ||
        now - widget->picker_time_digit_at > std::chrono::seconds(1))
      widget->picker_time_digit_buffer.clear();
    widget->picker_time_digit_segment = widget->picker_time_segment;
    widget->picker_time_digit_at = now;
    widget->picker_time_digit_buffer.push_back(static_cast<char>('0' + digit));
    if (widget->picker_time_digit_buffer.size() > 2)
      widget->picker_time_digit_buffer.erase(0, 1);
    if (widget->picker_time_digit_buffer.size() == 2) {
      uint32_t value = 0;
      const auto parsed = std::from_chars(widget->picker_time_digit_buffer.data(),
          widget->picker_time_digit_buffer.data() +
              widget->picker_time_digit_buffer.size(), value);
      if (parsed.ec == std::errc{}) {
        if (widget->picker_time_segment == 0) {
          const uint32_t maximum = widget->picker_use_24_hour_time ? 23U : 12U;
          const uint32_t minimum = widget->picker_use_24_hour_time ? 0U : 1U;
          if (value >= minimum && value <= maximum) {
            if (!widget->picker_use_24_hour_time) {
              const uint32_t period = widget->picker_hour / 12U;
              value = period * 12U + value % 12U;
            }
            select_hour(widget, value);
          }
        } else if (widget->picker_time_segment == 1) {
          if (value <= 59U)
            set_time(widget, widget->picker_hour, value, true);
        }
      }
      widget->picker_time_digit_buffer.clear();
    }
  } else {
    return false;
  }
  plainroot::ui::widgets::mark_dirty(context);
  return true;
}

plainroot_ui_result_v1 date_time_picker_ensure_accessible_name_internal(
    plainroot_ui_widget* widget) {
  if (widget->accessible_name.empty())
    widget->accessible_name = widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER
        ? "Date picker" : "Time picker";
  return PLAINROOT_UI_RESULT_OK;
}

}  // namespace plainroot::ui::widgets

extern "C" plainroot_ui_widget *plainroot_ui_date_picker_create_v1(
    plainroot_ui_context *context,
    const plainroot_ui_date_picker_options_v1 *options, float flex_weight) {
  if (context == nullptr || options == nullptr ||
      options->struct_size < sizeof(*options) ||
      options->month_name_count != (options->month_names != nullptr ? 12U : 0U) ||
      options->weekday_name_count != (options->weekday_names != nullptr ? 7U : 0U) ||
      options->has_selected_date > 1 || options->has_today > 1 ||
      options->has_minimum_date > 1 || options->has_maximum_date > 1 ||
      options->first_day_of_week > PLAINROOT_UI_DATE_PICKER_FIRST_WEEKDAY_LOCALE ||
      ((options->has_minimum_date != 0) && !valid_date(options->minimum_date)) ||
      ((options->has_maximum_date != 0) && !valid_date(options->maximum_date)) ||
      ((options->has_selected_date != 0) && !valid_date(options->selected_date)) ||
      ((options->has_today != 0) && !valid_date(options->today)) ||
      (options->has_minimum_date && options->has_maximum_date &&
       as_days(options->minimum_date) > as_days(options->maximum_date)) ||
      (options->has_selected_date &&
       ((options->has_minimum_date && as_days(options->selected_date) <
                                      as_days(options->minimum_date)) ||
        (options->has_maximum_date && as_days(options->selected_date) >
                                      as_days(options->maximum_date)))) ||
      (!options->has_selected_date &&
       (options->displayed_year < 1 || options->displayed_year > 9999 ||
        options->displayed_month < 1 || options->displayed_month > 12)))
    return nullptr;
  plainroot_ui_widget* widget = nullptr;
  try {
    std::array<std::string, 12> month_names;
    std::array<std::string, 7> weekday_names;
    std::string accessible_label;
    uint32_t first_weekday = options->first_day_of_week;
    const bool locale_weekday =
        first_weekday == PLAINROOT_UI_DATE_PICKER_FIRST_WEEKDAY_LOCALE;
    const char* locale = context->language.empty() ? "en-US" : context->language.c_str();
    if ((options->month_names == nullptr || options->weekday_names == nullptr ||
         locale_weekday) &&
        !calendar::localized_date_picker_labels(
            locale, options->month_names == nullptr ? &month_names : nullptr,
            options->weekday_names == nullptr ? &weekday_names : nullptr,
            locale_weekday ? &first_weekday : nullptr))
      return nullptr;
    for (size_t index = 0; index < options->month_name_count; ++index)
      if (!copy_string(options->month_names[index], month_names[index]))
        return nullptr;
    for (size_t index = 0; index < options->weekday_name_count; ++index)
      if (!copy_string(options->weekday_names[index], weekday_names[index]))
        return nullptr;
    if (!copy_string(options->accessible_name, accessible_label, true))
      return nullptr;
    widget = plainroot::ui::widgets::create_widget_internal(
        context, PLAINROOT_UI_WIDGET_DATE_PICKER, flex_weight);
    if (widget == nullptr) return nullptr;
    widget->picker_has_selected_date = options->has_selected_date != 0;
    widget->picker_has_today = options->has_today != 0;
    widget->picker_has_minimum_date = options->has_minimum_date != 0;
    widget->picker_has_maximum_date = options->has_maximum_date != 0;
    widget->picker_selected_date = options->selected_date;
    widget->picker_today = options->today;
    widget->picker_minimum_date = options->minimum_date;
    widget->picker_maximum_date = options->maximum_date;
    widget->picker_first_day_of_week = first_weekday;
    if (widget->picker_has_selected_date) {
      widget->picker_display_year = static_cast<uint32_t>(options->selected_date.year);
      widget->picker_display_month = options->selected_date.month;
      widget->picker_focused_date = options->selected_date;
    } else {
      widget->picker_display_year = options->displayed_year;
      widget->picker_display_month = options->displayed_month;
      widget->picker_focused_date = Date{sizeof(Date),
          static_cast<int32_t>(options->displayed_year),
          options->displayed_month, 1};
    }
    widget->picker_month_names = std::move(month_names);
    widget->picker_weekday_names = std::move(weekday_names);
    widget->picker_calendar_locale = locale;
    widget->accessible_name = std::move(accessible_label);
    if (plainroot::ui::widgets::date_time_picker_ensure_accessible_name_internal(
            widget) != PLAINROOT_UI_RESULT_OK ||
        (widget->picker_has_selected_date &&
         set_date_selected(widget, widget->picker_selected_date, false) !=
             PLAINROOT_UI_RESULT_OK)) {
      (void)plainroot_ui_widget_destroy_subtree_v1(widget);
      return nullptr;
    }
    widget->value_changed = options->changed;
    widget->callback_data = options->user_data;
    return widget;
  } catch (const std::bad_alloc&) {
    if (widget != nullptr)
      (void)plainroot_ui_widget_destroy_subtree_v1(widget);
    return nullptr;
  } catch (...) {
    if (widget != nullptr)
      (void)plainroot_ui_widget_destroy_subtree_v1(widget);
    return nullptr;
  }
}

extern "C" plainroot_ui_result_v1 plainroot_ui_date_picker_get_date_v1(
    const plainroot_ui_widget* picker, plainroot_core_civil_date_v1* date,
    uint32_t* has_date) {
  if (!date_picker_valid(picker) || date == nullptr || has_date == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (date->struct_size < sizeof(*date))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const uint32_t output_size = date->struct_size;
  *date = picker->picker_selected_date;
  date->struct_size = output_size;
  *has_date = picker->picker_has_selected_date ? 1U : 0U;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_date_picker_set_date_v1(
    plainroot_ui_widget* picker, const plainroot_core_civil_date_v1* date) {
  if (!date_picker_valid(picker) || date == nullptr || !valid_date(*date) ||
      !date_in_range(picker, *date)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return set_date_selected(picker, *date, false);
}

extern "C" plainroot_ui_result_v1
plainroot_ui_date_picker_set_calendar_system_v1(
    plainroot_ui_widget* picker, uint32_t calendar_system) {
  if (!date_picker_valid(picker) ||
      (calendar_system != PLAINROOT_UI_CALENDAR_GREGORIAN &&
       calendar_system != PLAINROOT_UI_CALENDAR_ISLAMIC_CIVIL &&
       calendar_system != PLAINROOT_UI_CALENDAR_HEBREW))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (picker->picker_calendar_system == calendar_system)
    return PLAINROOT_UI_RESULT_OK;

  try {
    const Date base_date = picker->picker_has_selected_date
        ? picker->picker_selected_date : picker->picker_focused_date;
    if (!valid_date(base_date)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

    uint32_t next_year = static_cast<uint32_t>(base_date.year);
    uint32_t next_month = base_date.month;
    calendar::MonthPage page;
    std::string accessibility_value;
    if (calendar_system != PLAINROOT_UI_CALENDAR_GREGORIAN) {
      int32_t calendar_year = 0;
      uint32_t calendar_month = 0;
      uint32_t calendar_day = 0;
      if (!calendar::fields_for_date(calendar_system,
              picker->picker_calendar_locale.c_str(), base_date, &calendar_year,
              &calendar_month, &calendar_day) || calendar_year < 1 ||
          calendar_year > 9999 ||
          !calendar::build_month_page(calendar_system,
              picker->picker_calendar_locale.c_str(), calendar_year,
              calendar_month, picker->picker_first_day_of_week, &page))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      next_year = static_cast<uint32_t>(calendar_year);
      next_month = calendar_month;
      if (picker->picker_has_selected_date) {
        const Date selected = picker->picker_selected_date;
        if (!calendar::format_date(calendar_system,
                picker->picker_calendar_locale.c_str(), selected,
                &accessibility_value))
          accessibility_value = number_text(picker->owner,
              static_cast<uint32_t>(selected.year), 4) + "-" +
              number_text(picker->owner, selected.month, 2) + "-" +
              number_text(picker->owner, selected.day, 2);
      }
    } else if (picker->picker_has_selected_date) {
      const Date selected = picker->picker_selected_date;
      accessibility_value = number_text(picker->owner,
          static_cast<uint32_t>(selected.year), 4) + "-" +
          number_text(picker->owner, selected.month, 2) + "-" +
          number_text(picker->owner, selected.day, 2);
    }

    picker->picker_calendar_system = calendar_system;
    picker->picker_display_year = next_year;
    picker->picker_display_month = next_month;
    if (calendar_system == PLAINROOT_UI_CALENDAR_GREGORIAN) {
      picker->picker_calendar_title.clear();
    } else {
      picker->picker_calendar_title = std::move(page.title);
      picker->picker_calendar_cells = std::move(page.dates);
      picker->picker_calendar_cell_days = std::move(page.day_numbers);
      picker->picker_calendar_cell_in_month = std::move(page.in_month);
    }
    if (picker->picker_has_selected_date) {
      picker->picker_focused_date = picker->picker_selected_date;
      picker->accessibility_value = std::move(accessibility_value);
    }
    plainroot::ui::widgets::mark_dirty(picker->owner);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" plainroot_ui_result_v1
plainroot_ui_date_picker_get_calendar_system_v1(
    const plainroot_ui_widget* picker, uint32_t* calendar_system) {
  if (!date_picker_valid(picker) || calendar_system == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *calendar_system = picker->picker_calendar_system;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_date_picker_get_displayed_month_v1(
    const plainroot_ui_widget* picker, uint32_t* year, uint32_t* month) {
  if (!date_picker_valid(picker) || year == nullptr || month == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *year = picker->picker_display_year;
  *month = picker->picker_display_month;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_date_picker_get_month_count_for_year_v1(
    const plainroot_ui_widget* picker, uint32_t year,
    uint32_t* month_count) {
  if (!date_picker_valid(picker) || month_count == nullptr || year < 1 ||
      year > 9999)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (picker->picker_calendar_system == PLAINROOT_UI_CALENDAR_GREGORIAN) {
    *month_count = 12;
    return PLAINROOT_UI_RESULT_OK;
  }
  try {
    uint32_t count = 0;
    if (!calendar::month_count_for_year(picker->picker_calendar_system,
            picker->picker_calendar_locale.c_str(), static_cast<int32_t>(year),
            &count))
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    *month_count = count;
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" plainroot_ui_result_v1
plainroot_ui_date_picker_set_displayed_month_v1(
    plainroot_ui_widget* picker, uint32_t year, uint32_t month) {
  if (!date_picker_valid(picker) || year < 1 || year > 9999 ||
      month < 1 || month > 13) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    Date first_date{};
    if (picker->picker_calendar_system == PLAINROOT_UI_CALENDAR_GREGORIAN) {
      if (month > 12) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      first_date = Date{sizeof(Date), static_cast<int32_t>(year), month, 1};
      if (!valid_date(first_date)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      picker->picker_display_year = year;
      picker->picker_display_month = month;
      picker->picker_calendar_title.clear();
    } else {
      uint32_t month_count = 0;
      if (!calendar::month_count_for_year(picker->picker_calendar_system,
              picker->picker_calendar_locale.c_str(), static_cast<int32_t>(year),
              &month_count) || month > month_count ||
          !calendar::date_for_fields(picker->picker_calendar_system,
              picker->picker_calendar_locale.c_str(), static_cast<int32_t>(year),
              month, 1, &first_date) || !set_calendar_page(picker, year, month))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
    picker->picker_focused_date = first_date;
    plainroot::ui::widgets::mark_dirty(picker->owner);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" plainroot_ui_widget *plainroot_ui_time_picker_create_v1(
    plainroot_ui_context *context,
    const plainroot_ui_time_picker_options_v1 *options, float flex_weight) {
  if (context == nullptr || options == nullptr ||
      options->struct_size < sizeof(*options) || !valid_time(options->initial_time) ||
      options->use_24_hour_time > 1 ||
      (options->mode != PLAINROOT_UI_TIME_PICKER_DIAL &&
       options->mode != PLAINROOT_UI_TIME_PICKER_INPUT)) return nullptr;
  plainroot_ui_widget* widget = nullptr;
  try {
    std::string am_label;
    std::string pm_label;
    std::string dial_mode_label;
    std::string input_mode_label;
    std::string accessible_label;
    const bool is_24_hour = options->use_24_hour_time != 0;
    if (!copy_string(options->am_label, am_label, is_24_hour) ||
        !copy_string(options->pm_label, pm_label, is_24_hour) ||
        !copy_string(options->dial_mode_label, dial_mode_label) ||
        !copy_string(options->input_mode_label, input_mode_label) ||
        !copy_string(options->accessible_name, accessible_label, true))
      return nullptr;
    widget = plainroot::ui::widgets::create_widget_internal(
        context, PLAINROOT_UI_WIDGET_TIME_PICKER, flex_weight);
    if (widget == nullptr) return nullptr;
    widget->picker_hour = options->initial_time.hour;
    widget->picker_minute = options->initial_time.minute;
    widget->picker_second = 0;
    widget->picker_nanosecond = 0;
    widget->picker_use_24_hour_time = options->use_24_hour_time != 0;
    widget->picker_time_mode = options->mode;
    widget->picker_am_label = std::move(am_label);
    widget->picker_pm_label = std::move(pm_label);
    widget->picker_dial_mode_name = std::move(dial_mode_label);
    widget->picker_input_mode_name = std::move(input_mode_label);
    widget->accessible_name = std::move(accessible_label);
    if (plainroot::ui::widgets::date_time_picker_ensure_accessible_name_internal(
            widget) != PLAINROOT_UI_RESULT_OK ||
        set_time(widget, widget->picker_hour, widget->picker_minute, false) !=
            PLAINROOT_UI_RESULT_OK) {
      (void)plainroot_ui_widget_destroy_subtree_v1(widget);
      return nullptr;
    }
    widget->value_changed = options->changed;
    widget->callback_data = options->user_data;
    return widget;
  } catch (const std::bad_alloc&) {
    if (widget != nullptr)
      (void)plainroot_ui_widget_destroy_subtree_v1(widget);
    return nullptr;
  } catch (...) {
    if (widget != nullptr)
      (void)plainroot_ui_widget_destroy_subtree_v1(widget);
    return nullptr;
  }
}

extern "C" plainroot_ui_result_v1 plainroot_ui_time_picker_get_time_v1(
    const plainroot_ui_widget* picker,
    plainroot_core_time_of_day_v1* time) {
  if (!time_picker_valid(picker) || time == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (time->struct_size < sizeof(*time))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const uint32_t size = time->struct_size;
  *time = {sizeof(*time), picker->picker_hour, picker->picker_minute,
           picker->picker_second, picker->picker_nanosecond};
  time->struct_size = size;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_time_picker_set_time_v1(
    plainroot_ui_widget* picker,
    const plainroot_core_time_of_day_v1* time) {
  if (!time_picker_valid(picker) || time == nullptr || !valid_time(*time))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return set_time(picker, time->hour, time->minute, false);
}

extern "C" plainroot_ui_result_v1 plainroot_ui_time_picker_set_bounds_v1(
    plainroot_ui_widget* picker, const plainroot_core_time_of_day_v1* minimum,
    const plainroot_core_time_of_day_v1* maximum) {
  if (!time_picker_valid(picker) ||
      (minimum != nullptr && !valid_time(*minimum)) ||
      (maximum != nullptr && !valid_time(*maximum)))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const uint32_t lower = minimum != nullptr ? minimum->hour * 60U + minimum->minute : 0U;
  const uint32_t upper = maximum != nullptr ? maximum->hour * 60U + maximum->minute : 1439U;
  const uint32_t selected = picker->picker_hour * 60U + picker->picker_minute;
  if (lower > selected || upper < selected)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (lower == picker->picker_minimum_minute_of_day &&
      upper == picker->picker_maximum_minute_of_day)
    return PLAINROOT_UI_RESULT_OK;
  picker->picker_minimum_minute_of_day = lower;
  picker->picker_maximum_minute_of_day = upper;
  plainroot::ui::widgets::mark_dirty(picker->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_time_picker_get_mode_v1(
    const plainroot_ui_widget* picker, uint32_t* mode) {
  if (!time_picker_valid(picker) || mode == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *mode = picker->picker_time_mode;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_time_picker_set_mode_v1(
    plainroot_ui_widget* picker, uint32_t mode) {
  if (!time_picker_valid(picker) ||
      (mode != PLAINROOT_UI_TIME_PICKER_DIAL &&
       mode != PLAINROOT_UI_TIME_PICKER_INPUT))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  picker->picker_time_mode = mode;
  picker->picker_time_digit_buffer.clear();
  plainroot::ui::widgets::mark_dirty(picker->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_date_time_picker_set_changed_v1(
    plainroot_ui_widget* picker, plainroot_ui_value_changed_fn changed,
    void* user_data) {
  if (!date_picker_valid(picker) && !time_picker_valid(picker))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  picker->value_changed = changed;
  picker->callback_data = user_data;
  return PLAINROOT_UI_RESULT_OK;
}
