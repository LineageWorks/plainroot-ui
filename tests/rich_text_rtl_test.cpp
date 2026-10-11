#include "test_support.hpp"

#include <plainroot/ui/content.h>

#include <cstring>

using namespace ui_test;

namespace {

bool test_rtl_text(const char* language, const char* sample,
                   const char* expected_selection) {
  Context context(PLAINROOT_UI_TEXT_RTL, language);
  if (!require(static_cast<bool>(context), "RTL UI context creation"))
    return false;
  auto* ui = context.get();
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* text = plainroot_ui_rich_text_create_v1(ui, 180, 0);
  if (!require(root != nullptr && text != nullptr,
               "creates an RTL rich text widget"))
    return false;
  const size_t sample_length = std::strlen(sample);
  if (
      plainroot_ui_rich_text_append_v1(
          text, sample, sample_length, PLAINROOT_UI_COLOR_TEXT_PRIMARY,
          0, nullptr, 0, nullptr, nullptr) != PLAINROOT_UI_RESULT_OK ||
      !add(root, text) || plainroot_ui_context_set_root_v1(ui, root) !=
          PLAINROOT_UI_RESULT_OK || !layout(ui, 0, 0, 220, 80))
    return false;

  const auto rect = bounds(text);
  auto down = event(PLAINROOT_UI_EVENT_POINTER_DOWN,
                    rect.x + rect.width - 1.0F,
                    rect.y + rect.height / 2.0F);
  if (!require(plainroot_ui_context_handle_event_v1(ui, &down) ==
                   PLAINROOT_UI_RESULT_OK,
               "places the RTL cursor at the visual right edge"))
    return 1;

  auto move = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_LEFT);
  move.modifiers = PLAINROOT_UI_MODIFIER_SHIFT;
  if (!require(plainroot_ui_context_handle_event_v1(ui, &move) ==
                   PLAINROOT_UI_RESULT_OK,
               "moves the RTL cursor left while extending selection"))
    return false;

  std::vector<char> selection(sample_length + 1);
  size_t required = 0;
  if (!require(plainroot_ui_rich_text_get_selection_v1(
                   text, selection.data(), selection.size(), &required) ==
                   PLAINROOT_UI_RESULT_OK &&
                   std::string(selection.data(), required) == expected_selection,
               "visual left selects the first logical character"))
    return false;

  auto* commands = plainroot_render_command_list_v2_create();
  const bool selection_layout_ok = layout(ui, 0, 0, 220, 80);
  const auto emit_result = commands == nullptr || !selection_layout_ok
      ? PLAINROOT_UI_RESULT_OUT_OF_MEMORY
      : plainroot_ui_context_emit_v1(ui, commands);
  if (!require(emit_result == PLAINROOT_UI_RESULT_OK,
               "emits the RTL text selection")) {
    std::cerr << "emit result: " << emit_result << '\n';
    plainroot_render_command_list_v2_destroy(commands);
    return false;
  }
  bool selection_at_visual_right = false;
  const size_t command_count =
      plainroot_render_command_list_v2_count(commands);
  for (size_t index = 0; index < command_count; ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, index, &command) &&
        command.base.type == PLAINROOT_RENDER_COMMAND_RECTANGLE &&
        command.base.x + command.base.width > rect.x + rect.width - 20.0F)
      selection_at_visual_right = true;
  }
  plainroot_render_command_list_v2_destroy(commands);
  if (!require(selection_at_visual_right,
               "highlights the selected RTL character at the visual right"))
    return false;
  return true;
}

}  // namespace

int main() {
  const bool arabic =
      test_rtl_text("ar-EG", "ابج", "ا");
  const bool hebrew =
      test_rtl_text("he-IL", "אבג", "א");
  return arabic && hebrew ? 0 : 1;
}
