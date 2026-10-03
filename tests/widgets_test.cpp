#include "test_support.hpp"

#include <cmath>
#include <cstring>

using namespace ui_test;

namespace {

struct CallbackState {
  int button_activations = 0;
  int value_changes = 0;
};

void button_activated(void* data, lattice_ui_widget*) {
  ++static_cast<CallbackState*>(data)->button_activations;
}

void value_changed(void* data, lattice_ui_widget*) {
  ++static_cast<CallbackState*>(data)->value_changes;
}

bool click(lattice_ui_context* context, lattice_ui_widget* widget) {
  const auto rect = bounds(widget);
  if (!require(rect.width >= 0 && rect.width > 0 && rect.height > 0,
               "interactive widget has laid-out bounds")) return false;
  auto down = event(LATTICE_UI_EVENT_POINTER_DOWN,
                    rect.x + rect.width / 2, rect.y + rect.height / 2);
  auto up = event(LATTICE_UI_EVENT_POINTER_UP,
                  rect.x + rect.width / 2, rect.y + rect.height / 2);
  return require(lattice_ui_context_handle_event_v1(context, &down) ==
                     LATTICE_UI_RESULT_OK &&
                     lattice_ui_context_handle_event_v1(context, &up) ==
                     LATTICE_UI_RESULT_OK,
                 "pointer click is handled");
}

bool check_role(lattice_ui_widget* widget, uint32_t expected_role,
               const char* expected_name = nullptr) {
  lattice_ui_accessibility_info_v1 info{};
  info.struct_size = sizeof(info);
  if (!require(lattice_ui_widget_accessibility_v1(widget, &info) ==
                   LATTICE_UI_RESULT_OK && info.role == expected_role,
               "widget exposes the expected accessibility role")) return false;
  if (expected_name == nullptr) return true;
  return require(info.name_utf8 != nullptr &&
                     std::string(info.name_utf8, info.name_length) == expected_name,
                 "widget exposes its accessible name");
}

}  // namespace

