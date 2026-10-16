#include "widgets_internal.hpp"

#include <plainroot/i18n/i18n.h>

#include <array>
#include <charconv>
#include <cmath>
#include <string>

namespace plainroot::ui::widgets {

std::string format_number_internal(const plainroot_ui_context* context,
                                   double value,
                                   uint32_t minimum_integer_digits,
                                   uint32_t minimum_fraction_digits,
                                   uint32_t maximum_fraction_digits,
                                   bool use_grouping) {
  std::array<char, 2048> buffer{};
  size_t output_length = 0;
  const char* language_tag = context == nullptr || context->language.empty()
      ? nullptr : context->language.c_str();
  if (plainroot_i18n_format_number_for_tag_v1(
          language_tag, value, minimum_integer_digits,
          minimum_fraction_digits, maximum_fraction_digits,
          use_grouping ? 1U : 0U, buffer.data(), buffer.size(),
          &output_length) == PLAINROOT_I18N_RESULT_OK)
    return std::string(buffer.data(), output_length);

  // Keep controls usable for contexts whose consumer has not initialized the
  // optional localization runtime. Their fallback remains ASCII and stable.
  std::array<char, 128> fallback{};
  const auto result = std::to_chars(fallback.data(),
                                    fallback.data() + fallback.size(), value,
                                    std::chars_format::general, 6);
  if (result.ec != std::errc{}) return "0";
  std::string text(fallback.data(), result.ptr);
  const size_t sign_offset = !text.empty() && text.front() == '-' ? 1U : 0U;
  const size_t integer_end = text.find_first_of(".eE", sign_offset);
  const size_t integer_length = (integer_end == std::string::npos
      ? text.size() : integer_end) - sign_offset;
  const size_t minimum_width = minimum_integer_digits == 0
      ? 1U : minimum_integer_digits;
  if (integer_length < minimum_width)
    text.insert(sign_offset, minimum_width - integer_length, '0');
  return text;
}

}  // namespace plainroot::ui::widgets
