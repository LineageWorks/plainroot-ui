#include "test_support.hpp"

#include <array>

using namespace ui_test;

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

  if (!require(plainroot_ui_date_picker_set_displayed_month_v1(
                   picker, 5784, 13) == PLAINROOT_UI_RESULT_OK,
               "accepts the final valid ordinal in a leap year"))
    return 1;
  uint32_t year = 0;
  uint32_t month = 0;
  if (plainroot_ui_date_picker_get_displayed_month_v1(
          picker, &year, &month) != PLAINROOT_UI_RESULT_OK || year != 5784 ||
      month != 13)
    return 1;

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

  plainroot_core_civil_date_v1 selected{};
  selected.struct_size = sizeof(selected);
  uint32_t has_date = 0;
  if (!require(plainroot_ui_date_picker_get_date_v1(
                   picker, &selected, &has_date) == PLAINROOT_UI_RESULT_OK &&
                   has_date == 1 && selected.year == 2024 &&
                   selected.month == 1 && selected.day == 1,
               "failed date changes leave the previous selection intact"))
    return 1;

  std::cout << "UI calendar API tests passed\n";
  return 0;
}
