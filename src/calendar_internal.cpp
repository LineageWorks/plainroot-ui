#include "calendar_internal.hpp"

#include <plainroot/ui/widgets.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <memory>
#include <string_view>
#include <vector>

#include <unicode/ucal.h>
#include <unicode/udat.h>
#include <unicode/udatpg.h>
#include <unicode/uloc.h>
#include <unicode/ustring.h>

namespace plainroot::ui::widgets::calendar_internal {
namespace {

using Date = plainroot_core_civil_date_v1;
using namespace std::chrono;

constexpr int64_t kMillisecondsPerDay = 86'400'000;
constexpr int32_t kAdarIMonthIndex = 5;  // ICU reserves this slot in common years.
constexpr double kNoonMilliseconds = 43'200'000.0;
constexpr UChar kUtc[] = {0x0055, 0x0054, 0x0043};

struct CalendarCloser {
  void operator()(UCalendar* value) const {
    if (value != nullptr) ucal_close(value);
  }
};

struct PatternGeneratorCloser {
  void operator()(UDateTimePatternGenerator* value) const {
    if (value != nullptr) udatpg_close(value);
  }
};

struct DateFormatCloser {
  void operator()(UDateFormat* value) const {
    if (value != nullptr) udat_close(value);
  }
};

bool hebrew_leap_year(int32_t year_value) {
  const int32_t cycle_year = year_value % 19;
  return cycle_year == 0 || cycle_year == 3 || cycle_year == 6 ||
      cycle_year == 8 || cycle_year == 11 || cycle_year == 14 || cycle_year == 17;
}

bool skips_adar_i(uint32_t calendar_system, int32_t year_value) {
  return calendar_system == PLAINROOT_UI_CALENDAR_HEBREW &&
         !hebrew_leap_year(year_value);
}

sys_days to_days(const Date& date) {
  return sys_days{year{date.year} / month{date.month} / day{date.day}};
}

Date from_days(sys_days value) {
  const year_month_day ymd{value};
  Date result{};
  result.struct_size = sizeof(result);
  result.year = static_cast<int32_t>(ymd.year());
  result.month = static_cast<uint32_t>(ymd.month());
  result.day = static_cast<uint32_t>(ymd.day());
  return result;
}

bool make_locale(const char* language_tag, uint32_t calendar_system,
                 std::array<char, ULOC_FULLNAME_CAPACITY>* output) {
  if (output == nullptr || language_tag == nullptr || language_tag[0] == '\0')
    return false;
  const char* calendar_name = nullptr;
  switch (calendar_system) {
    case PLAINROOT_UI_CALENDAR_GREGORIAN:
      calendar_name = "gregorian";
      break;
    case PLAINROOT_UI_CALENDAR_ISLAMIC_CIVIL:
      calendar_name = "islamic-civil";
      break;
    case PLAINROOT_UI_CALENDAR_HEBREW:
      calendar_name = "hebrew";
      break;
    default:
      return false;
  }

  std::array<char, ULOC_FULLNAME_CAPACITY> locale_id{};
  int32_t parsed_length = 0;
  UErrorCode status = U_ZERO_ERROR;
  const int32_t locale_length = uloc_forLanguageTag(
      language_tag, locale_id.data(), static_cast<int32_t>(locale_id.size()),
      &parsed_length, &status);
  if (U_FAILURE(status) || locale_length < 0 ||
      locale_length >= static_cast<int32_t>(locale_id.size()) ||
      parsed_length != static_cast<int32_t>(std::char_traits<char>::length(
                            language_tag)))
    return false;

  output->fill('\0');
  std::copy_n(locale_id.data(), static_cast<size_t>(locale_length) + 1U,
              output->data());
  status = U_ZERO_ERROR;
  const int32_t result_length = uloc_setKeywordValue(
      "calendar", calendar_name, output->data(),
      static_cast<int32_t>(output->size()), &status);
  return U_SUCCESS(status) && result_length >= 0 &&
         result_length < static_cast<int32_t>(output->size());
}

std::unique_ptr<UCalendar, CalendarCloser> open_calendar(
    const char* language_tag, uint32_t calendar_system) {
  std::array<char, ULOC_FULLNAME_CAPACITY> locale{};
  if (!make_locale(language_tag, calendar_system, &locale)) return {};
  UErrorCode status = U_ZERO_ERROR;
  std::unique_ptr<UCalendar, CalendarCloser> result(ucal_open(
      kUtc, static_cast<int32_t>(std::size(kUtc)), locale.data(), UCAL_DEFAULT,
      &status));
  if (U_FAILURE(status)) return {};
  return result;
}

bool set_fields(UCalendar* calendar, uint32_t calendar_system,
                int32_t year_value, uint32_t month_value,
                uint32_t day_value, UDate* milliseconds) {
  if (calendar == nullptr || milliseconds == nullptr || year_value == 0 ||
      month_value == 0 || month_value > 13 || day_value == 0 ||
      day_value > 31)
    return false;
  ucal_clear(calendar);
  ucal_set(calendar, UCAL_EXTENDED_YEAR, year_value);
  int32_t icu_month = static_cast<int32_t>(month_value - 1);
  if (icu_month >= kAdarIMonthIndex && skips_adar_i(calendar_system, year_value))
    ++icu_month;
  ucal_set(calendar, UCAL_MONTH, icu_month);
  ucal_set(calendar, UCAL_DATE, static_cast<int32_t>(day_value));
  ucal_set(calendar, UCAL_HOUR_OF_DAY, 12);
  UErrorCode status = U_ZERO_ERROR;
  *milliseconds = ucal_getMillis(calendar, &status);
  if (U_FAILURE(status) || !std::isfinite(*milliseconds)) return false;
  const int32_t actual_year = ucal_get(calendar, UCAL_EXTENDED_YEAR, &status);
  const int32_t actual_month = ucal_get(calendar, UCAL_MONTH, &status);
  const int32_t actual_day = ucal_get(calendar, UCAL_DATE, &status);
  return U_SUCCESS(status) && actual_year == year_value &&
         actual_month == icu_month &&
         actual_day == static_cast<int32_t>(day_value);
}

bool to_milliseconds(const Date& date, UDate* output) {
  if (output == nullptr || !valid_date(date)) return false;
  const int64_t days = to_days(date).time_since_epoch().count();
  *output = static_cast<double>(days * kMillisecondsPerDay) +
            kNoonMilliseconds;
  return std::isfinite(*output);
}

bool from_milliseconds(UDate milliseconds, Date* output) {
  if (output == nullptr || !std::isfinite(milliseconds)) return false;
  const double day_value = std::floor(
      (milliseconds - kNoonMilliseconds) /
      static_cast<double>(kMillisecondsPerDay));
  const int64_t minimum_day =
      sys_days{year{1}/January/1}.time_since_epoch().count();
  const int64_t maximum_day =
      sys_days{year{9999}/December/31}.time_since_epoch().count();
  if (day_value < static_cast<double>(minimum_day) ||
      day_value > static_cast<double>(maximum_day))
    return false;
  const sys_days converted{days{static_cast<int64_t>(day_value)}};
  *output = from_days(converted);
  return valid_date(*output);
}

bool get_fields(UCalendar* calendar, uint32_t calendar_system,
                UDate milliseconds, int32_t* year_value,
                uint32_t* month_value, uint32_t* day_value) {
  if (calendar == nullptr || year_value == nullptr || month_value == nullptr ||
      day_value == nullptr)
    return false;
  UErrorCode status = U_ZERO_ERROR;
  ucal_setMillis(calendar, milliseconds, &status);
  if (U_FAILURE(status)) return false;
  const int32_t result_year = ucal_get(calendar, UCAL_EXTENDED_YEAR, &status);
  const int32_t icu_month = ucal_get(calendar, UCAL_MONTH, &status);
  const int32_t result_day = ucal_get(calendar, UCAL_DATE, &status);
  if (U_FAILURE(status) || icu_month < 0 || icu_month > 12 ||
      result_day < 1 || result_day > 31)
    return false;
  *year_value = result_year;
  int32_t ordinal = icu_month + 1;
  if (icu_month > kAdarIMonthIndex && skips_adar_i(calendar_system, result_year))
    --ordinal;
  *month_value = static_cast<uint32_t>(ordinal);
  *day_value = static_cast<uint32_t>(result_day);
  return true;
}

bool format_with_skeleton(uint32_t calendar_system, const char* language_tag,
                          UDate date, std::string_view skeleton,
                          std::string* output) {
  if (output == nullptr || skeleton.empty()) return false;
  std::array<char, ULOC_FULLNAME_CAPACITY> locale{};
  if (!make_locale(language_tag, calendar_system, &locale)) return false;

  std::vector<UChar> skeleton_utf16(skeleton.size());
  UErrorCode status = U_ZERO_ERROR;
  int32_t skeleton_length = 0;
  u_strFromUTF8(skeleton_utf16.data(),
                static_cast<int32_t>(skeleton_utf16.size()), &skeleton_length,
                skeleton.data(), static_cast<int32_t>(skeleton.size()), &status);
  if (U_FAILURE(status) || skeleton_length <= 0) return false;

  status = U_ZERO_ERROR;
  std::unique_ptr<UDateTimePatternGenerator, PatternGeneratorCloser> generator(
      udatpg_open(locale.data(), &status));
  if (U_FAILURE(status) || generator == nullptr) return false;

  status = U_ZERO_ERROR;
  const int32_t pattern_length = udatpg_getBestPattern(
      generator.get(), skeleton_utf16.data(), skeleton_length, nullptr, 0,
      &status);
  if (status != U_BUFFER_OVERFLOW_ERROR && U_FAILURE(status)) return false;
  if (pattern_length <= 0 || pattern_length > 512) return false;

  std::vector<UChar> pattern(static_cast<size_t>(pattern_length) + 1U);
  status = U_ZERO_ERROR;
  const int32_t written_pattern = udatpg_getBestPattern(
      generator.get(), skeleton_utf16.data(), skeleton_length, pattern.data(),
      static_cast<int32_t>(pattern.size()), &status);
  if (U_FAILURE(status) || written_pattern != pattern_length) return false;

  status = U_ZERO_ERROR;
  std::unique_ptr<UDateFormat, DateFormatCloser> formatter(udat_open(
      UDAT_PATTERN, UDAT_PATTERN, locale.data(), kUtc,
      static_cast<int32_t>(std::size(kUtc)), pattern.data(), written_pattern,
      &status));
  if (U_FAILURE(status) || formatter == nullptr) return false;

  std::array<UChar, 256> formatted{};
  status = U_ZERO_ERROR;
  const int32_t formatted_length = udat_format(
      formatter.get(), date, formatted.data(),
      static_cast<int32_t>(formatted.size()), nullptr, &status);
  if (U_FAILURE(status) || formatted_length < 0 ||
      formatted_length >= static_cast<int32_t>(formatted.size()))
    return false;

  int32_t utf8_length = 0;
  status = U_ZERO_ERROR;
  (void)u_strToUTF8(nullptr, 0, &utf8_length, formatted.data(),
                    formatted_length, &status);
  if (status != U_BUFFER_OVERFLOW_ERROR && U_FAILURE(status)) return false;
  if (utf8_length < 0 || utf8_length > 1024) return false;
  std::string result(static_cast<size_t>(utf8_length), '\0');
  status = U_ZERO_ERROR;
  u_strToUTF8(result.data(), utf8_length, nullptr, formatted.data(),
              formatted_length, &status);
  if (U_FAILURE(status)) return false;
  *output = std::move(result);
  return true;
}

bool copy_date_symbol(const UDateFormat* formatter, UDateFormatSymbolType type,
                      int32_t index, std::string& output) {
  std::array<UChar, 256> symbol{};
  UErrorCode status = U_ZERO_ERROR;
  const int32_t length = udat_getSymbols(formatter, type, index, symbol.data(),
                                         static_cast<int32_t>(symbol.size()), &status);
  if (U_FAILURE(status) || length <= 0 ||
      length >= static_cast<int32_t>(symbol.size()))
    return false;
  std::array<char, 1024> utf8{};
  int32_t written = 0;
  u_strToUTF8(utf8.data(), static_cast<int32_t>(utf8.size()), &written,
              symbol.data(), length, &status);
  if (U_FAILURE(status) || written <= 0) return false;
  output.assign(utf8.data(), static_cast<size_t>(written));
  return true;
}

}  // namespace

bool valid_date(const Date& date) {
  if (date.struct_size < sizeof(date) || date.year < 1 || date.year > 9999 ||
      date.month < 1 || date.month > 12 || date.day < 1 || date.day > 31)
    return false;
  return year_month_day{year{date.year}, month{date.month}, day{date.day}}.ok();
}

bool localized_date_picker_labels(const char* language_tag,
                                  std::array<std::string, 12>* months,
                                  std::array<std::string, 7>* weekdays,
                                  uint32_t* first_weekday) {
  std::array<char, ULOC_FULLNAME_CAPACITY> locale{};
  if (!make_locale(language_tag, PLAINROOT_UI_CALENDAR_GREGORIAN, &locale))
    return false;
  UErrorCode status = U_ZERO_ERROR;
  std::unique_ptr<UDateFormat, DateFormatCloser> formatter(udat_open(
      UDAT_NONE, UDAT_MEDIUM, locale.data(), kUtc,
      static_cast<int32_t>(std::size(kUtc)), nullptr, 0, &status));
  if (U_FAILURE(status) || formatter == nullptr) return false;
  if (months != nullptr) {
    for (size_t index = 0; index < months->size(); ++index)
      if (!copy_date_symbol(formatter.get(), UDAT_STANDALONE_MONTHS,
                            static_cast<int32_t>(index), (*months)[index]))
        return false;
  }
  if (weekdays != nullptr) {
    for (size_t index = 0; index < weekdays->size(); ++index)
      if (!copy_date_symbol(formatter.get(), UDAT_STANDALONE_SHORTER_WEEKDAYS,
                            static_cast<int32_t>(index + 1U), (*weekdays)[index]))
        return false;
  }
  if (first_weekday != nullptr) {
    const int32_t day = ucal_getAttribute(
        udat_getCalendar(formatter.get()), UCAL_FIRST_DAY_OF_WEEK);
    if (day < UCAL_SUNDAY || day > UCAL_SATURDAY) return false;
    *first_weekday = static_cast<uint32_t>(day - UCAL_SUNDAY);
  }
  return true;
}

bool fields_for_date(uint32_t calendar_system, const char* language_tag,
                     const Date& date, int32_t* year_value,
                     uint32_t* month_value, uint32_t* day_value) {
  UDate milliseconds = 0.0;
  if (!to_milliseconds(date, &milliseconds)) return false;
  auto calendar = open_calendar(language_tag, calendar_system);
  return calendar != nullptr &&
         get_fields(calendar.get(), calendar_system, milliseconds, year_value, month_value,
                    day_value);
}

bool date_for_fields(uint32_t calendar_system, const char* language_tag,
                     int32_t year_value, uint32_t month_value,
                     uint32_t day_value, Date* date) {
  if (date == nullptr) return false;
  uint32_t month_count = 0;
  if (!month_count_for_year(calendar_system, language_tag, year_value,
                            &month_count) || month_value > month_count)
    return false;
  auto calendar = open_calendar(language_tag, calendar_system);
  if (calendar == nullptr) return false;
  UDate milliseconds = 0.0;
  if (!set_fields(calendar.get(), calendar_system, year_value, month_value, day_value,
                  &milliseconds))
    return false;
  return from_milliseconds(milliseconds, date);
}

bool month_count_for_year(uint32_t calendar_system, const char* language_tag,
                          int32_t year_value, uint32_t* count) {
  if (count == nullptr || year_value < 1 || year_value > 9999) return false;
  if (calendar_system == PLAINROOT_UI_CALENDAR_GREGORIAN ||
      calendar_system == PLAINROOT_UI_CALENDAR_ISLAMIC_CIVIL) {
    *count = 12;
    return true;
  }
  if (calendar_system != PLAINROOT_UI_CALENDAR_HEBREW) return false;
  (void)language_tag;
  *count = hebrew_leap_year(year_value) ? 13U : 12U;
  return true;
}

bool build_month_page(uint32_t calendar_system, const char* language_tag,
                      int32_t year_value, uint32_t month_value,
                      uint32_t first_day_of_week, MonthPage* output) {
  if (output == nullptr || first_day_of_week > 6) return false;
  uint32_t month_count = 0;
  if (!month_count_for_year(calendar_system, language_tag, year_value,
                            &month_count) || month_value < 1 ||
      month_value > month_count)
    return false;
  auto calendar = open_calendar(language_tag, calendar_system);
  if (calendar == nullptr) return false;

  UDate first_milliseconds = 0.0;
  if (!set_fields(calendar.get(), calendar_system, year_value, month_value, 1,
                  &first_milliseconds))
    return false;
  UErrorCode status = U_ZERO_ERROR;
  const int32_t days_in_month =
      ucal_getLimit(calendar.get(), UCAL_DATE, UCAL_ACTUAL_MAXIMUM, &status);
  if (U_FAILURE(status) || days_in_month < 28 || days_in_month > 31)
    return false;

  Date first_date{};
  if (!from_milliseconds(first_milliseconds, &first_date)) return false;
  const uint32_t weekday_index =
      std::chrono::weekday{to_days(first_date)}.c_encoding();
  const uint32_t offset =
      (weekday_index + 7U - first_day_of_week) % 7U;
  const sys_days grid_start = to_days(first_date) - days{offset};

  MonthPage page;
  if (!format_with_skeleton(calendar_system, language_tag, first_milliseconds,
                            "yMMMM", &page.title))
    return false;

  for (uint32_t index = 0; index < page.dates.size(); ++index) {
    const Date cell_date = from_days(grid_start + days{index});
    page.dates[index] = cell_date;
    UDate cell_milliseconds = 0.0;
    if (!to_milliseconds(cell_date, &cell_milliseconds)) return false;
    int32_t cell_year = 0;
    uint32_t cell_month = 0;
    uint32_t cell_day = 0;
    if (!get_fields(calendar.get(), calendar_system, cell_milliseconds, &cell_year,
                    &cell_month, &cell_day))
      return false;
    page.day_numbers[index] = cell_day;
    page.in_month[index] = cell_year == year_value &&
                           cell_month == month_value;
  }
  *output = std::move(page);
  return true;
}

bool add_months(uint32_t calendar_system, const char* language_tag,
                const Date& date, int32_t amount, bool years, Date* output) {
  if (output == nullptr) return false;
  UDate milliseconds = 0.0;
  if (!to_milliseconds(date, &milliseconds)) return false;
  auto calendar = open_calendar(language_tag, calendar_system);
  if (calendar == nullptr) return false;
  UErrorCode status = U_ZERO_ERROR;
  ucal_setMillis(calendar.get(), milliseconds, &status);
  if (U_FAILURE(status)) return false;
  ucal_add(calendar.get(), years ? UCAL_YEAR : UCAL_MONTH, amount, &status);
  if (U_FAILURE(status)) return false;
  return from_milliseconds(ucal_getMillis(calendar.get(), &status), output) &&
         U_SUCCESS(status);
}

bool format_date(uint32_t calendar_system, const char* language_tag,
                 const Date& date, std::string* output) {
  UDate milliseconds = 0.0;
  return output != nullptr && to_milliseconds(date, &milliseconds) &&
         format_with_skeleton(calendar_system, language_tag, milliseconds,
                              "yMMMMd", output);
}

}  // namespace plainroot::ui::widgets::calendar_internal
