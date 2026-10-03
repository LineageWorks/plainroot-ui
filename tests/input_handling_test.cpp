#include "test_support.hpp"

using namespace ui_test;

int main() {
  Context context;
  if (!require(static_cast<bool>(context), "UI context creation")) return 1;
  auto* ui = context.get();
  auto* root = lattice_ui_box_create_v1(ui, LATTICE_UI_AXIS_VERTICAL, 4, 0);
  auto* field = lattice_ui_text_field_create_v1(
      ui, "seed", 4, "Name", 4, 32, 0, nullptr, nullptr);
  if (!require(root != nullptr && field != nullptr,
               "creates a text field and root") ||
      !add(root, field) || lattice_ui_context_set_root_v1(ui, root) !=
          LATTICE_UI_RESULT_OK || !layout(ui, 0, 0, 240, 80)) return 1;

  const auto rect = bounds(field);
  auto pointer = event(LATTICE_UI_EVENT_POINTER_DOWN,
                       rect.x + rect.width / 2, rect.y + rect.height / 2);
  if (!require(lattice_ui_context_handle_event_v1(ui, &pointer) ==
                   LATTICE_UI_RESULT_OK,
               "pointer focuses the text field")) return 1;

  auto send_key = [ui](uint32_t key, uint32_t modifiers, uint8_t expected) {
    auto key_event = event(LATTICE_UI_EVENT_KEY_DOWN, 0, 0, key);
    key_event.modifiers = modifiers;
    uint8_t handled = 99;
    return require(lattice_ui_context_handle_event_v2(
                       ui, &key_event, &handled) == LATTICE_UI_RESULT_OK &&
                       handled == expected,
                   expected ? "UI reports a consumed key"
                            : "UI reports an unhandled key");
  };

  if (!send_key(LATTICE_UI_KEY_SELECT_ALL, LATTICE_UI_MODIFIER_CONTROL, 1) ||
      !send_key(LATTICE_UI_KEY_PASTE, LATTICE_UI_MODIFIER_CONTROL, 1) ||
      !send_key(LATTICE_UI_KEY_CHARACTER_BASE_V1 + 'x',
                LATTICE_UI_MODIFIER_CONTROL, 0)) return 1;

  uint8_t has_modal = 99;
  if (!require(lattice_ui_context_has_modal_v1(ui, &has_modal) ==
                   LATTICE_UI_RESULT_OK && has_modal == 0,
               "reports no modal when the context has none")) return 1;
  return 0;
}
