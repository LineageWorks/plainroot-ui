#include "test_support.hpp"

#include <plainroot/render/text_bidi_source_prototype.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

using namespace ui_test;

namespace {

struct AnalysisDeleter {
  void operator()(plainroot_render_text_bidi_source_analysis_v1* value) const {
    plainroot_render_text_bidi_source_analysis_destroy_v1(value);
  }
};
struct WindowDeleter {
  void operator()(plainroot_render_text_bidi_source_window_v1* value) const {
    plainroot_render_text_bidi_source_window_destroy_v1(value);
  }
};
using Analysis = std::unique_ptr<plainroot_render_text_bidi_source_analysis_v1,
                                 AnalysisDeleter>;
using Window = std::unique_ptr<plainroot_render_text_bidi_source_window_v1,
                                WindowDeleter>;

struct Source {
  std::string_view text;
  std::uint64_t identity = 11;
  std::uint64_t revision = 2;
  std::size_t max_read = 5;
};

struct GlyphPosition {
  std::uint32_t glyph = 0;
  std::uint32_t cluster = 0;
  float x = 0.0F;
};

std::uint32_t read_at(void* user_data, std::uint64_t identity,
                      std::uint64_t revision, std::uint64_t offset,
                      char* destination, std::size_t requested,
                      std::size_t* bytes_read) {
  auto* source = static_cast<Source*>(user_data);
  if (bytes_read == nullptr) return PLAINROOT_RENDER_TEXT_BIDI_SOURCE_READ_ERROR;
  *bytes_read = 0;
  if (source == nullptr || destination == nullptr ||
      identity != source->identity || revision != source->revision ||
      offset >= source->text.size())
    return PLAINROOT_RENDER_TEXT_BIDI_SOURCE_READ_ERROR;
  const auto amount = std::min<std::size_t>(
      {requested, source->max_read,
       source->text.size() - static_cast<std::size_t>(offset)});
  std::memcpy(destination, source->text.data() + offset, amount);
  *bytes_read = amount;
  return PLAINROOT_RENDER_TEXT_BIDI_SOURCE_READ_OK;
}

Analysis analyze(Source* source) {
  plainroot_render_text_bidi_source_options_v1 options{};
  options.struct_size = sizeof(options);
  options.source.struct_size = sizeof(options.source);
  options.source.user_data = source;
  options.source.read_at = read_at;
  options.source.byte_length = source->text.size();
  options.source.identity = source->identity;
  options.source.revision = source->revision;
  options.paragraph_direction = PLAINROOT_RENDER_TEXT_PARAGRAPH_DIRECTION_AUTO;
  return Analysis(plainroot_render_text_bidi_source_analysis_create_v1(&options));
}

std::vector<plainroot_render_text_bidi_source_visual_run_v1> get_runs(
    const plainroot_render_text_bidi_source_window_v1* window) {
  const auto count =
      plainroot_render_text_bidi_source_window_visual_run_count_v1(window);
  std::vector<plainroot_render_text_bidi_source_visual_run_v1> result(count);
  for (std::size_t index = 0; index < count; ++index) {
    result[index].struct_size = sizeof(result[index]);
    require(plainroot_render_text_bidi_source_window_get_visual_run_v1(
                window, index, &result[index]) != 0,
            "reads a source-resolved visual run");
  }
  return result;
}

bool capture_text(plainroot_ui_context* context,
                  plainroot_render_command_list_v2* commands,
                  std::vector<GlyphPosition>* glyphs, float* advance,
                  std::vector<std::pair<std::uint32_t, std::uint32_t>>*
                      carets = nullptr) {
  glyphs->clear();
  *advance = 0.0F;
  if (carets != nullptr) carets->clear();
  plainroot_render_command_list_v2_clear(commands);
  if (plainroot_ui_context_emit_v1(context, commands) != PLAINROOT_UI_RESULT_OK)
    return false;
  for (std::size_t command_index = 0;
       command_index < plainroot_render_command_list_v2_count(commands);
       ++command_index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (!plainroot_render_command_list_v2_get(commands, command_index,
                                               &command) ||
        command.base.type != PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT ||
        command.layout == nullptr)
      continue;
    plainroot_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    if (!plainroot_render_text_layout_metrics_v1(command.layout, &metrics))
      return false;
    *advance = metrics.advance_x;
    if (carets != nullptr) {
      const auto caret_count =
          plainroot_render_text_layout_caret_stop_count_v1(command.layout);
      for (std::size_t caret_index = 0; caret_index < caret_count;
           ++caret_index) {
        plainroot_render_text_caret_stop_v1 caret{};
        caret.struct_size = sizeof(caret);
        if (!plainroot_render_text_layout_caret_stop_v1(
                command.layout, caret_index, &caret))
          return false;
        carets->emplace_back(caret.utf8_offset, caret.affinity);
      }
    }
    for (std::size_t glyph_index = 0;
         glyph_index < plainroot_render_text_layout_glyph_count(command.layout);
         ++glyph_index) {
      plainroot_render_text_glyph_v1 glyph{};
      glyph.struct_size = sizeof(glyph);
      if (!plainroot_render_text_layout_glyph_v1(command.layout, glyph_index,
                                                 &glyph))
        return false;
      glyphs->push_back({glyph.glyph_id, glyph.cluster, glyph.x});
    }
  }
  return !glyphs->empty();
}

bool set_source_runs(plainroot_ui_widget* area, const std::string& text,
                     const std::vector<
                         plainroot_render_text_bidi_source_visual_run_v1>& runs) {
  plainroot_ui_text_area_paragraph_summary_v4 summary{};
  summary.struct_size = sizeof(summary);
  summary.base.struct_size = sizeof(summary.base);
  summary.base.base.struct_size = sizeof(summary.base.base);
  summary.base.base.summary.struct_size =
      sizeof(summary.base.base.summary);
  summary.base.base.summary.kind =
      PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_BIDI_SOURCE_WINDOW_V1;
  summary.base.base.summary.paragraph.direction.struct_size =
      sizeof(summary.base.base.summary.paragraph.direction);
  summary.base.base.summary.paragraph.direction.direction =
      PLAINROOT_UI_TEXT_LTR;
  summary.base.base.summary.paragraph.direction.paragraph_byte_length =
      text.size();
  summary.base.base.summary.paragraph.direction.source_slice_byte_offset = 0;
  summary.base.base.shaping_context_utf8 = text.data();
  summary.base.base.shaping_context_utf8_length =
      static_cast<std::uint32_t>(text.size());
  summary.base.base.shaping_context_item_offset = 0;
  summary.base.document_id = 19;
  summary.base.document_revision = 2;
  summary.base.paragraph_document_byte_base = 4096;
  summary.source_window_byte_offset = 0;
  summary.visual_runs = runs.data();
  summary.visual_run_count = runs.size();
  summary.output_budget_bytes = 2 * 1024 * 1024;
  return plainroot_ui_text_area_set_text_with_paragraph_summaries_v4(
             area, text.data(), static_cast<std::uint32_t>(text.size()),
             &summary, 1) == PLAINROOT_UI_RESULT_OK;
}

bool set_complete_reference(plainroot_ui_widget* area,
                            const std::string& text) {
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
  summary.base.summary.paragraph.direction.paragraph_byte_length = text.size();
  summary.base.summary.paragraph.direction.source_slice_byte_offset = 0;
  summary.base.shaping_context_utf8 = text.data();
  summary.base.shaping_context_utf8_length =
      static_cast<std::uint32_t>(text.size());
  summary.document_id = 23;
  summary.document_revision = 1;
  summary.paragraph_document_byte_base = 4096;
  return plainroot_ui_text_area_set_text_with_paragraph_summaries_v3(
             area, text.data(), static_cast<std::uint32_t>(text.size()),
             &summary, 1) == PLAINROOT_UI_RESULT_OK;
}

}  // namespace

