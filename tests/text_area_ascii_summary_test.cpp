#include "test_support.hpp"

#include <cstdint>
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

  constexpr char edited_text[] = "caf\xc3\xa9";
  return require(plainroot_ui_widget_set_text_v1(
                     area, edited_text, sizeof(edited_text) - 1) ==
                     PLAINROOT_UI_RESULT_OK,
                 "ordinary edits discard stale summary metadata")
             ? 0
             : 1;
}
