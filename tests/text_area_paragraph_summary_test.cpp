#include "test_support.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

using namespace ui_test;

namespace {

bool find_glyph(plainroot_ui_context *context,
                plainroot_render_command_list_v2 *commands,
                std::uint32_t wanted_cluster, std::uint32_t *glyph_id) {
  if (commands == nullptr || glyph_id == nullptr) return false;
  plainroot_render_command_list_v2_clear(commands);
  if (plainroot_ui_context_emit_v1(context, commands) != PLAINROOT_UI_RESULT_OK)
    return false;
  for (std::size_t index = 0;
       index < plainroot_render_command_list_v2_count(commands); ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, index, &command) != 1 ||
        command.base.type != PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT ||
        command.layout == nullptr)
      continue;
    for (std::size_t glyph_index = 0;
         glyph_index <
         plainroot_render_text_layout_glyph_count(command.layout);
         ++glyph_index) {
      plainroot_render_text_glyph_v1 glyph{};
      glyph.struct_size = sizeof(glyph);
      if (!plainroot_render_text_layout_glyph_v1(command.layout, glyph_index,
                                                 &glyph))
        return false;
      if (glyph.cluster == wanted_cluster) {
        *glyph_id = glyph.glyph_id;
        return true;
      }
    }
  }
  return false;
}

bool find_glyph_x(plainroot_ui_context *context,
                  plainroot_render_command_list_v2 *commands,
                  std::uint32_t wanted_cluster, float *glyph_x) {
  if (commands == nullptr || glyph_x == nullptr) return false;
  plainroot_render_command_list_v2_clear(commands);
  if (plainroot_ui_context_emit_v1(context, commands) != PLAINROOT_UI_RESULT_OK)
    return false;
  for (std::size_t index = 0;
       index < plainroot_render_command_list_v2_count(commands); ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, index, &command) != 1 ||
        command.base.type != PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT ||
        command.layout == nullptr)
      continue;
    for (std::size_t glyph_index = 0;
         glyph_index <
         plainroot_render_text_layout_glyph_count(command.layout);
         ++glyph_index) {
      plainroot_render_text_glyph_v1 glyph{};
      glyph.struct_size = sizeof(glyph);
      if (!plainroot_render_text_layout_glyph_v1(command.layout, glyph_index,
                                                 &glyph))
        return false;
      if (glyph.cluster == wanted_cluster) {
        *glyph_x = glyph.x;
        return true;
      }
    }
  }
  return false;
}

bool arabic_context_reaches_renderer(plainroot_ui_context *context,
                                     plainroot_ui_widget *area) {
  constexpr std::string_view word =
      "\xd8\xa8\xd8\xaa\xd8\xab";  // beh, teh, theh
  constexpr std::string_view middle = word.substr(2, 2);
  constexpr std::array<std::uint32_t, 3> codepoints{0x0628, 0x062a, 0x062b};
  plainroot_ui_text_area_paragraph_summary_v2 summary{};
  summary.struct_size = sizeof(summary);
  summary.summary.struct_size = sizeof(summary.summary);
  summary.summary.kind = PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_UNIFORM_V1;
  summary.summary.paragraph.uniform.struct_size =
      sizeof(summary.summary.paragraph.uniform);
  summary.summary.paragraph.uniform.kind =
      PLAINROOT_RENDER_TEXT_UNIFORM_PARAGRAPH_SUMMARY_V1;
  summary.summary.paragraph.uniform.direction = PLAINROOT_RENDER_TEXT_RTL;
  summary.summary.paragraph.uniform.script_tag =
      PLAINROOT_RENDER_TEXT_TAG('A', 'r', 'a', 'b');
  summary.summary.paragraph.uniform.paragraph_byte_length = word.size();
  summary.summary.paragraph.uniform.source_slice_byte_offset = 2;
  summary.summary.paragraph.uniform.codepoint_count =
      static_cast<std::uint32_t>(codepoints.size());
  std::copy(codepoints.begin(), codepoints.end(),
            summary.summary.paragraph.uniform.codepoints);
  summary.shaping_context_utf8 = word.data();
  summary.shaping_context_utf8_length =
      static_cast<std::uint32_t>(word.size());
  summary.shaping_context_item_offset = 2;

  auto *commands = plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr, "creates Arabic shaping output"))
    return false;
  bool ok = require(
      plainroot_ui_text_area_set_text_with_paragraph_summaries_v2(
          area, middle.data(), static_cast<std::uint32_t>(middle.size()),
          &summary, 1) == PLAINROOT_UI_RESULT_OK,
      "V2 text area accepts copied summary and shaping context");
  if (ok) ok = layout(context, 0.0F, 0.0F, 320.0F, 100.0F);
  std::uint32_t window_glyph = 0;
  ok = ok && require(find_glyph(context, commands, 0, &window_glyph),
                     "emits the contextual middle-slice glyph");

  constexpr char full_text[] = "\xd8\xa8\xd8\xaa\xd8\xab";
  if (ok) {
    ok = require(plainroot_ui_widget_set_text_v1(
                     area, full_text, sizeof(full_text) - 1) ==
                     PLAINROOT_UI_RESULT_OK,
                 "sets the complete Arabic reference word") &&
         layout(context, 0.0F, 0.0F, 320.0F, 100.0F);
  }
  std::uint32_t full_glyph = 0;
  ok = ok && require(find_glyph(context, commands, 2, &full_glyph),
                     "emits the complete-word middle glyph");
  ok = ok && require(window_glyph == full_glyph,
                     "UI context preserves the joining form at a window edge");
  plainroot_render_command_list_v2_destroy(commands);
  return ok;
}

