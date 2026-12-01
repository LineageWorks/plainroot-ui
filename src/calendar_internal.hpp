#pragma once

#include <plainroot/core/datetime.h>

#include <array>
#include <cstdint>
#include <string>

namespace plainroot::ui::widgets::calendar_internal {

struct MonthPage {
  std::string title;
  std::array<plainroot_core_civil_date_v1, 42> dates{};
  std::array<uint32_t, 42> day_numbers{};
  std::array<bool, 42> in_month{};
};

bool valid_date(const plainroot_core_civil_date_v1& date);
bool localized_date_picker_labels(const char* language_tag,
                                  std::array<std::string, 12>* months,
                                  std::array<std::string, 7>* weekdays,
                                  uint32_t* first_weekday);
bool fields_for_date(uint32_t calendar_system, const char* language_tag,
                     const plainroot_core_civil_date_v1& date,
                     int32_t* year, uint32_t* month, uint32_t* day);
bool date_for_fields(uint32_t calendar_system, const char* language_tag,
                     int32_t year, uint32_t month, uint32_t day,
                     plainroot_core_civil_date_v1* date);
bool month_count_for_year(uint32_t calendar_system, const char* language_tag,
                          int32_t year, uint32_t* count);
bool build_month_page(uint32_t calendar_system, const char* language_tag,
                      int32_t year, uint32_t month,
                      uint32_t first_day_of_week, MonthPage* output);
bool add_months(uint32_t calendar_system, const char* language_tag,
                const plainroot_core_civil_date_v1& date, int32_t amount,
                bool years, plainroot_core_civil_date_v1* output);
bool format_date(uint32_t calendar_system, const char* language_tag,
                 const plainroot_core_civil_date_v1& date,
                 std::string* output);

}  // namespace plainroot::ui::widgets::calendar_internal
