#include "test_support.hpp"

#include <array>
#include <cmath>
#include <numbers>

using namespace ui_test;

namespace {

bool key(plainroot_ui_context* context, uint32_t code) {
  const auto input = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, code);
  uint8_t handled = 0;
  if (plainroot_ui_context_handle_event_v2(context, &input, &handled) ==
          PLAINROOT_UI_RESULT_OK && handled != 0)
    return true;
  std::cerr << "Picker did not handle key " << code << '\n';
  return false;
}

bool tab(plainroot_ui_context* context) {
  const auto release = event(PLAINROOT_UI_EVENT_KEY_UP, 0, 0, PLAINROOT_UI_KEY_TAB);
  return key(context, PLAINROOT_UI_KEY_TAB) &&
      plainroot_ui_context_handle_event_v1(context, &release) == PLAINROOT_UI_RESULT_OK;
}

bool localized_calendar_start(const char* language, uint32_t day) {
  Context context(PLAINROOT_UI_TEXT_LTR, language);
  if (!context) return false;
  plainroot_ui_date_picker_options_v1 options{};
  options.struct_size = sizeof(options);
  options.has_selected_date = 1;
  options.selected_date = {sizeof(options.selected_date), 2026, 9, 16};
  options.first_day_of_week = PLAINROOT_UI_DATE_PICKER_FIRST_WEEKDAY_LOCALE;
  auto* root = plainroot_ui_box_create_v1(context.get(), PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  auto* picker = plainroot_ui_date_picker_create_v1(context.get(), &options, 0.0F);
  if (!require(picker != nullptr, "creates a calendar with locale labels") ||
      !add(root, picker) ||
      plainroot_ui_context_set_root_v1(context.get(), root) != PLAINROOT_UI_RESULT_OK ||
      !layout(context.get(), 0, 0, 360, 430) ||
      !tab(context.get()) ||
      !key(context.get(), PLAINROOT_UI_KEY_HOME) ||
      !key(context.get(), PLAINROOT_UI_KEY_ENTER))
    return false;
  plainroot_core_civil_date_v1 date{sizeof(date), 0, 0, 0};
  uint32_t has_date = 0;
  return require(plainroot_ui_date_picker_get_date_v1(picker, &date, &has_date) ==
                     PLAINROOT_UI_RESULT_OK && has_date &&
                     date.year == 2026 && date.month == 9 && date.day == day,
                 "Home selects the locale's first weekday");
}

bool time_bounds() {
  Context context;
  if (!context) return false;
  unsigned changes = 0;
  plainroot_ui_time_picker_options_v1 options{};
  options.struct_size = sizeof(options);
  options.initial_time = {sizeof(options.initial_time), 9, 45, 0, 0};
  options.use_24_hour_time = 1;
  options.mode = PLAINROOT_UI_TIME_PICKER_INPUT;
  options.dial_mode_label = {"Clock", 5};
  options.input_mode_label = {"Keyboard", 8};
  auto* root = plainroot_ui_box_create_v1(context.get(), PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  auto* picker = plainroot_ui_time_picker_create_v1(context.get(), &options, 0);
  if (!require(picker != nullptr, "creates a time picker") ||
      plainroot_ui_date_time_picker_set_changed_v1(
          picker, [](void* data, plainroot_ui_widget*) {
            ++*static_cast<unsigned*>(data);
          }, &changes) != PLAINROOT_UI_RESULT_OK ||
      !add(root, picker) ||
      plainroot_ui_context_set_root_v1(context.get(), root) != PLAINROOT_UI_RESULT_OK ||
      !layout(context.get(), 0, 0, 360, 430))
    return false;

  const plainroot_core_time_of_day_v1 minimum{sizeof(minimum), 9, 45, 0, 0};
  const plainroot_core_time_of_day_v1 maximum{sizeof(maximum), 10, 15, 0, 0};
  const plainroot_core_time_of_day_v1 outside{sizeof(outside), 10, 16, 0, 0};
  const auto has_time = [picker](uint32_t hour, uint32_t minute) {
    plainroot_core_time_of_day_v1 value{sizeof(value), 0, 0, 0, 0};
    return plainroot_ui_time_picker_get_time_v1(picker, &value) == PLAINROOT_UI_RESULT_OK &&
           value.hour == hour && value.minute == minute;
  };
  const auto dial_minute = [&](uint32_t minute) {
    const auto rect = bounds(picker);
    const float angle = std::numbers::pi_v<float> * (static_cast<float>(minute) / 30.0F - 0.5F);
    const float x = rect.x + rect.width * 0.5F + 95.0F * std::cos(angle);
    const float y = rect.y + 244.0F + 95.0F * std::sin(angle);
    for (const auto type : {PLAINROOT_UI_EVENT_POINTER_DOWN, PLAINROOT_UI_EVENT_POINTER_UP}) {
      const auto pointer = event(type, x, y);
      if (plainroot_ui_context_handle_event_v1(context.get(), &pointer) != PLAINROOT_UI_RESULT_OK)
        return false;
    }
    return true;
  };
  if (!require(plainroot_ui_time_picker_set_bounds_v1(picker, &minimum, &maximum) ==
                   PLAINROOT_UI_RESULT_OK, "accepts inclusive same-day limits") ||
      !require(plainroot_ui_time_picker_set_bounds_v1(picker, &maximum, &minimum) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
                   plainroot_ui_time_picker_set_time_v1(picker, &outside) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT && has_time(9, 45) && changes == 0,
               "failed limit replacement preserves the selected value and existing limits") ||
      !tab(context.get()) ||
      !key(context.get(), PLAINROOT_UI_KEY_UP) ||
      !require(has_time(10, 15) && changes == 1,
               "hour adjustment reaches the allowed minutes of an adjacent hour") ||
      !key(context.get(), PLAINROOT_UI_KEY_RIGHT) ||
      !key(context.get(), PLAINROOT_UI_KEY_UP) ||
      !key(context.get(), PLAINROOT_UI_KEY_CHARACTER_BASE_V1 + '1') ||
      !key(context.get(), PLAINROOT_UI_KEY_CHARACTER_BASE_V1 + '6') ||
      !require(has_time(10, 15) && changes == 1,
               "out-of-range arrow and typed minute choices preserve the selected time") ||
      !key(context.get(), PLAINROOT_UI_KEY_ENTER) ||
      !dial_minute(16) ||
      !require(has_time(10, 15) && changes == 1,
               "out-of-range dial choices preserve the selected time"))
    return false;
  return require(plainroot_ui_time_picker_set_bounds_v1(picker, &minimum, nullptr) ==
                     PLAINROOT_UI_RESULT_OK &&
                     plainroot_ui_time_picker_set_time_v1(picker, &outside) ==
                     PLAINROOT_UI_RESULT_OK && has_time(10, 16) && changes == 1,
                 "clearing the upper limit permits the time without emitting user changes") &&
      dial_minute(17) && require(has_time(10, 17) && changes == 2,
                                "the dial selects individual minutes inside the limits");
}

}  // namespace

int main() {
  Context context;
  if (!require(static_cast<bool>(context), "UI context creation")) return 1;

  constexpr std::array<const char*, 12> month_labels{
      "Jan", "Feb", "Mar", "Apr", "May", "Jun",
      "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  constexpr std::array<const char*, 7> weekday_labels{
      "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  std::array<plainroot_ui_string_v1, month_labels.size()> months{};
  std::array<plainroot_ui_string_v1, weekday_labels.size()> weekdays{};
  for (size_t index = 0; index < months.size(); ++index)
    months[index] = {month_labels[index], 3};
  for (size_t index = 0; index < weekdays.size(); ++index)
    weekdays[index] = {weekday_labels[index], 3};

  plainroot_ui_date_picker_options_v1 options{};
  options.struct_size = sizeof(options);
  options.has_selected_date = 1;
  options.selected_date = {sizeof(plainroot_core_civil_date_v1), 2024, 1, 1};
  options.first_day_of_week = 0;
  options.month_names = months.data();
  options.month_name_count = months.size();
  options.weekday_names = weekdays.data();
  options.weekday_name_count = weekdays.size();
  options.accessible_name = {"Date", 4};

  auto* picker = plainroot_ui_date_picker_create_v1(
      context.get(), &options, 0.0F);
  if (!require(picker != nullptr, "creates a date picker") ||
      plainroot_ui_date_picker_set_calendar_system_v1(
          picker, PLAINROOT_UI_CALENDAR_HEBREW) != PLAINROOT_UI_RESULT_OK)
    return 1;

  uint32_t leap_month_count = 0;
  uint32_t common_month_count = 0;
  if (!require(plainroot_ui_date_picker_get_month_count_for_year_v1(
                   picker, 5784, &leap_month_count) == PLAINROOT_UI_RESULT_OK &&
                   leap_month_count == 13,
               "reports thirteen ordinals for a Hebrew leap year") ||
      !require(plainroot_ui_date_picker_get_month_count_for_year_v1(
                   picker, 5783, &common_month_count) == PLAINROOT_UI_RESULT_OK &&
                   common_month_count == 12,
               "reports twelve ordinals for a Hebrew common year"))
    return 1;

  uint32_t year = 0;
  uint32_t month = 0;
  for (uint32_t test_year : {5783U, 5784U}) {
    const auto count = test_year == 5783 ? common_month_count : leap_month_count;
    for (uint32_t ordinal = 1; ordinal <= count; ++ordinal) {
      if (!require(plainroot_ui_date_picker_set_displayed_month_v1(
                       picker, test_year, ordinal) == PLAINROOT_UI_RESULT_OK &&
                       plainroot_ui_date_picker_get_displayed_month_v1(
                           picker, &year, &month) == PLAINROOT_UI_RESULT_OK &&
                       year == test_year && month == ordinal,
                   "every Hebrew month ordinal can be displayed"))
        return 1;
    }
  }

  if (!require(plainroot_ui_date_picker_set_displayed_month_v1(
                   picker, 5783, 13) == PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "rejects a non-existent month ordinal") ||
      plainroot_ui_date_picker_get_displayed_month_v1(
          picker, &year, &month) != PLAINROOT_UI_RESULT_OK || year != 5784 ||
      month != 13)
    return 1;

  const plainroot_core_civil_date_v1 unsupported_date{
      sizeof(plainroot_core_civil_date_v1), 9999, 12, 31};
  if (!require(plainroot_ui_date_picker_set_date_v1(
                   picker, &unsupported_date) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "rejects a date outside the calendar year range"))
    return 1;

  const plainroot_core_civil_date_v1 invalid_day{
      sizeof(plainroot_core_civil_date_v1), 2024, 1, 257};
  if (!require(plainroot_ui_date_picker_set_date_v1(picker, &invalid_day) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "rejects oversized day values before converting them"))
    return 1;

  plainroot_core_civil_date_v1 selected{};
  selected.struct_size = sizeof(selected);
  uint32_t has_date = 0;
  if (!require(plainroot_ui_date_picker_get_date_v1(
                   picker, &selected, &has_date) == PLAINROOT_UI_RESULT_OK &&
                   has_date == 1 && selected.year == 2024 &&
                   selected.month == 1 && selected.day == 1,
               "failed date changes leave the previous selection intact"))
    return 1;

  // 1 Nisan falls in ordinal 7 in a common year and ordinal 8 in a leap year.
  struct HebrewMonthCase {
    plainroot_core_civil_date_v1 civil_date;
    uint32_t year;
    uint32_t ordinal;
  };
  constexpr HebrewMonthCase nisan[] = {
      {{sizeof(selected), 2023, 3, 23}, 5783, 7},
      {{sizeof(selected), 2024, 4, 9}, 5784, 8},
  };
  for (const auto& expected : nisan) {
    if (!require(plainroot_ui_date_picker_set_date_v1(picker, &expected.civil_date) ==
                     PLAINROOT_UI_RESULT_OK &&
                     plainroot_ui_date_picker_get_displayed_month_v1(
                         picker, &year, &month) == PLAINROOT_UI_RESULT_OK &&
                     year == expected.year && month == expected.ordinal,
                 "civil dates map to the Hebrew ordinal for their year"))
      return 1;
  }

  if (!localized_calendar_start("en-US", 13) ||
      !localized_calendar_start("de-DE", 14) || !time_bounds())
    return 1;

  std::cout << "UI date and time picker tests passed\n";
  return 0;
}