bool direction_summary_controls_bidi_base(
    plainroot_ui_context *context, plainroot_ui_widget *area) {
  constexpr std::string_view mixed_text =
      "abc \xd7\x90\xd7\x91\xd7\x92";  // abc + Hebrew alef-bet-gimel
  plainroot_ui_text_area_paragraph_summary_v2 summary{};
  summary.struct_size = sizeof(summary);
  summary.summary.struct_size = sizeof(summary.summary);
  summary.summary.kind =
      PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_V1;
  summary.summary.paragraph.direction.struct_size =
      sizeof(summary.summary.paragraph.direction);
  summary.summary.paragraph.direction.direction = PLAINROOT_UI_TEXT_RTL;
  summary.summary.paragraph.direction.paragraph_byte_length = mixed_text.size();

  auto *commands = plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr, "creates direction-summary output"))
    return false;
  bool ok = require(
      plainroot_ui_text_area_set_text_with_paragraph_summaries_v2(
          area, mixed_text.data(), static_cast<std::uint32_t>(mixed_text.size()),
          &summary, 1) == PLAINROOT_UI_RESULT_OK,
      "accepts a paragraph base-direction-only summary") &&
      layout(context, 0.0F, 0.0F, 320.0F, 100.0F);
  float rtl_latin_x = 0.0F;
  float rtl_hebrew_x = 0.0F;
  ok = ok && require(find_glyph_x(context, commands, 0, &rtl_latin_x) &&
                         find_glyph_x(context, commands, 4, &rtl_hebrew_x),
                     "lays out mixed text using its supplied RTL base");

  summary.summary.paragraph.direction.direction = PLAINROOT_UI_TEXT_LTR;
  ok = ok && require(
      plainroot_ui_text_area_set_text_with_paragraph_summaries_v2(
          area, mixed_text.data(), static_cast<std::uint32_t>(mixed_text.size()),
          &summary, 1) == PLAINROOT_UI_RESULT_OK,
      "accepts an LTR base-direction summary") &&
      layout(context, 0.0F, 0.0F, 320.0F, 100.0F);
  float ltr_latin_x = 0.0F;
  float ltr_hebrew_x = 0.0F;
  ok = ok && require(find_glyph_x(context, commands, 0, &ltr_latin_x) &&
                         find_glyph_x(context, commands, 4, &ltr_hebrew_x),
                     "lays out mixed text using its supplied LTR base");
  ok = ok && require(rtl_hebrew_x < rtl_latin_x &&
                         ltr_latin_x < ltr_hebrew_x,
                     "base direction changes mixed-run visual placement");
  plainroot_render_command_list_v2_destroy(commands);
  return ok;
}

