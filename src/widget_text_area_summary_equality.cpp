#include "widget_text_area_summary_equality.hpp"

#include <algorithm>
#include <string_view>

namespace {

bool same_paragraph_summary(
    const plainroot_ui_text_area_paragraph_summary_v1& lhs,
    const plainroot_ui_text_area_paragraph_summary_v1& rhs) noexcept {
  if (lhs.struct_size != rhs.struct_size || lhs.kind != rhs.kind ||
      lhs.line_start_utf8_byte != rhs.line_start_utf8_byte)
    return false;

  switch (lhs.kind) {
    case PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_ASCII_V1: {
      const auto& left = lhs.paragraph.ascii;
      const auto& right = rhs.paragraph.ascii;
      return left.struct_size == right.struct_size &&
             left.kind == right.kind &&
             left.paragraph_byte_length == right.paragraph_byte_length &&
             left.source_slice_byte_offset ==
                 right.source_slice_byte_offset &&
             left.printable_ascii_characters[0] ==
                 right.printable_ascii_characters[0] &&
             left.printable_ascii_characters[1] ==
                 right.printable_ascii_characters[1];
    }
    case PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_UNIFORM_V1: {
      const auto& left = lhs.paragraph.uniform;
      const auto& right = rhs.paragraph.uniform;
      return left.struct_size == right.struct_size &&
             left.kind == right.kind && left.direction == right.direction &&
             left.script_tag == right.script_tag &&
             left.paragraph_byte_length == right.paragraph_byte_length &&
             left.source_slice_byte_offset ==
                 right.source_slice_byte_offset &&
             left.codepoint_count == right.codepoint_count &&
             std::equal(left.codepoints,
                        left.codepoints + left.codepoint_count,
                        right.codepoints);
    }
    case PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_V1:
    case PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_LOCAL_BIDI_V1:
    case PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_COMPLETE_CONTEXT_V1:
    case PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_BIDI_SOURCE_WINDOW_V1: {
      const auto& left = lhs.paragraph.direction;
      const auto& right = rhs.paragraph.direction;
      return left.struct_size == right.struct_size &&
             left.direction == right.direction &&
             left.paragraph_byte_length == right.paragraph_byte_length &&
             left.source_slice_byte_offset ==
                 right.source_slice_byte_offset;
    }
    default:
      return false;
  }
}

std::string_view shaping_context(
    const plainroot_ui_text_area_paragraph_summary_data& summary) noexcept {
  if (summary.shaping_context_is_complete_paragraph &&
      summary.complete_paragraph_utf8 != nullptr)
    return *summary.complete_paragraph_utf8;
  return summary.shaping_context_utf8;
}

bool same_source_visual_run(
    const plainroot_render_text_bidi_source_visual_run_v1& lhs,
    const plainroot_render_text_bidi_source_visual_run_v1& rhs) noexcept {
  return lhs.struct_size == rhs.struct_size &&
         lhs.resolved_level == rhs.resolved_level &&
         lhs.byte_start == rhs.byte_start && lhs.byte_end == rhs.byte_end &&
         lhs.direction == rhs.direction;
}

bool same_paragraph_summary_data(
    const plainroot_ui_text_area_paragraph_summary_data& lhs,
    const plainroot_ui_text_area_paragraph_summary_data& rhs) noexcept {
  if (!same_paragraph_summary(lhs.summary, rhs.summary) ||
      lhs.shaping_context_item_offset != rhs.shaping_context_item_offset ||
      lhs.shaping_context_is_complete_paragraph !=
          rhs.shaping_context_is_complete_paragraph ||
      lhs.document_id != rhs.document_id ||
      lhs.document_revision != rhs.document_revision ||
      lhs.paragraph_document_byte_base !=
          rhs.paragraph_document_byte_base ||
      lhs.source_window_byte_offset != rhs.source_window_byte_offset ||
      lhs.source_visual_output_budget_bytes !=
          rhs.source_visual_output_budget_bytes ||
      lhs.source_has_preceding_level != rhs.source_has_preceding_level ||
      lhs.source_preceding_resolved_level !=
          rhs.source_preceding_resolved_level ||
      lhs.source_has_following_level != rhs.source_has_following_level ||
      lhs.source_following_resolved_level !=
          rhs.source_following_resolved_level ||
      shaping_context(lhs) != shaping_context(rhs) ||
      lhs.source_visual_runs.size() != rhs.source_visual_runs.size())
    return false;

  return std::equal(lhs.source_visual_runs.begin(),
                     lhs.source_visual_runs.end(),
                     rhs.source_visual_runs.begin(), same_source_visual_run);
}

}  // namespace

namespace plainroot::ui::widgets {

bool text_area_paragraph_summaries_equal_internal(
    const std::vector<plainroot_ui_text_area_paragraph_summary_data>& lhs,
    const std::vector<plainroot_ui_text_area_paragraph_summary_data>& rhs)
    noexcept {
  if (lhs.size() != rhs.size()) return false;
  for (size_t index = 0; index < lhs.size(); ++index) {
    if (!same_paragraph_summary_data(lhs[index], rhs[index])) return false;
  }
  return true;
}

}  // namespace plainroot::ui::widgets
