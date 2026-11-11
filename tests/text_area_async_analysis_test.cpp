#include "test_support.hpp"

#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>

using namespace ui_test;

namespace {

struct WakeupState {
  std::mutex mutex;
  std::condition_variable changed;
  std::uint32_t calls = 0;
};

void wakeup(void* user_data) {
  auto* state = static_cast<WakeupState*>(user_data);
  {
    std::lock_guard lock(state->mutex);
    ++state->calls;
  }
  state->changed.notify_all();
}

bool wait_for_wakeups(WakeupState& state, std::uint32_t count) {
  std::unique_lock lock(state.mutex);
  return state.changed.wait_for(lock, std::chrono::seconds(10),
                                [&] { return state.calls >= count; });
}

std::string paragraph_with_word(std::string_view word) {
  std::string paragraph(220 * 1024, 'a');
  paragraph.replace(paragraph.size() - word.size(), word.size(), word);
  return paragraph;
}

plainroot_ui_result_v1 set_v3(plainroot_ui_widget* area,
                              const std::string& paragraph,
                              std::string_view word,
                              std::uint64_t revision) {
  const auto offset = paragraph.find(word);
  if (offset == std::string::npos) return PLAINROOT_UI_RESULT_INTERNAL_ERROR;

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
      static_cast<std::uint32_t>(paragraph.size());
  summary.base.summary.paragraph.direction.source_slice_byte_offset =
      static_cast<std::uint32_t>(offset);
  summary.base.shaping_context_utf8 = paragraph.data();
  summary.base.shaping_context_utf8_length =
      static_cast<std::uint32_t>(paragraph.size());
  summary.base.shaping_context_item_offset =
      static_cast<std::uint32_t>(offset);
  summary.document_id = 17;
  summary.document_revision = revision;
  summary.paragraph_document_byte_base = 0;
  return plainroot_ui_text_area_set_text_with_paragraph_summaries_v3(
      area, word.data(), static_cast<std::uint32_t>(word.size()), &summary, 1);
}

plainroot_ui_result_v1 set_v2_reference(plainroot_ui_widget* area,
                                        const std::string& paragraph,
                                        std::string_view word) {
  const auto offset = paragraph.find(word);
  if (offset == std::string::npos) return PLAINROOT_UI_RESULT_INTERNAL_ERROR;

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
      static_cast<std::uint32_t>(paragraph.size());
  summary.summary.paragraph.direction.source_slice_byte_offset =
      static_cast<std::uint32_t>(offset);
  summary.shaping_context_utf8 = paragraph.data();
  summary.shaping_context_utf8_length =
      static_cast<std::uint32_t>(paragraph.size());
  summary.shaping_context_item_offset = static_cast<std::uint32_t>(offset);
  return plainroot_ui_text_area_set_text_with_paragraph_summaries_v2(
      area, word.data(), static_cast<std::uint32_t>(word.size()), &summary, 1);
}

bool collect_glyphs(plainroot_ui_context* context,
                    plainroot_render_command_list_v2* commands,
                    std::array<std::uint32_t, 4>* glyphs) {
  constexpr std::array<std::uint32_t, 4> clusters{0, 2, 4, 6};
  if (context == nullptr || commands == nullptr || glyphs == nullptr)
    return false;
  plainroot_render_command_list_v2_clear(commands);
  if (plainroot_ui_context_emit_v1(context, commands) != PLAINROOT_UI_RESULT_OK)
    return false;
  for (std::size_t index = 0; index < clusters.size(); ++index) {
    bool found = false;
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
      for (std::size_t glyph_index = 0;
           glyph_index <
           plainroot_render_text_layout_glyph_count(command.layout);
           ++glyph_index) {
        plainroot_render_text_glyph_v1 glyph{};
        glyph.struct_size = sizeof(glyph);
        if (!plainroot_render_text_layout_glyph_v1(command.layout, glyph_index,
                                                   &glyph))
          return false;
        if (glyph.cluster == clusters[index]) {
          (*glyphs)[index] = glyph.glyph_id;
          found = true;
          break;
        }
      }
      if (found) break;
    }
    if (!found) return false;
  }
  return true;
}

}  // namespace