bool mixed_paragraph_window_keeps_arabic_joining(
    plainroot_ui_context *context, plainroot_ui_widget *area) {
  constexpr std::string_view paragraph =
      "\xd8\xa8\xd8\xaa\xd8\xab Latin";  // beh, teh, theh, Latin
  constexpr std::string_view middle = paragraph.substr(2, 2);
  plainroot_ui_text_area_paragraph_summary_v2 summary{};
  summary.struct_size = sizeof(summary);
  summary.summary.struct_size = sizeof(summary.summary);
  summary.summary.kind =
      PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_V1;
  summary.summary.paragraph.direction.struct_size =
      sizeof(summary.summary.paragraph.direction);
  summary.summary.paragraph.direction.direction = PLAINROOT_UI_TEXT_RTL;
  summary.summary.paragraph.direction.paragraph_byte_length = paragraph.size();
  summary.summary.paragraph.direction.source_slice_byte_offset = 2;
  summary.shaping_context_utf8 = paragraph.data();
  summary.shaping_context_utf8_length =
      static_cast<std::uint32_t>(paragraph.size());
  summary.shaping_context_item_offset = 2;

  bool ok = require(
      plainroot_ui_text_area_set_text_with_paragraph_summaries_v2(
          area, middle.data(), static_cast<std::uint32_t>(middle.size()),
          &summary, 1) == PLAINROOT_UI_RESULT_OK,
      "accepts shaping context for a mixed-script paragraph window") &&
      layout(context, 0.0F, 0.0F, 320.0F, 100.0F);
  auto *commands = plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr, "creates mixed-context output"))
    return false;
  std::uint32_t window_glyph = 0;
  ok = ok && require(find_glyph(context, commands, 0, &window_glyph),
                     "emits the context-shaped Arabic window glyph");

  summary.summary.kind =
      PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_LOCAL_BIDI_V1;
  const auto local_bidi_result =
      plainroot_ui_text_area_set_text_with_paragraph_summaries_v2(
          area, middle.data(), static_cast<std::uint32_t>(middle.size()),
          &summary, 1);
  ok = ok && require(local_bidi_result == PLAINROOT_UI_RESULT_OK,
                     "accepts local-Bidi direction with HarfBuzz shaping context");
  if (local_bidi_result == PLAINROOT_UI_RESULT_OK)
    ok = ok && require(layout(context, 0.0F, 0.0F, 320.0F, 100.0F),
                       "lays out the locally resolved Arabic window");
  std::uint32_t local_bidi_glyph = 0;
  ok = ok && require(find_glyph(context, commands, 0, &local_bidi_glyph),
                     "emits the locally resolved Arabic window glyph") &&
      require(local_bidi_glyph == window_glyph,
              "local Bidi resolution preserves Arabic joining context");

  summary.summary.kind =
      PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_V1;
  summary.summary.paragraph.direction.source_slice_byte_offset = 0;
  summary.shaping_context_utf8 = nullptr;
  summary.shaping_context_utf8_length = 0;
  summary.shaping_context_item_offset = 0;
  ok = ok && require(
      plainroot_ui_text_area_set_text_with_paragraph_summaries_v2(
          area, paragraph.data(), static_cast<std::uint32_t>(paragraph.size()),
          &summary, 1) == PLAINROOT_UI_RESULT_OK,
      "sets the complete mixed-script shaping reference") &&
      layout(context, 0.0F, 0.0F, 320.0F, 100.0F);
  std::uint32_t reference_glyph = 0;
  ok = ok && require(find_glyph(context, commands, 2, &reference_glyph),
                     "emits the complete-paragraph Arabic glyph");
  ok = ok && require(window_glyph == reference_glyph,
                     "bounded mixed text preserves Arabic joining from context");
  plainroot_render_command_list_v2_destroy(commands);
  return ok;
}

