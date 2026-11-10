#include "test_support.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

using namespace ui_test;

int main() {
  Context context;
  if (!require(static_cast<bool>(context), "UI context creation"))
    return 1;
  constexpr std::string_view paragraph =
      "Plainroot bounded ASCII paragraph summary integration";
  constexpr std::size_t slice_offset = 12;
  constexpr std::string_view text = paragraph.substr(slice_offset, 30);
  auto *area = plainroot_ui_text_area_create_v1(
      context.get(), "", 0, "", 0, 4096, 4, 0.0F, nullptr, nullptr);
  if (!require(area != nullptr, "text area creation"))
    return 1;

  plainroot_ui_text_area_ascii_summary_v1 summary{};
  summary.struct_size = sizeof(summary);
  summary.line_start_utf8_byte = 0;
  summary.paragraph.struct_size = sizeof(summary.paragraph);
  summary.paragraph.kind =
      PLAINROOT_RENDER_TEXT_ASCII_SUMMARY_SIMPLE_LTR_V1;
  summary.paragraph.paragraph_byte_length = paragraph.size();
  summary.paragraph.source_slice_byte_offset = slice_offset;
  for (const unsigned char value : paragraph) {
    const std::size_t bit = value - 0x20;
    summary.paragraph.printable_ascii_characters[bit / 64] |=
        std::uint64_t{1} << (bit % 64);
  }
  if (!require(plainroot_ui_text_area_set_text_with_ascii_summaries_v1(
                   area, text.data(), static_cast<uint32_t>(text.size()),
                   &summary, 1) == PLAINROOT_UI_RESULT_OK,
               "bounded text area layout accepts the cached summary"))
    return 1;

  std::string arabic_paragraph;
  constexpr std::string_view arabic_phrase =
      "\xd9\x85\xd8\xb1\xd8\xad\xd8\xa8\xd8\xa7 123 ";
  for (size_t index = 0; index < 500; ++index)
    arabic_paragraph.append(arabic_phrase);
  constexpr size_t arabic_slice_bytes = 30;
  const std::string_view arabic_slice(arabic_paragraph.data(),
                                      arabic_slice_bytes);
  plainroot_ui_text_area_paragraph_summary_v1 uniform{};
  uniform.struct_size = sizeof(uniform);
  uniform.kind = PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_UNIFORM_V1;
  uniform.paragraph.uniform.struct_size = sizeof(uniform.paragraph.uniform);
  uniform.paragraph.uniform.kind =
      PLAINROOT_RENDER_TEXT_UNIFORM_PARAGRAPH_SUMMARY_V1;
  uniform.paragraph.uniform.direction = PLAINROOT_RENDER_TEXT_RTL;
  uniform.paragraph.uniform.script_tag =
      PLAINROOT_RENDER_TEXT_TAG('A', 'r', 'a', 'b');
  uniform.paragraph.uniform.paragraph_byte_length = arabic_paragraph.size();
  uniform.paragraph.uniform.source_slice_byte_offset = 0;
  constexpr std::array<uint32_t, 9> arabic_codepoints{
      0x20, 0x31, 0x32, 0x33, 0x0627, 0x0628, 0x062d, 0x0631, 0x0645};
  uniform.paragraph.uniform.codepoint_count = arabic_codepoints.size();
  std::copy(arabic_codepoints.begin(), arabic_codepoints.end(),
            uniform.paragraph.uniform.codepoints);
  if (!require(plainroot_ui_text_area_set_text_with_paragraph_summaries_v1(
                   area, arabic_slice.data(),
                   static_cast<uint32_t>(arabic_slice.size()), &uniform, 1) ==
                   PLAINROOT_UI_RESULT_OK,
               "bounded Arabic and digit layout accepts cached Unicode facts"))
    return 1;

  uniform.paragraph.uniform.codepoints[8] = 0x0646;
  if (!require(plainroot_ui_text_area_set_text_with_paragraph_summaries_v1(
                   area, arabic_slice.data(),
                   static_cast<uint32_t>(arabic_slice.size()), &uniform, 1) !=
                   PLAINROOT_UI_RESULT_OK,
               "renderer rejects a Unicode summary missing visible scalars"))
    return 1;

  constexpr char edited_text[] = "caf\xc3\xa9";
  return require(plainroot_ui_widget_set_text_v1(
                     area, edited_text, sizeof(edited_text) - 1) ==
                     PLAINROOT_UI_RESULT_OK,
                 "ordinary edits discard stale summary metadata")
             ? 0
             : 1;
}