int main() {
  WakeupState wakeups;
  Context context(PLAINROOT_UI_TEXT_LTR, "en");
  if (!require(static_cast<bool>(context), "creates async-analysis context"))
    return 1;

  auto* root = plainroot_ui_box_create_v1(
      context.get(), PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 0.0F);
  auto* area = plainroot_ui_text_area_create_v1(
      context.get(), "", 0, "", 0, 1024 * 1024, 3, 0.0F, nullptr, nullptr);
  if (!require(root != nullptr && area != nullptr,
               "creates async-analysis text area") ||
      !add(root, area) ||
      !require(plainroot_ui_context_set_root_v1(context.get(), root) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets async-analysis root") ||
      !require(plainroot_ui_context_set_text_analysis_wakeup_v1(
                   context.get(), wakeup, &wakeups) == PLAINROOT_UI_RESULT_OK,
               "sets worker wakeup before enabling analysis") ||
      !require(plainroot_ui_text_area_set_async_paragraph_analysis_v1(area, 1) ==
                   PLAINROOT_UI_RESULT_OK,
               "enables asynchronous paragraph analysis"))
    return 1;

  constexpr std::string_view first_word = "\xd7\xa9\xd7\x9c\xd7\x95\xd7\x9d";
  constexpr std::string_view second_word = "\xd7\xa2\xd7\x95\xd7\x9c\xd7\x9d";
  const auto first_paragraph = paragraph_with_word(first_word);
  const auto second_paragraph = paragraph_with_word(second_word);
  const auto first_status = set_v3(area, first_paragraph, first_word, 1);
  if (first_status != PLAINROOT_UI_RESULT_OK)
    std::cerr << "first summary result=" << static_cast<int>(first_status)
              << " paragraph-bytes=" << first_paragraph.size() << '\n';
  bool ok = require(first_status == PLAINROOT_UI_RESULT_OK,
                    "sets first complete paragraph revision") &&
            layout(context.get(), 0.0F, 0.0F, 480.0F, 120.0F) &&
            require(wait_for_wakeups(wakeups, 1),
                    "worker wakes the owner after paragraph analysis");
  if (!ok) return 1;

  ok = require(set_v3(area, second_paragraph, second_word, 2) ==
                   PLAINROOT_UI_RESULT_OK,
               "replaces paragraph with a new revision before dispatch") &&
       require(plainroot_ui_context_dispatch_text_analysis_v1(context.get()) ==
                   PLAINROOT_UI_RESULT_OK,
               "dispatch ignores the now-stale first revision") &&
       layout(context.get(), 0.0F, 0.0F, 480.0F, 120.0F) &&
       require(wait_for_wakeups(wakeups, 2),
               "worker completes analysis for the current revision") &&
       require(plainroot_ui_context_dispatch_text_analysis_v1(context.get()) ==
                   PLAINROOT_UI_RESULT_OK,
               "owner dispatches current paragraph analysis") &&
       layout(context.get(), 0.0F, 0.0F, 480.0F, 120.0F);

  auto* commands = plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr, "creates async-analysis output")) return 1;
  std::array<std::uint32_t, 4> async_glyphs{};
  ok = ok && require(collect_glyphs(context.get(), commands, &async_glyphs),
                     "emits current-revision glyphs after async dispatch") &&
       require(set_v2_reference(area, second_paragraph, second_word) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets synchronous complete-paragraph reference") &&
       layout(context.get(), 0.0F, 0.0F, 480.0F, 120.0F);
  std::array<std::uint32_t, 4> reference_glyphs{};
  ok = ok && require(collect_glyphs(context.get(), commands, &reference_glyphs),
                     "emits synchronous reference glyphs");
  for (std::size_t index = 0; ok && index < async_glyphs.size(); ++index)
    ok = require(async_glyphs[index] == reference_glyphs[index],
                 "async glyphs match the current complete-paragraph result");
  plainroot_render_command_list_v2_destroy(commands);
  return ok ? 0 : 1;
}