bool complete_paragraph_context_resolves_window(plainroot_ui_context* context,
                                                plainroot_ui_widget* area) {
  constexpr std::string_view paragraph =
      "abc (\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d) xyz";
  constexpr std::string_view item = "\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d";
  const size_t offset = paragraph.find(item);
  if (!require(offset != std::string_view::npos,
               "locates the complete-context item"))
    return false;

  plainroot_ui_text_area_paragraph_summary_v2 summary{};
  summary.struct_size = sizeof(summary);
  summary.summary.struct_size = sizeof(summary.summary);
  summary.summary.kind =
      PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_COMPLETE_CONTEXT_V1;
  summary.summary.paragraph.direction.struct_size =
      sizeof(summary.summary.paragraph.direction);
  summary.summary.paragraph.direction.direction =
      PLAINROOT_UI_TEXT_DIRECTION_INHERIT;
  summary.summary.paragraph.direction.paragraph_byte_length = paragraph.size();
  summary.summary.paragraph.direction.source_slice_byte_offset = offset;
  summary.shaping_context_utf8 = paragraph.data();
  summary.shaping_context_utf8_length = static_cast<uint32_t>(paragraph.size());
  summary.shaping_context_item_offset = static_cast<uint32_t>(offset);

  auto* commands = plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr, "creates complete-context UI output"))
    return false;
  bool ok =
      require(plainroot_ui_text_area_set_text_with_paragraph_summaries_v2(
                  area, item.data(), static_cast<uint32_t>(item.size()),
                  &summary, 1) == PLAINROOT_UI_RESULT_OK,
              "accepts a complete paragraph context for a bounded RTL item") &&
      layout(context, 0.0F, 0.0F, 320.0F, 100.0F);
  std::array<float, 4> window_x{};
  constexpr std::array<uint32_t, 4> local_clusters{0, 2, 4, 6};
  for (size_t index = 0; ok && index < local_clusters.size(); ++index)
    ok = require(find_glyph_x(context, commands, local_clusters[index],
                              &window_x[index]),
                 "emits a bounded-context Hebrew glyph");

  constexpr uint32_t full_clusters[]{
      static_cast<uint32_t>(offset), static_cast<uint32_t>(offset + 2),
      static_cast<uint32_t>(offset + 4), static_cast<uint32_t>(offset + 6)};
  if (ok)
    ok = require(plainroot_ui_widget_set_text_v1(
                     area, paragraph.data(),
                     static_cast<uint32_t>(paragraph.size())) ==
                     PLAINROOT_UI_RESULT_OK,
                 "sets the complete paragraph reference") &&
         layout(context, 0.0F, 0.0F, 320.0F, 100.0F);
  std::array<float, 4> reference_x{};
  for (size_t index = 0; ok && index < local_clusters.size(); ++index)
    ok = require(find_glyph_x(context, commands, full_clusters[index],
                              &reference_x[index]),
                 "emits a full-paragraph Hebrew reference glyph");
  if (ok) {
    const float window_left =
        *std::min_element(window_x.begin(), window_x.end());
    const float reference_left =
        *std::min_element(reference_x.begin(), reference_x.end());
    for (size_t index = 0; index < window_x.size(); ++index)
      ok = require(std::abs((window_x[index] - window_left) -
                            (reference_x[index] - reference_left)) < 0.05F,
                   "window bidi positions match the complete paragraph");
  }

  summary.shaping_context_utf8 = item.data();
  summary.shaping_context_utf8_length = static_cast<uint32_t>(item.size());
  summary.shaping_context_item_offset = 0;
  ok = ok &&
       require(
           plainroot_ui_text_area_set_text_with_paragraph_summaries_v2(
               area, item.data(), static_cast<uint32_t>(item.size()), &summary,
               1) != PLAINROOT_UI_RESULT_OK,
           "rejects a partial buffer marked as a complete paragraph context");
  plainroot_render_command_list_v2_destroy(commands);
  return ok;
}

bool bounded_bidi_context_reaches_renderer(plainroot_ui_context* context,
                                           plainroot_ui_widget* area) {
  constexpr std::string_view paragraph =
      "A\xd7\x90" "123 (\xd7\x91\xd7\x92\xd7\x93)";
  constexpr std::string_view item = paragraph.substr(3);
  constexpr std::size_t item_offset = 3;
  constexpr std::array<std::uint32_t, 9> clusters{
      0, 1, 2, 3, 4, 5, 7, 9, 11};
  std::array<std::uint32_t, clusters.size()> reference_glyphs{};
  std::array<float, clusters.size()> reference_positions{};
  std::array<std::uint32_t, clusters.size()> context_glyphs{};
  std::array<float, clusters.size()> context_positions{};
  auto* commands = plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr, "creates bounded-bidi UI output"))
    return false;

  plainroot_ui_text_area_paragraph_summary_v2 summary{};
  summary.struct_size = sizeof(summary);
  summary.summary.struct_size = sizeof(summary.summary);
  summary.summary.kind =
      PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_COMPLETE_CONTEXT_V1;
  summary.summary.paragraph.direction.struct_size =
      sizeof(summary.summary.paragraph.direction);
  summary.summary.paragraph.direction.direction = PLAINROOT_UI_TEXT_LTR;
  summary.summary.paragraph.direction.paragraph_byte_length = paragraph.size();
  summary.summary.paragraph.direction.source_slice_byte_offset = item_offset;
  summary.shaping_context_utf8 = paragraph.data();
  summary.shaping_context_utf8_length =
      static_cast<std::uint32_t>(paragraph.size());
  summary.shaping_context_item_offset = item_offset;

  bool ok = require(
                plainroot_ui_text_area_set_text_with_paragraph_summaries_v2(
                    area, item.data(), static_cast<std::uint32_t>(item.size()),
                    &summary, 1) == PLAINROOT_UI_RESULT_OK,
                "sets the complete-context UAX #9 reference") &&
            layout(context, 0.0F, 0.0F, 320.0F, 100.0F);
  for (std::size_t index = 0; ok && index < clusters.size(); ++index)
    ok = require(find_glyph(context, commands, clusters[index],
                            &reference_glyphs[index]) &&
                     find_glyph_x(context, commands, clusters[index],
                                  &reference_positions[index]),
                 "collects complete-context mixed-direction glyphs");

  summary.summary.kind =
      PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_V1;
  ok = ok && require(
                 plainroot_ui_text_area_set_text_with_paragraph_summaries_v2(
                     area, item.data(),
                     static_cast<std::uint32_t>(item.size()), &summary, 1) ==
                     PLAINROOT_UI_RESULT_OK,
                 "sets a bounded mixed-direction bidi context") &&
       layout(context, 0.0F, 0.0F, 320.0F, 100.0F);
  for (std::size_t index = 0; ok && index < clusters.size(); ++index)
    ok = require(find_glyph(context, commands, clusters[index],
                            &context_glyphs[index]) &&
                     find_glyph_x(context, commands, clusters[index],
                                  &context_positions[index]),
                 "collects bounded-context mixed-direction glyphs");

  for (std::size_t index = 0; ok && index < clusters.size(); ++index)
    ok = require(context_glyphs[index] == reference_glyphs[index] &&
                     std::abs(context_positions[index] -
                              reference_positions[index]) < 0.05F,
                 "UI bounded-context bidi layout matches full-paragraph reference");

  plainroot_render_command_list_v2_destroy(commands);
  return ok;
}