int main() {
  Context context;
  if (!require(static_cast<bool>(context), "UI context creation")) return 1;
  auto* ui = context.get();
  CallbackState callbacks;
  auto* root = lattice_ui_box_create_v1(ui, LATTICE_UI_AXIS_VERTICAL, 5, 0);
  auto* button = lattice_ui_button_create_v1(
      ui, "Apply", 5, 0, button_activated, &callbacks);
  auto* text_field = lattice_ui_text_field_create_v1(
      ui, "seed", 4, "Name", 4, 32, 0, value_changed, &callbacks);
  auto* text_area = lattice_ui_text_area_create_v1(
      ui, "line one\nline two\nline three\nline four",
      static_cast<uint32_t>(std::strlen("line one\nline two\nline three\nline four")),
      "Notes", 5, 512, 2, 0, value_changed, &callbacks);
  auto* checkbox = lattice_ui_checkbox_create_v1(
      ui, "Enable", 6, 0, 0, value_changed, &callbacks);
  auto* toggle = lattice_ui_switch_create_v1(
      ui, "Visible", 7, 1, 0, value_changed, &callbacks);
  auto* radio = lattice_ui_radio_group_create_v1(ui, 3, 0, value_changed,
                                                  &callbacks);
  auto* radio_one = lattice_ui_radio_button_create_v1(ui, "First", 5, 11, 0);
  auto* radio_two = lattice_ui_radio_button_create_v1(ui, "Second", 6, 12, 0);
  auto* list = lattice_ui_list_box_create_v1(ui, 3, 0, value_changed,
                                              &callbacks);
  auto* option_one = lattice_ui_list_box_option_create_v1(ui, "Alpha", 5, 1, 0);
  auto* option_two = lattice_ui_list_box_option_create_v1(ui, "Beta", 4, 2, 0);
  auto* slider = lattice_ui_slider_create_v1(
      ui, "Volume", 6, 0, 10, 2, 4, 0, value_changed, &callbacks);
  auto* stepper = lattice_ui_number_stepper_create_v1(
      ui, "Count", 5, 0, 20, 1, 3, 0, value_changed, &callbacks);
  auto* search = lattice_ui_search_field_create_v1(
      ui, "", 0, "Search", 6, 64, 0, value_changed, &callbacks);
  auto* password = lattice_ui_password_field_create_v1(
      ui, "hidden", 6, "Password", 8, 64, 0, value_changed, &callbacks);
  auto* form = lattice_ui_form_field_create_v1(
      ui, "Email", 5, "For account notices", 19, 2, 0);
  auto* form_input = lattice_ui_text_field_create_v1(
      ui, "a@example.test",
      static_cast<uint32_t>(std::strlen("a@example.test")), "", 0, 128, 0,
      nullptr, nullptr);
  auto* image = lattice_ui_image_create_v1(
      ui, 0, 64, 48, 48, 32, LATTICE_UI_IMAGE_FIT_CONTAIN,
      "Preview", 7, 0);

  if (!require(root && button && text_field && text_area && checkbox && toggle &&
                   radio && radio_one && radio_two && list && option_one &&
                   option_two && slider && stepper && search && password &&
                   form && form_input && image,
               "constructs the public controls")) return 1;
  if (!add(radio, radio_one) || !add(radio, radio_two) ||
      !add(list, option_one) || !add(list, option_two) ||
      !add(form, form_input) || !add(root, button) || !add(root, text_field) ||
      !add(root, text_area) || !add(root, checkbox) || !add(root, toggle) ||
      !add(root, radio) || !add(root, list) || !add(root, slider) ||
      !add(root, stepper) || !add(root, search) || !add(root, password) ||
      !add(root, form) || !add(root, image) ||
      lattice_ui_context_set_root_v1(ui, root) != LATTICE_UI_RESULT_OK ||
      !layout(ui, 0, 0, 420, 1800)) return 1;

  if (!check_role(button, LATTICE_UI_WIDGET_BUTTON, "Apply") ||
      !check_role(text_field, LATTICE_UI_WIDGET_TEXT_FIELD, "seed") ||
      !check_role(text_area, LATTICE_UI_WIDGET_TEXT_AREA) ||
      !check_role(checkbox, LATTICE_UI_WIDGET_CHECKBOX, "Enable") ||
      !check_role(toggle, LATTICE_UI_WIDGET_SWITCH, "Visible") ||
      !check_role(radio, LATTICE_UI_WIDGET_RADIO_GROUP) ||
      !check_role(list, LATTICE_UI_WIDGET_LIST_BOX) ||
      !check_role(slider, LATTICE_UI_WIDGET_SLIDER, "Volume") ||
      !check_role(stepper, LATTICE_UI_WIDGET_NUMBER_STEPPER, "Count") ||
      !check_role(search, LATTICE_UI_WIDGET_TEXT_FIELD) ||
      !check_role(password, LATTICE_UI_WIDGET_TEXT_FIELD) ||
      !check_role(image, LATTICE_UI_WIDGET_IMAGE, "Preview") ||
      !check_role(form_input, LATTICE_UI_WIDGET_TEXT_FIELD, "Email")) return 1;

  uint32_t checked = 99;
  if (!require(lattice_ui_checkbox_get_checked_v1(checkbox, &checked) ==
                   LATTICE_UI_RESULT_OK && checked == 0,
               "checkbox initial value") ||
      lattice_ui_checkbox_set_checked_v1(checkbox, 1) != LATTICE_UI_RESULT_OK ||
      !require(lattice_ui_checkbox_get_checked_v1(checkbox, &checked) ==
                   LATTICE_UI_RESULT_OK && checked == 1,
               "checkbox value can be changed") ||
      lattice_ui_switch_get_checked_v1(toggle, &checked) !=
          LATTICE_UI_RESULT_OK ||
      !require(checked == 1, "switch initial value") ||
      lattice_ui_switch_set_checked_v1(toggle, 0) != LATTICE_UI_RESULT_OK ||
      lattice_ui_switch_get_checked_v1(toggle, &checked) !=
          LATTICE_UI_RESULT_OK ||
      !require(checked == 0, "switch value can be changed")) return 1;

  int32_t selected = 0;
  uint32_t has_selected = 0;
  if (lattice_ui_radio_group_set_value_v1(radio, 12) != LATTICE_UI_RESULT_OK ||
      lattice_ui_radio_group_get_value_v1(radio, &selected, &has_selected) !=
          LATTICE_UI_RESULT_OK ||
      !require(has_selected == 1 && selected == 12,
               "radio group selects an attached option") ||
      lattice_ui_list_box_set_value_v1(list, 2) != LATTICE_UI_RESULT_OK ||
      lattice_ui_list_box_get_value_v1(list, &selected, &has_selected) !=
          LATTICE_UI_RESULT_OK ||
      !require(has_selected == 1 && selected == 2,
               "list box selects an attached option")) return 1;

  double number = 0;
  if (lattice_ui_slider_set_value_v1(slider, 7.1) != LATTICE_UI_RESULT_OK ||
      lattice_ui_slider_get_value_v1(slider, &number) != LATTICE_UI_RESULT_OK ||
      !require(std::abs(number - 8.0) < 0.001,
               "slider clamps and snaps to step") ||
      lattice_ui_slider_set_value_v1(slider, 50) != LATTICE_UI_RESULT_OK ||
      lattice_ui_slider_get_value_v1(slider, &number) != LATTICE_UI_RESULT_OK ||
      !require(std::abs(number - 10.0) < 0.001, "slider clamps maximum") ||
      lattice_ui_number_stepper_set_value_v1(stepper, 5) !=
          LATTICE_UI_RESULT_OK ||
      lattice_ui_number_stepper_get_value_v1(stepper, &number) !=
          LATTICE_UI_RESULT_OK ||
      !require(std::abs(number - 5.0) < 0.001,
               "numeric stepper reads and writes its value")) return 1;

  if (lattice_ui_form_field_set_error_v1(form, "Required", 8) !=
          LATTICE_UI_RESULT_OK ||
      !require(check_role(form_input, LATTICE_UI_WIDGET_TEXT_FIELD, "Email"),
               "form error does not lose field labeling") ||
      lattice_ui_form_field_set_error_v1(form, "", 0) != LATTICE_UI_RESULT_OK ||
      lattice_ui_image_set_resource_v1(image, 42, 64, 64) !=
          LATTICE_UI_RESULT_OK ||
      !layout(ui, 0, 0, 420, 1800)) return 1;
  lattice_ui_accessibility_info_v1 field_info{};
  field_info.struct_size = sizeof(field_info);
  if (!require(lattice_ui_widget_accessibility_v1(form_input, &field_info) ==
                   LATTICE_UI_RESULT_OK,
               "form field accessibility can be queried") ||
      !require((field_info.state & LATTICE_UI_WIDGET_STATE_INVALID) == 0,
               "clearing a form error clears the invalid state")) return 1;

  if (!click(ui, button) || callbacks.button_activations != 1) return 1;
  auto activate = event(LATTICE_UI_EVENT_KEY_DOWN, 0, 0, LATTICE_UI_KEY_ENTER);
  if (lattice_ui_context_handle_event_v1(ui, &activate) !=
          LATTICE_UI_RESULT_OK ||
      !require(callbacks.button_activations == 2,
               "focused button activates from the keyboard") ||
      !require(click(ui, checkbox), "checkbox accepts pointer activation"))
    return 1;
  if (!require(lattice_ui_checkbox_get_checked_v1(checkbox, &checked) ==
                   LATTICE_UI_RESULT_OK && checked == 0,
               "checkbox toggles through pointer activation")) return 1;

  if (!layout(ui, 0, 0, 420, 1800)) return 1;
  const auto field_bounds = bounds(text_field);
  auto down = event(LATTICE_UI_EVENT_POINTER_DOWN,
                    field_bounds.x + field_bounds.width / 2,
                    field_bounds.y + field_bounds.height / 2);
  auto up = event(LATTICE_UI_EVENT_POINTER_UP, down.x, down.y);
  if (!require(lattice_ui_context_handle_event_v1(ui, &down) ==
                   LATTICE_UI_RESULT_OK &&
                   lattice_ui_context_handle_event_v1(ui, &up) ==
                   LATTICE_UI_RESULT_OK,
               "text field receives focus") ||
      lattice_ui_context_insert_text_v1(ui, "!", 1) != LATTICE_UI_RESULT_OK)
    return 1;
  const char* text = nullptr;
  uint32_t text_length = 0;
  if (lattice_ui_text_field_get_text_v1(text_field, &text, &text_length) !=
          LATTICE_UI_RESULT_OK ||
      !require(std::string(text, text_length) == "seed!",
               "focused text field accepts inserted text") ||
      !require(callbacks.value_changes > 0,
               "value changes notify the caller") ||
      !layout(ui, 0, 0, 420, 1800)) return 1;

  const auto area_bounds = bounds(text_area);
  down = event(LATTICE_UI_EVENT_POINTER_DOWN,
               area_bounds.x + area_bounds.width / 2,
               area_bounds.y + area_bounds.height / 2);
  up = event(LATTICE_UI_EVENT_POINTER_UP, down.x, down.y);
  if (!require(lattice_ui_context_handle_event_v1(ui, &down) ==
                   LATTICE_UI_RESULT_OK &&
                   lattice_ui_context_handle_event_v1(ui, &up) ==
                   LATTICE_UI_RESULT_OK,
               "textarea receives focus") ||
      !require(lattice_ui_context_insert_text_v1(ui, "\nnew line", 9) ==
                   LATTICE_UI_RESULT_OK,
               "textarea accepts inserted text") ||
      !require(lattice_ui_text_field_get_text_v1(text_area, &text, &text_length) ==
                   LATTICE_UI_RESULT_OK,
               "textarea value can be read") ||
      !require(std::string(text, text_length).ends_with("\nnew line"),
               "multiline editor accepts newline text") ||
      !layout(ui, 0, 0, 420, 1800)) return 1;

  auto* commands = lattice_render_command_list_v2_create();
  if (!require(commands != nullptr, "render command list creation") ||
      lattice_ui_context_emit_v1(ui, commands) != LATTICE_UI_RESULT_OK ||
      !require(lattice_render_command_list_v2_count(commands) > 0,
               "controls emit render commands")) {
    lattice_render_command_list_v2_destroy(commands);
    return 1;
  }
  bool emitted_image = false;
  const size_t command_count = lattice_render_command_list_v2_count(commands);
  for (size_t index = 0; index < command_count; ++index) {
    lattice_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (lattice_render_command_list_v2_get(commands, index, &command) == 1 &&
        command.base.type == LATTICE_RENDER_COMMAND_IMAGE &&
        command.image_id == 42)
      emitted_image = true;
  }
  if (!require(emitted_image, "image widget emits its runtime resource")) {
    lattice_render_command_list_v2_destroy(commands);
    return 1;
  }
  lattice_render_command_list_v2_destroy(commands);

  auto* scroll = lattice_ui_scroll_area_create_v1(ui, 180, 80, 0);
  auto* content = lattice_ui_box_create_v1(ui, LATTICE_UI_AXIS_VERTICAL, 4, 0);
  if (!require(scroll != nullptr && content != nullptr,
               "creates a scroll area and content") || !add(scroll, content))
    return 1;
  for (int index = 0; index < 8; ++index) {
    const std::string label = "Scrollable row " + std::to_string(index);
    auto* row = lattice_ui_label_create_v1(
        ui, label.data(), static_cast<uint32_t>(label.size()),
        LATTICE_UI_COLOR_TEXT_PRIMARY, 0);
    if (!add(content, row)) return 1;
  }
  if (!require(lattice_ui_context_set_root_v1(ui, scroll) ==
                   LATTICE_UI_RESULT_OK,
               "scroll area can become root") ||
      !layout(ui, 0, 0, 180, 80) ||
      !require(lattice_ui_scroll_area_set_offset_v1(scroll, 0, 25) ==
                   LATTICE_UI_RESULT_OK,
               "scroll offset can be set")) return 1;
  float scroll_x = 0;
  float scroll_y = 0;
  if (!require(lattice_ui_scroll_area_get_offset_v1(scroll, &scroll_x, &scroll_y) ==
                   LATTICE_UI_RESULT_OK,
               "scroll offset can be read") ||
      !require(near(scroll_x, 0) && near(scroll_y, 25),
               "scroll area stores a bounded offset") ||
      !layout(ui, 0, 0, 180, 80) ||
      !require(lattice_ui_context_handle_scroll_v1(ui, 90, 40, 0, 25) ==
                   LATTICE_UI_RESULT_OK,
               "wheel event reaches scroll area") ||
      !require(lattice_ui_scroll_area_get_offset_v1(scroll, &scroll_x, &scroll_y) ==
                   LATTICE_UI_RESULT_OK,
               "wheel-adjusted offset can be read") ||
      !require(scroll_y > 25, "pointer wheel input scrolls the content"))
    return 1;

  std::cout << "UI widget and control tests passed\n";
  return 0;
}