int main() {
  Context context(PLAINROOT_UI_TEXT_LTR, "en");
  if (!require(static_cast<bool>(context), "creates a UI context")) return 1;
  constexpr std::string_view view = "hello (مرحبا) PlainrootDE 123";
  const std::string text(view);
  Source source{text};
  Analysis analysis = analyze(&source);
  if (!require(analysis != nullptr, "creates source-backed bidi analysis"))
    return 1;
  plainroot_render_text_bidi_source_metrics_v1 analysis_metrics{};
  analysis_metrics.struct_size = sizeof(analysis_metrics);
  if (!require(plainroot_render_text_bidi_source_analysis_get_metrics_v1(
                   analysis.get(), &analysis_metrics) != 0 &&
                   analysis_metrics.status ==
                       PLAINROOT_RENDER_TEXT_BIDI_SOURCE_OK,
               "indexes the mixed-script paragraph"))
    return 1;
  Window window(plainroot_render_text_bidi_source_analysis_resolve_window_v1(
      analysis.get(), source.identity, source.revision, 0, text.size()));
  if (!require(window != nullptr, "resolves the visible text window")) return 1;
  const auto runs = get_runs(window.get());

  auto* area = plainroot_ui_text_area_create_v1(
      context.get(), "", 0, "", 0, 4096, 4, 0.0F, nullptr, nullptr);
  auto* root = plainroot_ui_box_create_v1(
      context.get(), PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 0.0F);
  if (!require(area != nullptr && root != nullptr, "creates a text area") ||
      !add(root, area) ||
      !require(plainroot_ui_context_set_root_v1(context.get(), root) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets the root widget") ||
      !require(layout(context.get(), 0.0F, 0.0F, 600.0F, 120.0F),
               "lays out the text area"))
    return 1;

  auto* commands = plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr, "creates render commands")) return 1;
  std::vector<GlyphPosition> expected;
  std::vector<GlyphPosition> actual;
  float expected_advance = 0.0F;
  float actual_advance = 0.0F;
  bool ok = require(set_complete_reference(area, text),
                    "sets the complete-paragraph reference") &&
            require(layout(context.get(), 0.0F, 0.0F, 600.0F, 120.0F),
                    "lays out the complete-paragraph reference") &&
            require(capture_text(context.get(), commands, &expected,
                                 &expected_advance),
                    "captures the reference glyph positions");
  ok = ok &&
       require(set_source_runs(area, text, runs),
               "sets V4 source-resolved visual runs") &&
       require(layout(context.get(), 0.0F, 0.0F, 600.0F, 120.0F),
               "lays out source-resolved visual runs") &&
       require(capture_text(context.get(), commands, &actual, &actual_advance),
               "captures source-resolved glyph positions");
  ok = ok &&
       require(expected.size() == actual.size(),
               "V4 keeps the reference glyph count") &&
       require(std::abs(expected_advance - actual_advance) < 0.05F,
               "V4 keeps the reference visual advance");
  if (expected.size() == actual.size()) {
    for (std::size_t index = 0; index < expected.size(); ++index) {
      ok = ok &&
           require(expected[index].glyph == actual[index].glyph &&
                       expected[index].cluster == actual[index].cluster &&
                       std::abs(expected[index].x - actual[index].x) < 0.05F,
                   "V4 matches glyph IDs, source clusters, and x positions");
    }
  }

  std::string tabbed_text;
  for (std::size_t index = 0; index < 64; ++index)
    tabbed_text.append("abc\tمرحبا Plainroot 123 ");
  Source tabbed_source{tabbed_text};
  Analysis tabbed_analysis = analyze(&tabbed_source);
  Window tabbed_window;
  std::vector<plainroot_render_text_bidi_source_visual_run_v1> tabbed_runs;
  if (tabbed_analysis != nullptr) {
    tabbed_window =
        Window(plainroot_render_text_bidi_source_analysis_resolve_window_v1(
            tabbed_analysis.get(), tabbed_source.identity,
            tabbed_source.revision, 0, tabbed_text.size()));
    if (tabbed_window != nullptr)
      tabbed_runs = get_runs(tabbed_window.get());
  }
  ok = ok &&
       require(tabbed_analysis != nullptr && tabbed_window != nullptr &&
                   !tabbed_runs.empty(),
               "resolves mixed-script source runs around tab characters") &&
       require(set_complete_reference(area, tabbed_text),
               "sets a full-paragraph tab expansion reference") &&
       require(layout(context.get(), 0.0F, 0.0F, 600.0F, 120.0F),
               "lays out the full-paragraph tab expansion reference") &&
       require(
           capture_text(context.get(), commands, &expected, &expected_advance),
           "captures the full-paragraph tab expansion reference") &&
       require(set_source_runs(area, tabbed_text, tabbed_runs),
               "sets source-resolved runs for a tabbed paragraph") &&
       require(layout(context.get(), 0.0F, 0.0F, 600.0F, 120.0F),
               "lays out translated source runs around expanded tabs") &&
       require(capture_text(context.get(), commands, &actual, &actual_advance),
               "captures the source-resolved tabbed layout") &&
       require(expected.size() == actual.size(),
               "tab expansion keeps the reference glyph count") &&
       require(std::abs(expected_advance - actual_advance) < 0.05F,
               "tab expansion keeps the reference visual advance");
  if (expected.size() == actual.size()) {
    for (std::size_t index = 0; index < expected.size(); ++index) {
      ok = ok &&
           require(expected[index].glyph == actual[index].glyph &&
                       expected[index].cluster == actual[index].cluster &&
                       std::abs(expected[index].x - actual[index].x) < 0.05F,
                   "tabbed source layout matches full-context glyphs");
    }
  }

  const std::string large_paragraph =
      std::string("אabc") + std::string(256 * 1024, 'x');
  Source large_source{large_paragraph};
  large_source.max_read = 64 * 1024;
  Analysis large_analysis = analyze(&large_source);
  ok = ok &&
       require(large_analysis != nullptr,
               "creates a streaming-index bidi source") &&
       require(large_analysis != nullptr &&
                   plainroot_render_text_bidi_source_analysis_get_metrics_v1(
                       large_analysis.get(), &analysis_metrics) != 0 &&
                   analysis_metrics.status ==
                       PLAINROOT_RENDER_TEXT_BIDI_SOURCE_OK &&
                   analysis_metrics.n0_status !=
                       PLAINROOT_RENDER_TEXT_BIDI_SOURCE_N0_NOT_AVAILABLE,
               "indexes a paragraph larger than the full fallback limit");
  if (large_analysis != nullptr) {
    constexpr std::uint64_t clipped_start = 2;
    constexpr std::uint32_t clipped_length = 3;
    Window clipped_window(
        plainroot_render_text_bidi_source_analysis_resolve_window_v1(
            large_analysis.get(), large_source.identity,
            large_source.revision, clipped_start, clipped_length));
    ok = ok && require(clipped_window != nullptr,
                       "resolves a small window in a large paragraph");
    if (clipped_window != nullptr) {
      const auto clipped_runs = get_runs(clipped_window.get());
      plainroot_render_text_bidi_source_window_edges_v1 edges{};
      edges.struct_size = sizeof(edges);
      ok = ok && require(
                     plainroot_render_text_bidi_source_analysis_resolve_window_edges_v1(
                         large_analysis.get(), large_source.identity,
                         large_source.revision, clipped_start, clipped_length,
                         &edges) != 0 &&
                         edges.status ==
                             PLAINROOT_RENDER_TEXT_BIDI_SOURCE_OK &&
                         edges.has_preceding_level != 0 &&
                         ((edges.preceding_resolved_level ^
                           clipped_runs.front().resolved_level) &
                          1U) != 0,
                     "provides the preceding opposite-direction level");

      const std::string visible_text = "abc";
      const std::string shaping_context = "אabc";
      plainroot_ui_text_area_paragraph_summary_v5 source_summary{};
      source_summary.struct_size = sizeof(source_summary);
      source_summary.base.struct_size = sizeof(source_summary.base);
      source_summary.base.base.struct_size =
          sizeof(source_summary.base.base);
      source_summary.base.base.base.struct_size =
          sizeof(source_summary.base.base.base);
      source_summary.base.base.base.summary.struct_size =
          sizeof(source_summary.base.base.base.summary);
      source_summary.base.base.base.summary.kind =
          PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_BIDI_SOURCE_WINDOW_V1;
      auto& direction = source_summary.base.base.base.summary.paragraph.direction;
      direction.struct_size = sizeof(direction);
      direction.direction = PLAINROOT_UI_TEXT_RTL;
      direction.paragraph_byte_length = large_paragraph.size();
      direction.source_slice_byte_offset = clipped_start;
      source_summary.base.base.base.shaping_context_utf8 =
          shaping_context.data();
      source_summary.base.base.base.shaping_context_utf8_length =
          static_cast<std::uint32_t>(shaping_context.size());
      source_summary.base.base.base.shaping_context_item_offset =
          static_cast<std::uint32_t>(clipped_start);
      source_summary.base.base.document_id = 29;
      source_summary.base.base.document_revision = 1;
      source_summary.base.base.paragraph_document_byte_base = 8192;
      source_summary.base.source_window_byte_offset = clipped_start;
      source_summary.base.visual_runs = clipped_runs.data();
      source_summary.base.visual_run_count = clipped_runs.size();
      source_summary.base.output_budget_bytes = 2 * 1024 * 1024;
      source_summary.has_preceding_level = edges.has_preceding_level;
      source_summary.preceding_resolved_level =
          edges.preceding_resolved_level;
      ok = ok && require(
                     plainroot_ui_text_area_set_text_with_paragraph_summaries_v5(
                         area, visible_text.data(),
                         static_cast<std::uint32_t>(visible_text.size()),
                         &source_summary, 1) == PLAINROOT_UI_RESULT_OK,
                     "sets V5 source-window edge metadata") &&
           require(layout(context.get(), 0.0F, 0.0F, 600.0F, 120.0F),
                   "lays out V5 source-window metadata");
      std::vector<std::pair<std::uint32_t, std::uint32_t>> clipped_carets;
      ok = ok && require(capture_text(context.get(), commands, &actual,
                                      &actual_advance, &clipped_carets),
                         "captures source-window caret affinities") &&
           require(std::find(clipped_carets.begin(), clipped_carets.end(),
                             std::pair<std::uint32_t, std::uint32_t>{
                                 0, PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING}) !=
                       clipped_carets.end() &&
                       std::find(clipped_carets.begin(), clipped_carets.end(),
                                 std::pair<std::uint32_t, std::uint32_t>{
                                     0, PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING}) !=
                           clipped_carets.end(),
                   "UI passes both caret affinities at the clipped edge");
    }
  }

  auto incomplete_runs = runs;
  if (incomplete_runs.size() > 1) incomplete_runs.pop_back();
  ok = ok && require(set_source_runs(area, text, incomplete_runs),
                     "accepts bounded run metadata for fallback") &&
       require(layout(context.get(), 0.0F, 0.0F, 600.0F, 120.0F),
               "lays out the fallback text window") &&
       require(capture_text(context.get(), commands, &actual, &actual_advance),
               "fallback still produces visible text");

  const std::string extended_text = text + "\nplain";
  std::array<plainroot_ui_text_area_paragraph_summary_v4, 2> summaries{};
  auto &mixed = summaries[0];
  mixed.struct_size = sizeof(mixed);
  mixed.base.struct_size = sizeof(mixed.base);
  mixed.base.base.struct_size = sizeof(mixed.base.base);
  mixed.base.base.summary.struct_size = sizeof(mixed.base.base.summary);
  mixed.base.base.summary.kind =
      PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_BIDI_SOURCE_WINDOW_V1;
  mixed.base.base.summary.paragraph.direction.struct_size =
      sizeof(mixed.base.base.summary.paragraph.direction);
  mixed.base.base.summary.paragraph.direction.direction = PLAINROOT_UI_TEXT_LTR;
  mixed.base.base.summary.paragraph.direction.paragraph_byte_length =
      text.size();
  mixed.base.base.summary.paragraph.direction.source_slice_byte_offset = 0;
  mixed.base.base.shaping_context_utf8 = text.data();
  mixed.base.base.shaping_context_utf8_length =
      static_cast<std::uint32_t>(text.size());
  mixed.base.document_id = 19;
  mixed.base.document_revision = 3;
  mixed.base.paragraph_document_byte_base = 4096;
  mixed.visual_runs = runs.data();
  mixed.visual_run_count = runs.size();
  mixed.output_budget_bytes = 2 * 1024 * 1024;

  auto &plain = summaries[1];
  plain.struct_size = sizeof(plain);
  plain.base.struct_size = sizeof(plain.base);
  plain.base.base.struct_size = sizeof(plain.base.base);
  plain.base.base.summary.struct_size = sizeof(plain.base.base.summary);
  plain.base.base.summary.kind =
      PLAINROOT_UI_TEXT_AREA_PARAGRAPH_SUMMARY_DIRECTION_V1;
  plain.base.base.summary.line_start_utf8_byte =
      static_cast<std::uint32_t>(text.size() + 1);
  plain.base.base.summary.paragraph.direction.struct_size =
      sizeof(plain.base.base.summary.paragraph.direction);
  plain.base.base.summary.paragraph.direction.direction = PLAINROOT_UI_TEXT_LTR;
  plain.base.base.summary.paragraph.direction.paragraph_byte_length = 5;
  plain.base.document_id = 19;
  plain.base.document_revision = 3;
  plain.base.paragraph_document_byte_base = 4096 + text.size() + 1;
  ok = ok && require(
                  plainroot_ui_text_area_set_text_with_paragraph_summaries_v4(
                      area, extended_text.data(),
                      static_cast<std::uint32_t>(extended_text.size()),
                      summaries.data(), summaries.size()) ==
                      PLAINROOT_UI_RESULT_OK,
                  "accepts source-bidi metadata beside an ordinary V4 summary") &&
       require(layout(context.get(), 0.0F, 0.0F, 600.0F, 120.0F),
               "lays out mixed and ordinary V4 summaries") &&
       require(capture_text(context.get(), commands, &actual, &actual_advance),
               "renders both V4 summary kinds");

  plainroot_render_command_list_v2_destroy(commands);
  return ok ? 0 : 1;
}