bool large_complete_paragraph_context_is_accepted(
    plainroot_ui_context* context, plainroot_ui_widget* area) {
  constexpr std::string_view item = "\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d";
  std::string paragraph(220 * 1024, 'a');
  const std::size_t offset = paragraph.size() - item.size();
  paragraph.replace(offset, item.size(), item);

  plainroot_ui_text_area_paragraph_summary_v2 summary{};
  summary.struct_size = sizeof(summary);
  summary.summary.struct_size = sizeof(summary.summary);
  summary.summary.kind =
      PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_COMPLETE_CONTEXT_V1;
  summary.summary.paragraph.direction.struct_size =
      sizeof(summary.summary.paragraph.direction);
  summary.summary.paragraph.direction.direction =
      PLAINROOT_UI_TEXT_DIRECTION_INHERIT;
  summary.summary.paragraph.direction.paragraph_byte_length = paragraph.size();
  summary.summary.paragraph.direction.source_slice_byte_offset = offset;
  summary.shaping_context_utf8 = paragraph.data();
  summary.shaping_context_utf8_length =
      static_cast<std::uint32_t>(paragraph.size());
  summary.shaping_context_item_offset = static_cast<std::uint32_t>(offset);

  plainroot_ui_text_area_paragraph_summary_v3 identified{};
  identified.struct_size = sizeof(identified);
  identified.base = summary;
  identified.document_id = 701;
  identified.document_revision = 3;
  identified.paragraph_document_byte_base = 32768;

  bool ok = require(
      plainroot_ui_text_area_set_text_with_paragraph_summaries_v3(
          area, item.data(), static_cast<std::uint32_t>(item.size()),
          &identified, 1) == PLAINROOT_UI_RESULT_OK,
      "accepts a revision-bound complete paragraph context at 220 KiB") &&
      layout(context, 0.0F, 0.0F, 320.0F, 100.0F);
  auto* commands = plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr,
               "creates large complete-context UI output"))
    return false;
  constexpr std::array<std::uint32_t, 4> clusters{0, 2, 4, 6};
  std::array<std::uint32_t, 4> range_glyphs{};
  std::array<float, 4> range_positions{};
  for (std::size_t index = 0; ok && index < clusters.size(); ++index) {
    ok = require(find_glyph(context, commands, clusters[index],
                             &range_glyphs[index]) &&
                     find_glyph_x(context, commands, clusters[index],
                                  &range_positions[index]),
                 "renders a glyph from the cached large paragraph range");
  }

  ok = ok && require(
                   plainroot_ui_text_area_set_text_with_paragraph_summaries_v2(
                       area, item.data(),
                       static_cast<std::uint32_t>(item.size()), &summary, 1) ==
                       PLAINROOT_UI_RESULT_OK,
                   "sets the V2 reference for the large paragraph") &&
       layout(context, 0.0F, 0.0F, 320.0F, 100.0F);
  std::array<std::uint32_t, 4> reference_glyphs{};
  std::array<float, 4> reference_positions{};
  for (std::size_t index = 0; ok && index < clusters.size(); ++index) {
    ok = require(find_glyph(context, commands, clusters[index],
                            &reference_glyphs[index]) &&
                     find_glyph_x(context, commands, clusters[index],
                                  &reference_positions[index]),
                 "renders a glyph from the full-context reference");
  }
  for (std::size_t index = 0; ok && index < clusters.size(); ++index)
    ok = require(range_glyphs[index] == reference_glyphs[index] &&
                     std::abs(range_positions[index] -
                              reference_positions[index]) < 0.05F,
                 "cached large-paragraph range matches full-context layout");

  plainroot_render_command_list_v2_destroy(commands);
  return ok;
}

