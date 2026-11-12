#include "widgets_internal.hpp"

#include <new>
#include <string>
#include <utility>
#include <vector>

namespace {

bool valid_text_area(plainroot_ui_widget* widget, const char* utf8,
                     uint32_t utf8_length, const void* summaries,
                     size_t summary_count) {
  return widget != nullptr &&
         widget->role == PLAINROOT_UI_WIDGET_TEXT_AREA &&
         plainroot::ui::widgets::owns_widget(widget->owner, widget) &&
         (utf8_length == 0 || utf8 != nullptr) &&
         (summary_count == 0 || summaries != nullptr);
}

plainroot_ui_result_v1 set_text_with_summaries(
    plainroot_ui_widget* widget, const char* utf8, uint32_t utf8_length,
    const plainroot_ui_text_area_paragraph_summary_v2* summaries,
    size_t summary_count,
    const plainroot_ui_text_area_paragraph_summary_v3* identities = nullptr,
    const plainroot_ui_text_area_paragraph_summary_v4* source_runs = nullptr,
    const plainroot_ui_text_area_paragraph_summary_v5* source_edges = nullptr) {
  try {
    std::string text(utf8 == nullptr ? "" : utf8, utf8_length);
    const auto result =
        plainroot::ui::widgets::set_text_area_with_paragraph_summaries_internal(
            widget, std::move(text), summaries, summary_count, identities,
            source_runs, source_edges);
    if (result == PLAINROOT_UI_RESULT_OK) {
      widget->cursor = widget->selection_anchor = widget->text.size();
      plainroot::ui::widgets::ensure_text_area_cursor_visible_internal(widget);
    }
    return result;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

}  // namespace

extern "C" {

plainroot_ui_result_v1
plainroot_ui_text_area_set_text_with_ascii_summaries_v1(
    plainroot_ui_widget* text_area, const char* utf8, uint32_t utf8_length,
    const plainroot_ui_text_area_ascii_summary_v1* summaries,
    size_t summary_count) {
  if (!valid_text_area(text_area, utf8, utf8_length, summaries, summary_count))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::vector<plainroot_ui_text_area_paragraph_summary_v2> converted;
    converted.reserve(summary_count);
    for (size_t index = 0; index < summary_count; ++index) {
      plainroot_ui_text_area_paragraph_summary_v2 summary{};
      summary.struct_size = sizeof(summary);
      summary.summary.struct_size = sizeof(summary.summary);
      summary.summary.kind =
          PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_ASCII_V1;
      summary.summary.line_start_utf8_byte =
          summaries[index].line_start_utf8_byte;
      summary.summary.paragraph.ascii = summaries[index].paragraph;
      converted.push_back(summary);
    }
    return set_text_with_summaries(text_area, utf8, utf8_length,
                                   converted.data(), converted.size());
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

plainroot_ui_result_v1
plainroot_ui_text_area_set_text_with_paragraph_summaries_v1(
    plainroot_ui_widget* text_area, const char* utf8, uint32_t utf8_length,
    const plainroot_ui_text_area_paragraph_summary_v1* summaries,
    size_t summary_count) {
  if (!valid_text_area(text_area, utf8, utf8_length, summaries, summary_count))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::vector<plainroot_ui_text_area_paragraph_summary_v2> converted;
    converted.reserve(summary_count);
    for (size_t index = 0; index < summary_count; ++index) {
      plainroot_ui_text_area_paragraph_summary_v2 summary{};
      summary.struct_size = sizeof(summary);
      summary.summary = summaries[index];
      converted.push_back(summary);
    }
    return set_text_with_summaries(text_area, utf8, utf8_length,
                                   converted.data(), converted.size());
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

plainroot_ui_result_v1
plainroot_ui_text_area_set_text_with_paragraph_summaries_v2(
    plainroot_ui_widget* text_area, const char* utf8, uint32_t utf8_length,
    const plainroot_ui_text_area_paragraph_summary_v2* summaries,
    size_t summary_count) {
  if (!valid_text_area(text_area, utf8, utf8_length, summaries, summary_count))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return set_text_with_summaries(text_area, utf8, utf8_length, summaries,
                                 summary_count);
}

plainroot_ui_result_v1
plainroot_ui_text_area_set_text_with_paragraph_summaries_v3(
    plainroot_ui_widget* text_area, const char* utf8, uint32_t utf8_length,
    const plainroot_ui_text_area_paragraph_summary_v3* summaries,
    size_t summary_count) {
  if (!valid_text_area(text_area, utf8, utf8_length, summaries, summary_count))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::vector<plainroot_ui_text_area_paragraph_summary_v2> converted;
    converted.reserve(summary_count);
    for (size_t index = 0; index < summary_count; ++index) {
      if (summaries[index].struct_size != sizeof(summaries[index]) ||
          summaries[index].reserved != 0 ||
          summaries[index].document_id == 0 ||
          summaries[index].document_revision == 0)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      converted.push_back(summaries[index].base);
    }
    return set_text_with_summaries(text_area, utf8, utf8_length,
                                   converted.data(), converted.size(),
                                   summaries);
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

plainroot_ui_result_v1
plainroot_ui_text_area_set_text_with_paragraph_summaries_v4(
    plainroot_ui_widget* text_area, const char* utf8, uint32_t utf8_length,
    const plainroot_ui_text_area_paragraph_summary_v4* summaries,
    size_t summary_count) {
  if (!valid_text_area(text_area, utf8, utf8_length, summaries, summary_count))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::vector<plainroot_ui_text_area_paragraph_summary_v2> converted;
    std::vector<plainroot_ui_text_area_paragraph_summary_v3> identities;
    converted.reserve(summary_count);
    identities.reserve(summary_count);
    for (size_t index = 0; index < summary_count; ++index) {
      const auto& source = summaries[index];
      if (source.struct_size != sizeof(source) || source.reserved != 0 ||
          source.base.struct_size != sizeof(source.base) ||
          source.base.reserved != 0 || source.base.document_id == 0 ||
          source.base.document_revision == 0)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      converted.push_back(source.base.base);
      identities.push_back(source.base);
    }
    return set_text_with_summaries(
        text_area, utf8, utf8_length, converted.data(), converted.size(),
        identities.data(), summaries);
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

plainroot_ui_result_v1
plainroot_ui_text_area_set_text_with_paragraph_summaries_v5(
    plainroot_ui_widget* text_area, const char* utf8, uint32_t utf8_length,
    const plainroot_ui_text_area_paragraph_summary_v5* summaries,
    size_t summary_count) {
  if (!valid_text_area(text_area, utf8, utf8_length, summaries, summary_count))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::vector<plainroot_ui_text_area_paragraph_summary_v2> converted;
    std::vector<plainroot_ui_text_area_paragraph_summary_v3> identities;
    std::vector<plainroot_ui_text_area_paragraph_summary_v4> source_runs;
    converted.reserve(summary_count);
    identities.reserve(summary_count);
    source_runs.reserve(summary_count);
    for (size_t index = 0; index < summary_count; ++index) {
      const auto& source = summaries[index];
      if (source.struct_size != sizeof(source) || source.reserved != 0 ||
          source.base.struct_size != sizeof(source.base) ||
          source.base.reserved != 0 ||
          source.base.base.struct_size != sizeof(source.base.base) ||
          source.base.base.reserved != 0 ||
          source.base.base.document_id == 0 ||
          source.base.base.document_revision == 0 ||
          source.has_preceding_level > 1 || source.has_following_level > 1 ||
          (source.has_preceding_level == 0 &&
           source.preceding_resolved_level != 0) ||
          (source.has_following_level == 0 &&
           source.following_resolved_level != 0) ||
          (source.has_preceding_level != 0 &&
           source.preceding_resolved_level > 125) ||
          (source.has_following_level != 0 &&
           source.following_resolved_level > 125))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      converted.push_back(source.base.base.base);
      identities.push_back(source.base.base);
      source_runs.push_back(source.base);
    }
    return set_text_with_summaries(
        text_area, utf8, utf8_length, converted.data(), converted.size(),
        identities.data(), source_runs.data(), summaries);
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

}  // extern "C"
