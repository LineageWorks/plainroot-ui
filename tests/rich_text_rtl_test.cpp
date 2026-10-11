#include "test_support.hpp"

#include <lattice/ui/content.h>

#include <cstring>

using namespace ui_test;

namespace {

bool test_rtl_text(const char* language, const char* sample,
                   const char* expected_selection) {
  Context context(LATTICE_UI_TEXT_RTL, language);
  if (!require(static_cast<bool>(context), "RTL UI context creation"))
    return false;
  auto* ui = context.get();
  auto* root = lattice_ui_box_create_v1(ui, LATTICE_UI_AXIS_VERTICAL, 0, 0);
  auto* text = lattice_ui_rich_text_create_v1(ui, 180, 0);
  if (!require(root != nullptr && text != nullptr,
               "creates an RTL rich text widget"))
    return false;
  const size_t sample_length = std::strlen(sample);
  if (
      lattice_ui_rich_text_append_v1(
          text, sample, sample_length, LATTICE_UI_COLOR_TEXT_PRIMARY,
          0, nullptr, 0, nullptr, nullptr) != LATTICE_UI_RESULT_OK ||
      !add(root, text) || lattice_ui_context_set_root_v1(ui, root) !=
          LATTICE_UI_RESULT_OK || !layout(ui, 0, 0, 220, 80))
    return false;

  const auto rect = bounds(text);
  auto down = event(LATTICE_UI_EVENT_POINTER_DOWN,
                    rect.x + rect.width - 1.0F,
                    rect.y + rect.height / 2.0F);
  if (!require(lattice_ui_context_handle_event_v1(ui, &down) ==
                   LATTICE_UI_RESULT_OK,
               "places the RTL cursor at the visual right edge"))
    return 1;

  auto move = event(LATTICE_UI_EVENT_KEY_DOWN, 0, 0, LATTICE_UI_KEY_LEFT);
  move.modifiers = LATTICE_UI_MODIFIER_SHIFT;
  if (!require(lattice_ui_context_handle_event_v1(ui, &move) ==
                   LATTICE_UI_RESULT_OK,
               "moves the RTL cursor left while extending selection"))
    return false;

  std::vector<char> selection(sample_length + 1);
  size_t required = 0;
  if (!require(lattice_ui_rich_text_get_selection_v1(
                   text, selection.data(), selection.size(), &required) ==
                   LATTICE_UI_RESULT_OK &&
                   std::string(selection.data(), required) == expected_selection,
               "visual left selects the first logical character"))
    return false;

  auto* commands = lattice_render_command_list_v2_create();
  const bool selection_layout_ok = layout(ui, 0, 0, 220, 80);
  const auto emit_result = commands == nullptr || !selection_layout_ok
      ? LATTICE_UI_RESULT_OUT_OF_MEMORY
      : lattice_ui_context_emit_v1(ui, commands);
  if (!require(emit_result == LATTICE_UI_RESULT_OK,
               "emits the RTL text selection")) {
    std::cerr << "emit result: " << emit_result << '\n';
    lattice_render_command_list_v2_destroy(commands);
    return false;
  }
  bool selection_at_visual_right = false;
  const size_t command_count =
      lattice_render_command_list_v2_count(commands);
  for (size_t index = 0; index < command_count; ++index) {
    lattice_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (lattice_render_command_list_v2_get(commands, index, &command) &&
        command.base.type == LATTICE_RENDER_COMMAND_RECTANGLE &&
        command.base.x + command.base.width > rect.x + rect.width - 20.0F)
      selection_at_visual_right = true;
  }
  lattice_render_command_list_v2_destroy(commands);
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