bool revision_bound_paragraph_cache_refreshes(
    plainroot_ui_context* context, plainroot_ui_widget* area) {
  const std::string first =
      "abc (\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d) xyz";
  const std::string second =
      "abc (\xd7\xa2\xd7\x95\xd7\x9c\xd7\x9d) xyz";
  const std::size_t first_offset = first.find('\xd7');
  const std::size_t second_offset = second.find('\xd7');
  constexpr std::array<std::uint32_t, 4> clusters{0, 2, 4, 6};
  if (!require(first.size() == second.size() &&
                   first_offset != std::string::npos &&
                   second_offset == first_offset,
               "builds equal-length complete paragraphs for cache invalidation"))
    return false;

  auto* commands = plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr, "creates revision-bound cache output"))
    return false;

  const auto set_v3 = [&](const std::string& paragraph,
                          std::uint64_t document_id,
                          std::uint64_t revision) {
    plainroot_ui_text_area_paragraph_summary_v3 summary{};
    summary.struct_size = sizeof(summary);
    summary.base.struct_size = sizeof(summary.base);
    summary.base.summary.struct_size = sizeof(summary.base.summary);
    summary.base.summary.kind =
        PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_COMPLETE_CONTEXT_V1;
    summary.base.summary.paragraph.direction.struct_size =
        sizeof(summary.base.summary.paragraph.direction);
    summary.base.summary.paragraph.direction.direction =
        PLAINROOT_UI_TEXT_DIRECTION_INHERIT;
    summary.base.summary.paragraph.direction.paragraph_byte_length =
        paragraph.size();
    summary.base.summary.paragraph.direction.source_slice_byte_offset =
        first_offset;
    summary.base.shaping_context_utf8 = paragraph.data();
    summary.base.shaping_context_utf8_length =
        static_cast<std::uint32_t>(paragraph.size());
    summary.base.shaping_context_item_offset =
        static_cast<std::uint32_t>(first_offset);
    summary.document_id = document_id;
    summary.document_revision = revision;
    summary.paragraph_document_byte_base = 4096;
    const std::string_view item(paragraph.data() + first_offset,
                                paragraph.size() - first_offset - 5);
    summary.base.summary.line_start_utf8_byte = 0;
    return plainroot_ui_text_area_set_text_with_paragraph_summaries_v3(
        area, item.data(), static_cast<std::uint32_t>(item.size()), &summary,
        1);
  };

  const auto set_v2_reference = [&](const std::string& paragraph) {
    plainroot_ui_text_area_paragraph_summary_v2 summary{};
    summary.struct_size = sizeof(summary);
    summary.summary.struct_size = sizeof(summary.summary);
    summary.summary.kind =
        PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_COMPLETE_CONTEXT_V1;
    summary.summary.paragraph.direction.struct_size =
        sizeof(summary.summary.paragraph.direction);
    summary.summary.paragraph.direction.direction =
        PLAINROOT_UI_TEXT_DIRECTION_INHERIT;
    summary.summary.paragraph.direction.paragraph_byte_length =
        paragraph.size();
    summary.summary.paragraph.direction.source_slice_byte_offset =
        first_offset;
    summary.shaping_context_utf8 = paragraph.data();
    summary.shaping_context_utf8_length =
        static_cast<std::uint32_t>(paragraph.size());
    summary.shaping_context_item_offset =
        static_cast<std::uint32_t>(first_offset);
    const std::string_view item(paragraph.data() + first_offset,
                                paragraph.size() - first_offset - 5);
    summary.summary.line_start_utf8_byte = 0;
    return plainroot_ui_text_area_set_text_with_paragraph_summaries_v2(
        area, item.data(), static_cast<std::uint32_t>(item.size()), &summary,
        1);
  };

  const auto collect = [&](std::array<std::uint32_t, 4>* glyphs,
                           std::array<float, 4>* positions) {
    if (glyphs == nullptr || positions == nullptr ||
        !layout(context, 0.0F, 0.0F, 320.0F, 100.0F))
      return false;
    for (std::size_t index = 0; index < clusters.size(); ++index) {
      if (!find_glyph(context, commands, clusters[index], &(*glyphs)[index]) ||
          !find_glyph_x(context, commands, clusters[index],
                        &(*positions)[index]))
        return false;
    }
    return true;
  };

  bool ok = require(set_v3(first, 501, 7) == PLAINROOT_UI_RESULT_OK,
                    "accepts the first revision-bound complete paragraph");
  std::array<std::uint32_t, 4> first_glyphs{};
  std::array<float, 4> first_positions{};
  ok = ok && require(collect(&first_glyphs, &first_positions),
                     "lays out and caches its visible paragraph range");

  std::array<std::uint32_t, 4> actual_glyphs{};
  std::array<float, 4> actual_positions{};
  std::array<std::uint32_t, 4> expected_glyphs{};
  std::array<float, 4> expected_positions{};
  ok = ok && require(set_v3(second, 501, 8) == PLAINROOT_UI_RESULT_OK,
                     "accepts a new revision for edited paragraph bytes") &&
       require(collect(&actual_glyphs, &actual_positions),
               "lays out the edited paragraph after revision change") &&
       require(set_v2_reference(second) == PLAINROOT_UI_RESULT_OK,
               "sets the V2 full-paragraph reference for edited bytes") &&
       require(collect(&expected_glyphs, &expected_positions),
               "lays out the edited paragraph reference");
  for (std::size_t index = 0; ok && index < clusters.size(); ++index)
    ok = require(actual_glyphs[index] == expected_glyphs[index] &&
                     std::abs(actual_positions[index] -
                              expected_positions[index]) < 0.05F,
                 "revision change rebuilds the cached paragraph analysis");

  ok = ok && require(set_v3(second, 501, 8) == PLAINROOT_UI_RESULT_OK,
                     "restores the cached identity before switching documents") &&
       require(collect(&actual_glyphs, &actual_positions),
               "lays out the cached paragraph before document switch") &&
       require(set_v3(first, 502, 8) == PLAINROOT_UI_RESULT_OK,
                     "accepts a new document identity at the same revision") &&
       require(collect(&actual_glyphs, &actual_positions),
               "lays out the new document's paragraph") &&
       require(set_v2_reference(first) == PLAINROOT_UI_RESULT_OK,
               "sets the V2 reference for the new document") &&
       require(collect(&expected_glyphs, &expected_positions),
               "lays out the new-document paragraph reference");
  for (std::size_t index = 0; ok && index < clusters.size(); ++index)
    ok = require(actual_glyphs[index] == expected_glyphs[index] &&
                     std::abs(actual_positions[index] -
                              expected_positions[index]) < 0.05F,
                 "document identity change rebuilds cached analysis");

  plainroot_render_command_list_v2_destroy(commands);
  return ok;
}

bool horizontal_navigation_uses_paragraph_direction() {
  Context context(PLAINROOT_UI_TEXT_LTR, "en");
  if (!require(static_cast<bool>(context),
               "creates the mixed-direction navigation context"))
    return false;
  auto *root = plainroot_ui_box_create_v1(
      context.get(), PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 0.0F);
  auto *area = plainroot_ui_text_area_create_v1(
      context.get(), "", 0, "", 0, 128, 3, 0.0F, nullptr, nullptr);
  constexpr std::string_view text = "abc\n\xd7\x90\xd7\x91\xd7\x92";
  if (!require(root != nullptr && area != nullptr,
               "creates a mixed-direction navigation text area") ||
      !add(root, area) ||
      !require(plainroot_ui_context_set_root_v1(context.get(), root) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets the mixed-direction navigation root"))
    return false;

  plainroot_ui_text_area_paragraph_summary_v2 summaries[2]{};
  for (auto &summary : summaries) {
    summary.struct_size = sizeof(summary);
    summary.summary.struct_size = sizeof(summary.summary);
    summary.summary.kind =
        PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_V1;
    summary.summary.paragraph.direction.struct_size =
        sizeof(summary.summary.paragraph.direction);
  }
  summaries[0].summary.line_start_utf8_byte = 0;
  summaries[0].summary.paragraph.direction.direction = PLAINROOT_UI_TEXT_LTR;
  summaries[0].summary.paragraph.direction.paragraph_byte_length = 3;
  summaries[1].summary.line_start_utf8_byte = 4;
  summaries[1].summary.paragraph.direction.direction = PLAINROOT_UI_TEXT_RTL;
  summaries[1].summary.paragraph.direction.paragraph_byte_length = 6;
  if (!require(plainroot_ui_text_area_set_text_with_paragraph_summaries_v2(
                  area, text.data(), static_cast<std::uint32_t>(text.size()),
                  summaries, 2) == PLAINROOT_UI_RESULT_OK,
              "sets lines with independent paragraph directions") ||
      !layout(context.get(), 0.0F, 0.0F, 320.0F, 120.0F))
    return false;

  const auto area_bounds = bounds(area);
  auto pointer = event(PLAINROOT_UI_EVENT_POINTER_DOWN,
                       area_bounds.x + area_bounds.width / 2.0F,
                       area_bounds.y + area_bounds.height / 2.0F);
  if (!require(plainroot_ui_context_handle_event_v1(context.get(), &pointer) ==
                   PLAINROOT_UI_RESULT_OK,
               "focuses the mixed-direction text area") ||
      !require(plainroot_ui_text_area_set_selection_v2(
                   area, 4, 4,
                   PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING,
                   PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets independent visual affinities for a text-area caret"))
    return false;
  std::size_t affinity_anchor = 0;
  std::size_t affinity_cursor = 0;
  std::uint32_t anchor_affinity = 0;
  std::uint32_t cursor_affinity = 0;
  if (!require(plainroot_ui_text_area_get_selection_v2(
                   area, &affinity_anchor, &affinity_cursor, &anchor_affinity,
                   &cursor_affinity) == PLAINROOT_UI_RESULT_OK &&
                   affinity_anchor == 4 && affinity_cursor == 4 &&
                   anchor_affinity ==
                       PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING &&
                   cursor_affinity ==
                       PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING,
               "returns both stored visual caret affinities") ||
      !require(plainroot_ui_text_area_set_selection_v1(area, 4, 4) ==
                   PLAINROOT_UI_RESULT_OK,
               "places the caret at the RTL paragraph start"))
    return false;

  auto right = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0.0F, 0.0F,
                     PLAINROOT_UI_KEY_RIGHT);
  std::size_t anchor = 0;
  std::size_t cursor = 0;
  return require(plainroot_ui_context_handle_event_v1(context.get(), &right) ==
                         PLAINROOT_UI_RESULT_OK &&
                     plainroot_ui_text_area_get_selection_v1(
                         area, &anchor, &cursor) == PLAINROOT_UI_RESULT_OK &&
                     anchor == 3 && cursor == 3,
                 "visual Right from an RTL paragraph start enters the prior row");
}

}  // namespace

int main() {
  Context context(PLAINROOT_UI_TEXT_LTR, "en");
  if (!require(static_cast<bool>(context), "UI context creation"))
    return 1;
  constexpr std::string_view paragraph =
      "Plainroot bounded ASCII paragraph summary integration";
  constexpr std::size_t slice_offset = 12;
  constexpr std::string_view text = paragraph.substr(slice_offset, 30);
  auto *area = plainroot_ui_text_area_create_v1(
      context.get(), "", 0, "", 0, 4096, 4, 0.0F, nullptr, nullptr);
  auto *root = plainroot_ui_box_create_v1(
      context.get(), PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 0.0F);
  if (!require(area != nullptr && root != nullptr, "text area creation") ||
      !add(root, area) ||
      !require(plainroot_ui_context_set_root_v1(context.get(), root) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets the text area test root"))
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

  if (!arabic_context_reaches_renderer(context.get(), area)) return 1;
  if (!direction_summary_controls_bidi_base(context.get(), area)) return 1;
  if (!mixed_paragraph_window_keeps_arabic_joining(context.get(), area))
    return 1;
  if (!complete_paragraph_context_resolves_window(context.get(), area))
    return 1;
  if (!bounded_bidi_context_reaches_renderer(context.get(), area)) return 1;
  if (!large_complete_paragraph_context_is_accepted(context.get(), area))
    return 1;
  if (!revision_bound_paragraph_cache_refreshes(context.get(), area))
    return 1;
  if (!horizontal_navigation_uses_paragraph_direction()) return 1;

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
