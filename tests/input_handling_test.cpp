#include "test_support.hpp"
#include <plainroot/ui/text_input.h>

#include <memory>
#include <string>
#include <vector>

using namespace ui_test;

namespace {
void activated(void* user_data, plainroot_ui_widget*) {
  ++*static_cast<uint32_t*>(user_data);
}

plainroot_ui_result_v1 consume_without_default(
    void*, plainroot_ui_widget*, const plainroot_ui_event_v1*,
    uint8_t* handled) {
  if (handled != nullptr)
    *handled = PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 consume_and_defer_redraw(
    void*, plainroot_ui_widget*, const plainroot_ui_event_v1*,
    uint8_t* handled) {
  if (handled != nullptr)
    *handled = PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT_NO_REDRAW;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 pass_through_and_defer_redraw(
    void*, plainroot_ui_widget*, const plainroot_ui_event_v1* event,
    uint8_t* handled) {
  if (handled != nullptr && event != nullptr &&
      event->type == PLAINROOT_UI_EVENT_POINTER_DOWN)
    *handled = PLAINROOT_UI_EVENT_UNHANDLED_NO_REDRAW;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 update_slider_and_defer_redraw(
    void*, plainroot_ui_widget* slider, const plainroot_ui_event_v1* event,
    uint8_t* handled) {
  if (handled != nullptr)
    *handled = PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT_NO_REDRAW;
  if (slider == nullptr || event == nullptr || handled == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (event->type == PLAINROOT_UI_EVENT_POINTER_DOWN)
    return plainroot_ui_slider_set_value_v1(slider, 0.75);
  return PLAINROOT_UI_RESULT_OK;
}

bool has_button_state_layer(plainroot_ui_context* context,
                            plainroot_ui_widget* button, float opacity) {
  const auto rect = bounds(button);
  auto* commands = plainroot_render_command_list_v2_create();
  if (commands == nullptr) return false;
  const bool emitted = plainroot_ui_context_emit_v1(context, commands) ==
      PLAINROOT_UI_RESULT_OK;
  bool found = false;
  for (size_t index = 0; emitted &&
       index < plainroot_render_command_list_v2_count(commands); ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, index, &command) != 1 ||
        command.base.type != PLAINROOT_RENDER_COMMAND_RECTANGLE ||
        !near(command.base.color[3], opacity) ||
        command.base.x < rect.x || command.base.y < rect.y ||
        command.base.x + command.base.width > rect.x + rect.width ||
        command.base.y + command.base.height > rect.y + rect.height ||
        command.base.width <= 1.0F || command.base.height <= 1.0F)
      continue;
    found = true;
    break;
  }
  plainroot_render_command_list_v2_destroy(commands);
  return found;
}

bool has_button_full_fill_or_focus_ring(plainroot_ui_context* context,
                                       plainroot_ui_widget* button,
                                       bool focus_ring) {
  const auto rect = bounds(button);
  auto* commands = plainroot_render_command_list_v2_create();
  if (commands == nullptr) return false;
  const bool emitted = plainroot_ui_context_emit_v1(context, commands) ==
      PLAINROOT_UI_RESULT_OK;
  bool found = false;
  for (size_t index = 0; emitted &&
       index < plainroot_render_command_list_v2_count(commands); ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, index, &command) != 1 ||
        command.base.type != PLAINROOT_RENDER_COMMAND_RECTANGLE ||
        command.base.color[3] < 0.99F)
      continue;
    const bool full_fill = near(command.base.x, rect.x) &&
        near(command.base.y, rect.y) && near(command.base.width, rect.width) &&
        near(command.base.height, rect.height);
    const bool top_focus_ring = command.base.x >= rect.x &&
        near(command.base.y, rect.y) &&
        command.base.x + command.base.width <= rect.x + rect.width &&
        command.base.width > 1.0F && command.base.width < rect.width &&
        command.base.height > 0.5F && command.base.height < rect.height * 0.5F;
    if ((focus_ring && top_focus_ring) || (!focus_ring && full_fill)) {
      found = true;
      break;
    }
  }
  plainroot_render_command_list_v2_destroy(commands);
  return found;
}

bool has_inset_button_face(plainroot_ui_context* context, plainroot_ui_widget* button,
                          const plainroot_ui_theme_v3& theme, float gap) {
  const auto rect = bounds(button);
  const auto inset = std::max(2.0F, theme.base.base.focus_width) + gap;
  auto* commands = plainroot_render_command_list_v2_create();
  if (!commands) return false;
  bool found = false;
  if (plainroot_ui_context_emit_v1(context, commands) == PLAINROOT_UI_RESULT_OK)
    for (size_t i = 0; i < plainroot_render_command_list_v2_count(commands); ++i) {
      plainroot_render_command_v2 command{};
      command.struct_size = sizeof(command);
      if (plainroot_render_command_list_v2_get(commands, i, &command) &&
          command.base.type == PLAINROOT_RENDER_COMMAND_RECTANGLE &&
          near(command.base.x, rect.x + inset) && near(command.base.y, rect.y + inset) &&
          near(command.base.width, rect.width - 2 * inset) &&
          near(command.base.height, rect.height - 2 * inset) &&
          near(command.base.color[0], theme.colors[PLAINROOT_UI_COLOR_PRIMARY_V3][0])) {
        found = true;
        break;
      }
    }
  plainroot_render_command_list_v2_destroy(commands);
  return found;
}

bool has_button_focus_color(plainroot_ui_context* context,
                            plainroot_ui_widget* button,
                            const float expected[4]) {
  const auto rect = bounds(button);
  auto* commands = plainroot_render_command_list_v2_create();
  if (commands == nullptr) return false;
  const bool emitted = plainroot_ui_context_emit_v1(context, commands) ==
      PLAINROOT_UI_RESULT_OK;
  bool found = false;
  for (size_t index = 0; emitted &&
       index < plainroot_render_command_list_v2_count(commands); ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, index, &command) != 1 ||
        command.base.type != PLAINROOT_RENDER_COMMAND_RECTANGLE ||
        command.base.x < rect.x || !near(command.base.y, rect.y) ||
        command.base.x + command.base.width > rect.x + rect.width ||
        command.base.width <= 1.0F || command.base.width >= rect.width ||
        command.base.height <= 0.5F || command.base.height >= rect.height * 0.5F)
      continue;
    found = true;
    for (size_t channel = 0; channel < 4; ++channel)
      found = found && near(command.base.color[channel], expected[channel]);
    if (found) break;
  }
  plainroot_render_command_list_v2_destroy(commands);
  return found;
}
bool check_text_field_overflow(bool rtl, bool password) {
  Context context(rtl ? PLAINROOT_UI_TEXT_RTL : PLAINROOT_UI_TEXT_LTR);
  if (!context) return false;
  auto* ui = context.get();
  const std::string word = rtl ? "עברית" : "éditions";
  std::string text;
  for (int i = 0; i < 16; ++i) text += word;
  const auto create = password ? plainroot_ui_password_field_create_v1
                               : plainroot_ui_text_field_create_v1;
  auto* field = create(ui, text.data(), text.size(), nullptr, 0, 0, 1, nullptr, nullptr);
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  if (!add(root, field) || plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 5, 5, 120, 60) ||
      plainroot_ui_widget_accessibility_perform_action_v1(
          field, PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS) != PLAINROOT_UI_RESULT_OK)
    return false;
  const auto rect = bounds(field);
  auto check_paint = [&](float* origin, plainroot_ui_text_input_state_v1* state) {
    const std::unique_ptr<plainroot_render_command_list_v2,
        decltype(&plainroot_render_command_list_v2_destroy)>
        commands(plainroot_render_command_list_v2_create(), plainroot_render_command_list_v2_destroy);
    if (!commands || !layout(ui, 5, 5, 120, 60) ||
        plainroot_ui_context_emit_v1(ui, commands.get()) != PLAINROOT_UI_RESULT_OK)
      return false;
    bool found = false;
    for (size_t i = 0; i < plainroot_render_command_list_v2_count(commands.get()); ++i) {
      plainroot_render_command_v2 command{};
      command.struct_size = sizeof(command);
      if (!plainroot_render_command_list_v2_get(commands.get(), i, &command))
        return false;
      if (command.base.type != PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT) continue;
      if (!require(command.base.clip_x >= rect.x && command.base.clip_width > 0 &&
                   command.base.clip_x + command.base.clip_width <= rect.x + rect.width,
                   "text runs and preedit stay inside the text field"))
        return false;
      if (!found) *origin = command.base.x;
      found = true;
    }
    state->struct_size = sizeof(*state);
    return found && plainroot_ui_context_get_text_input_v1(ui, state) == PLAINROOT_UI_RESULT_OK &&
        require(state->caret.x > rect.x &&
                state->caret.x + state->caret.width < rect.x + rect.width,
                "candidate geometry follows the visible caret");
  };
  auto press = [&](uint32_t key) {
    auto down = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, key);
    return plainroot_ui_context_handle_event_v1(ui, &down) == PLAINROOT_UI_RESULT_OK;
  };
  plainroot_ui_text_input_state_v1 state{};
  float start = 0;
  float end = 0;
  if (!press(PLAINROOT_UI_KEY_HOME) || !check_paint(&start, &state) ||
      !require(password ? !state.has_surrounding : state.cursor == 0,
               "Home reaches the start and passwords hide surrounding text") ||
      !press(PLAINROOT_UI_KEY_END) || !check_paint(&end, &state) ||
      !require(rtl ? end > start + 100 : end < start - 100,
               "End scrolls an overflowing field toward the caret"))
    return false;

  const auto click = event(PLAINROOT_UI_EVENT_POINTER_DOWN,
                           state.caret.x + state.caret.width / 2, state.caret.y + 5);
  const auto release = event(PLAINROOT_UI_EVENT_POINTER_UP, click.x, click.y);
  if (plainroot_ui_context_handle_event_v1(ui, &click) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_handle_event_v1(ui, &release) != PLAINROOT_UI_RESULT_OK ||
      !check_paint(&end, &state) ||
      !require(password || state.cursor == text.size(), "pointer hit testing uses the displayed origin"))
    return false;

  plainroot_ui_text_edit_v1 edit{};
  edit.struct_size = sizeof(edit);
  edit.field_id = state.field_id;
  edit.preedit = text.c_str();
  edit.cursor_begin = edit.cursor_end = static_cast<int32_t>(text.size());
  const char* value = nullptr;
  uint32_t bytes = 0;
  return plainroot_ui_context_apply_text_edit_v1(ui, &edit) == PLAINROOT_UI_RESULT_OK &&
      check_paint(&end, &state) &&
      plainroot_ui_text_field_get_text_v1(field, &value, &bytes) == PLAINROOT_UI_RESULT_OK &&
      require(std::string_view(value, bytes) == text, "scrolling and preedit preserve the single-line value");
}

}

namespace {
struct PointerObservations {
  plainroot_ui_context *context{};
  plainroot_ui_widget *root{};
  std::vector<uint32_t> phases;
  uint32_t legacy_scroll = 0;
  uint32_t contextual_scroll = 0;
  bool accept_scroll = false;
  bool remove_on_update = false;
};

bool check_pointer_callbacks() {
  Context fixture;
  auto* ui = fixture.get();
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  auto* owner = plainroot_ui_button_create_v1(ui, "Interaction", 11, 0, nullptr, nullptr);
  auto* modal = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  if (!root || !owner || !modal || !add(root, owner) ||
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 240, 120))
    return require(false, "middle test fixture");
  PointerObservations observations{ui, root, {}};
  const auto legacy = [](void* data, plainroot_ui_widget*, float, float, uint8_t* handled) {
    ++static_cast<PointerObservations*>(data)->legacy_scroll;
    *handled = 1;
    return PLAINROOT_UI_RESULT_OK;
  };
  const auto scroll = [](void* data, plainroot_ui_widget*, const plainroot_ui_scroll_input_v1* e,
                         uint8_t* consumed) {
    auto& obs = *static_cast<PointerObservations*>(data);
    if (e->modifiers != PLAINROOT_UI_MODIFIER_CONTROL || e->delta_y != 5.0F)
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    ++obs.contextual_scroll;
    *consumed = obs.accept_scroll;
    return PLAINROOT_UI_RESULT_OK;
  };
  const auto middle = [](void* data, plainroot_ui_widget* target, uint32_t phase, float, float) {
    auto& obs = *static_cast<PointerObservations*>(data);
    obs.phases.push_back(phase);
    if (phase == PLAINROOT_UI_MIDDLE_UPDATE && obs.remove_on_update)
      plainroot_ui_widget_remove_child_v1(obs.root, target);
    if (phase == PLAINROOT_UI_MIDDLE_CANCEL) {
      // A terminal callback cannot re-begin or release its former interaction.
      plainroot_ui_context_handle_middle_v1(obs.context, PLAINROOT_UI_MIDDLE_BEGIN, 1, 1, nullptr);
      plainroot_ui_context_handle_middle_v1(obs.context, PLAINROOT_UI_MIDDLE_END, 1, 1, nullptr);
    }
  };
  if (!require(plainroot_ui_widget_set_input_callbacks_v1(owner, nullptr, nullptr, legacy,
                                                          &observations) == PLAINROOT_UI_RESULT_OK &&
               plainroot_ui_widget_set_pointer_callbacks_v1(owner, scroll, middle,
                                                            &observations) == PLAINROOT_UI_RESULT_OK,
               "register independent pointer and legacy callbacks"))
    return false;
  const auto rect = bounds(owner);
  const auto x = rect.x + rect.width / 2;
  const auto y = rect.y + rect.height / 2;
  const plainroot_ui_scroll_input_v1 axis{sizeof(axis), PLAINROOT_UI_MODIFIER_CONTROL, x, y, 0, 5};
  if (!require(plainroot_ui_context_handle_scroll_v1(ui, x, y, 0, 5) == PLAINROOT_UI_RESULT_OK &&
               observations.contextual_scroll == 0 && observations.legacy_scroll == 1 &&
               plainroot_ui_context_handle_scroll_v2(ui, &axis) == PLAINROOT_UI_RESULT_OK &&
               observations.contextual_scroll == 1 && observations.legacy_scroll == 2,
               "legacy API and opt-in decline use the original callback once"))
    return false;
  observations.accept_scroll = true;
  if (!require(plainroot_ui_context_handle_scroll_v2(ui, &axis) == PLAINROOT_UI_RESULT_OK &&
               observations.contextual_scroll == 2 && observations.legacy_scroll == 2,
               "consumed scroll does not reach old callbacks"))
    return false;

  const auto call = [&](uint32_t phase, float px, float py) {
    uint8_t delivered = 0;
    return plainroot_ui_context_handle_middle_v1(ui, phase, px, py, &delivered) ==
        PLAINROOT_UI_RESULT_OK && delivered;
  };
  if (!require(call(PLAINROOT_UI_MIDDLE_BEGIN, x, y) &&
               !call(PLAINROOT_UI_MIDDLE_BEGIN, x, y) &&
               call(PLAINROOT_UI_MIDDLE_UPDATE, 250, 130) &&
               call(PLAINROOT_UI_MIDDLE_END, 250, 130) &&
               !call(PLAINROOT_UI_MIDDLE_CANCEL, 0, 0) &&
               observations.phases == std::vector<uint32_t>{
                   PLAINROOT_UI_MIDDLE_BEGIN, PLAINROOT_UI_MIDDLE_UPDATE, PLAINROOT_UI_MIDDLE_END},
               "single middle owner persists outside and late loss cannot cancel a release"))
    return false;

  observations.phases.clear();
  plainroot_ui_modal_options_v1 options{};
  options.struct_size = sizeof(options);
  if (!require(call(PLAINROOT_UI_MIDDLE_BEGIN, x, y) &&
               plainroot_ui_context_show_modal_v1(ui, modal, &options, nullptr, nullptr) ==
                   PLAINROOT_UI_RESULT_OK &&
               observations.phases == std::vector<uint32_t>{PLAINROOT_UI_MIDDLE_BEGIN,
                                                            PLAINROOT_UI_MIDDLE_CANCEL} &&
               plainroot_ui_context_dismiss_modal_immediately_v1(ui) == PLAINROOT_UI_RESULT_OK &&
               !call(PLAINROOT_UI_MIDDLE_END, x, y) && layout(ui, 0, 0, 240, 120),
               "modal transition cancels synchronously once"))
    return false;

  observations.remove_on_update = true;
  observations.phases.clear();
  if (!require(call(PLAINROOT_UI_MIDDLE_BEGIN, x, y) &&
               call(PLAINROOT_UI_MIDDLE_UPDATE, 250, 130) &&
               !call(PLAINROOT_UI_MIDDLE_END, x, y) &&
               observations.phases == std::vector<uint32_t>{
                   PLAINROOT_UI_MIDDLE_BEGIN, PLAINROOT_UI_MIDDLE_UPDATE, PLAINROOT_UI_MIDDLE_CANCEL},
               "reentrant owner detach cancels exactly once"))
    return false;

  observations.remove_on_update = false;
  observations.phases.clear();
  if (!require(add(root, owner) && layout(ui, 0, 0, 240, 120) &&
               call(PLAINROOT_UI_MIDDLE_BEGIN, x, y) &&
               plainroot_ui_widget_destroy_subtree_v1(owner) == PLAINROOT_UI_RESULT_OK &&
               !call(PLAINROOT_UI_MIDDLE_END, x, y) &&
               observations.phases == std::vector<uint32_t>{PLAINROOT_UI_MIDDLE_BEGIN,
                                                            PLAINROOT_UI_MIDDLE_CANCEL},
               "owner destruction cancels before freeing the widget"))
    return false;
  owner = plainroot_ui_button_create_v1(ui, "Clear", 5, 0, nullptr, nullptr);
  observations.phases.clear();
  return require(owner && add(root, owner) &&
                 plainroot_ui_widget_set_pointer_callbacks_v1(owner, nullptr, middle, &observations) ==
                     PLAINROOT_UI_RESULT_OK &&
                 layout(ui, 0, 0, 240, 120) && call(PLAINROOT_UI_MIDDLE_BEGIN, x, y) &&
                 plainroot_ui_context_clear(ui) == PLAINROOT_UI_RESULT_OK &&
                 !call(PLAINROOT_UI_MIDDLE_END, x, y) &&
                 observations.phases == std::vector<uint32_t>{PLAINROOT_UI_MIDDLE_BEGIN,
                                                              PLAINROOT_UI_MIDDLE_CANCEL},
                 "context clear cancels before discarding widgets");
}
}

int main() {
  if (!check_pointer_callbacks()) return 1;
  if (!check_text_field_overflow(false, false) || !check_text_field_overflow(true, false) ||
      !check_text_field_overflow(false, true))
    return 1;
  Context context;
  if (!require(static_cast<bool>(context), "UI context creation")) return 1;
  auto* ui = context.get();
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 4, 0);
  uint32_t activation_count = 0;
  auto* button = plainroot_ui_button_create_v1(
      ui, "Action", 6, 0, activated, &activation_count);
  auto* field = plainroot_ui_text_field_create_v1(
      ui, "seed", 4, "Name", 4, 32, 0, nullptr, nullptr);
  if (!require(root != nullptr && button != nullptr && field != nullptr,
               "creates a button, text field, and root") ||
      !add(root, button) || !add(root, field) ||
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 240, 120)) return 1;

  const auto button_rect = bounds(button);
  const float button_x = button_rect.x + button_rect.width / 2.0F;
  const float button_y = button_rect.y + button_rect.height / 2.0F;
  auto pointer_move = event(PLAINROOT_UI_EVENT_POINTER_MOVE,
                            button_x, button_y);
  if (!require(plainroot_ui_context_handle_event_v1(ui, &pointer_move) ==
                   PLAINROOT_UI_RESULT_OK,
               "pointer motion reaches the button")) return 1;
  plainroot_ui_accessibility_info_v1 button_info{};
  button_info.struct_size = sizeof(button_info);
  if (!require(plainroot_ui_widget_accessibility_v1(button, &button_info) ==
                   PLAINROOT_UI_RESULT_OK &&
                   (button_info.state & PLAINROOT_UI_WIDGET_STATE_HOVERED) != 0,
               "pointer motion sets the button hover state")) return 1;

  pointer_move.x = 300.0F;
  pointer_move.y = 200.0F;
  if (!require(plainroot_ui_context_handle_event_v1(ui, &pointer_move) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_widget_accessibility_v1(button, &button_info) ==
                       PLAINROOT_UI_RESULT_OK &&
                   (button_info.state & PLAINROOT_UI_WIDGET_STATE_HOVERED) == 0,
               "pointer motion away clears the button hover state")) return 1;

  auto button_down = event(PLAINROOT_UI_EVENT_POINTER_DOWN, button_x, button_y);
  auto button_up = event(PLAINROOT_UI_EVENT_POINTER_UP, button_x, button_y);
  if (!require(plainroot_ui_context_handle_event_v1(ui, &button_down) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_widget_accessibility_v1(button, &button_info) ==
                       PLAINROOT_UI_RESULT_OK &&
                   (button_info.state & PLAINROOT_UI_WIDGET_STATE_PRESSED) != 0,
               "pointer down sets the button pressed state") ||
      !require(plainroot_ui_context_handle_event_v1(ui, &button_up) ==
                   PLAINROOT_UI_RESULT_OK && activation_count == 1 &&
                   plainroot_ui_widget_accessibility_v1(button, &button_info) ==
                       PLAINROOT_UI_RESULT_OK &&
                   (button_info.state & PLAINROOT_UI_WIDGET_STATE_PRESSED) == 0,
               "pointer up activates and releases the button")) return 1;

  button_up.x = 300.0F;
  button_up.y = 200.0F;
  if (!require(plainroot_ui_context_handle_event_v1(ui, &button_down) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_handle_event_v1(ui, &button_up) ==
                       PLAINROOT_UI_RESULT_OK && activation_count == 1 &&
                   plainroot_ui_widget_accessibility_v1(button, &button_info) ==
                       PLAINROOT_UI_RESULT_OK &&
                   (button_info.state & PLAINROOT_UI_WIDGET_STATE_PRESSED) == 0,
               "releasing outside the button cancels activation")) return 1;

  auto send_button_key = [ui, button, &activation_count](uint32_t type,
                                                         uint32_t key,
                                                         uint32_t expected_count,
                                                         bool expected_pressed) {
    auto key_event = event(type, 0, 0, key);
    uint8_t handled = 99;
    plainroot_ui_accessibility_info_v1 info{};
    info.struct_size = sizeof(info);
    return require(plainroot_ui_context_handle_event_v2(
                       ui, &key_event, &handled) == PLAINROOT_UI_RESULT_OK &&
                       handled == 1 && activation_count == expected_count &&
                       plainroot_ui_widget_accessibility_v1(button, &info) ==
                           PLAINROOT_UI_RESULT_OK &&
                       ((info.state & PLAINROOT_UI_WIDGET_STATE_PRESSED) != 0) ==
                           expected_pressed,
                   "keyboard activation updates pressed state and callback count");
  };
  auto tab = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_TAB);
  if (!require(plainroot_ui_context_handle_event_v1(ui, &tab) ==
                   PLAINROOT_UI_RESULT_OK,
               "Tab moves focus to the next control")) return 1;
  tab.modifiers = PLAINROOT_UI_MODIFIER_SHIFT;
  if (!require(plainroot_ui_context_handle_event_v1(ui, &tab) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_widget_accessibility_v1(button, &button_info) ==
                       PLAINROOT_UI_RESULT_OK &&
                   (button_info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) != 0,
               "Shift+Tab returns focus to the button") ||
      !send_button_key(PLAINROOT_UI_EVENT_KEY_DOWN, PLAINROOT_UI_KEY_ENTER,
                       2, true) ||
      !send_button_key(PLAINROOT_UI_EVENT_KEY_DOWN, PLAINROOT_UI_KEY_ENTER,
                       2, true) ||
      !send_button_key(PLAINROOT_UI_EVENT_KEY_UP, PLAINROOT_UI_KEY_ENTER,
                       2, false) ||
      !send_button_key(PLAINROOT_UI_EVENT_KEY_DOWN, PLAINROOT_UI_KEY_SPACE,
                       2, true) ||
      !send_button_key(PLAINROOT_UI_EVENT_KEY_UP, PLAINROOT_UI_KEY_SPACE,
                       3, false)) return 1;

  auto check_button_style_layer = [ui, button, button_x, button_y](
      uint32_t style, const char* name) {
    if (plainroot_ui_button_set_style_v1(button, style) !=
        PLAINROOT_UI_RESULT_OK)
      return require(false, "sets button style for state-layer test");
    auto down = event(PLAINROOT_UI_EVENT_POINTER_DOWN, button_x, button_y);
    auto up = event(PLAINROOT_UI_EVENT_POINTER_UP, button_x, button_y);
    auto move_away = event(PLAINROOT_UI_EVENT_POINTER_MOVE, 300.0F, 200.0F);
    return require(plainroot_ui_context_handle_event_v1(ui, &down) ==
                       PLAINROOT_UI_RESULT_OK &&
                       layout(ui, 0, 0, 240, 120) &&
                       has_button_state_layer(ui, button, 0.10F), name) &&
           require(plainroot_ui_context_handle_event_v1(ui, &up) ==
                       PLAINROOT_UI_RESULT_OK &&
                       layout(ui, 0, 0, 240, 120) &&
                       has_button_state_layer(ui, button, 0.08F),
                   "release leaves only the lighter hover state") &&
           require(plainroot_ui_context_handle_event_v1(ui, &move_away) ==
                       PLAINROOT_UI_RESULT_OK &&
                       layout(ui, 0, 0, 240, 120) &&
                       !has_button_state_layer(ui, button, 0.10F) &&
                       !has_button_state_layer(ui, button, 0.08F),
                   "pointer exit clears button state layers") &&
           require(!has_button_full_fill_or_focus_ring(ui, button, false),
                   "text and outlined focus do not fill the button face") &&
           require(has_button_full_fill_or_focus_ring(ui, button, true),
                   "focused button emits a ring");
  };
  if (!check_button_style_layer(PLAINROOT_UI_BUTTON_STYLE_OUTLINED,
                                "outlined button draws a pressed state layer") ||
      !check_button_style_layer(PLAINROOT_UI_BUTTON_STYLE_TEXT,
                                "text button draws a pressed state layer"))
    return 1;

  plainroot_ui_theme_v3 high_contrast{};
  high_contrast.struct_size = sizeof(high_contrast);
  if (!require(plainroot_ui_theme_default_v3(PLAINROOT_UI_THEME_HIGH_CONTRAST,
                                            &high_contrast) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_set_theme_v3(ui, &high_contrast) ==
                       PLAINROOT_UI_RESULT_OK &&
                   layout(ui, 0, 0, 240, 120) &&
                   has_button_focus_color(
                       ui, button,
                       high_contrast.colors[PLAINROOT_UI_COLOR_FOCUS]),
               "high-contrast theme keeps its distinct focus indicator"))
    return 1;

  if (!require(plainroot_ui_button_set_style_v1(button, PLAINROOT_UI_BUTTON_STYLE_FILLED) ==
                   PLAINROOT_UI_RESULT_OK,
               "filled button for focus contrast checks")) return 1;
  for (const auto preset : {PLAINROOT_UI_THEME_LIGHT, PLAINROOT_UI_THEME_DARK,
                            PLAINROOT_UI_THEME_HIGH_CONTRAST}) {
    plainroot_ui_theme_v3 theme{};
    theme.struct_size = sizeof(theme);
    const float gap = preset == PLAINROOT_UI_THEME_HIGH_CONTRAST ? 0.0F : 2.0F;
    if (!require(plainroot_ui_theme_default_v3(preset, &theme) == PLAINROOT_UI_RESULT_OK &&
                 plainroot_ui_context_set_theme_v3(ui, &theme) == PLAINROOT_UI_RESULT_OK &&
                 layout(ui, 0, 0, 240, 120) &&
                 has_button_focus_color(ui, button, theme.colors[PLAINROOT_UI_COLOR_FOCUS]) &&
                 has_inset_button_face(ui, button, theme, gap),
                 "focus shape separates the matching filled surface and preserves high contrast"))
      return 1;
  }

  const auto rect = bounds(field);
  auto pointer = event(PLAINROOT_UI_EVENT_POINTER_DOWN,
                       rect.x + rect.width / 2, rect.y + rect.height / 2);
  if (!require(plainroot_ui_context_handle_event_v1(ui, &pointer) ==
                   PLAINROOT_UI_RESULT_OK,
               "pointer focuses the text field")) return 1;

  auto send_key = [ui](uint32_t key, uint32_t modifiers, uint8_t expected) {
    auto key_event = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, key);
    key_event.modifiers = modifiers;
    uint8_t handled = 99;
    return require(plainroot_ui_context_handle_event_v2(
                       ui, &key_event, &handled) == PLAINROOT_UI_RESULT_OK &&
                       handled == expected,
                   expected ? "UI reports a consumed key"
                            : "UI reports an unhandled key");
  };

  if (!send_key(PLAINROOT_UI_KEY_SELECT_ALL, PLAINROOT_UI_MODIFIER_CONTROL, 1) ||
      !send_key(PLAINROOT_UI_KEY_PASTE, PLAINROOT_UI_MODIFIER_CONTROL, 1) ||
      !send_key(PLAINROOT_UI_KEY_CHARACTER_BASE_V1 + 'x',
                PLAINROOT_UI_MODIFIER_CONTROL, 0)) return 1;

  plainroot_ui_text_input_state_v1 ime{};
  ime.struct_size = sizeof(ime);
  auto snapshot = [&] {
    return plainroot_ui_context_get_text_input_v1(ui, &ime) == PLAINROOT_UI_RESULT_OK;
  };
  if (!require(snapshot() && ime.field_id && ime.has_surrounding &&
               std::string_view(ime.surrounding) == "seed", "input method sees the focused selection"))
    return 1;
  plainroot_ui_text_edit_v1 edit{sizeof(edit), ime.field_id, "é", nullptr, 0, 2, 0, 0};
  auto apply = [&] { return plainroot_ui_context_apply_text_edit_v1(ui, &edit) == PLAINROOT_UI_RESULT_OK; };
  if (!require(apply() && snapshot() && std::string_view(ime.surrounding) == "seed",
               "preedit preserves the document and selection")) return 1;
  auto *ime_commands = plainroot_render_command_list_v2_create();
  const bool drawn = layout(ui, 0, 0, 240, 120) &&
      plainroot_ui_context_emit_v1(ui, ime_commands) == PLAINROOT_UI_RESULT_OK;
  plainroot_render_command_list_v2_destroy(ime_commands);
  if (!require(drawn, "selected text can display a preedit and caret")) return 1;
  edit.preedit = nullptr;
  edit.commit = "aé";
  if (!require(apply() && snapshot() && std::string_view(ime.surrounding) == "aé" &&
               ime.cursor == 3 && ime.anchor == 3, "commit replaces selected text once")) return 1;
  edit.commit = "x";
  edit.delete_before = 1;
  if (!require(apply() && snapshot() && std::string_view(ime.surrounding) == "aé",
               "deletion cannot split a UTF-8 character")) return 1;
  edit.delete_before = 2;
  if (!require(apply() && snapshot() && std::string_view(ime.surrounding) == "ax",
               "one batch deletes surrounding bytes and inserts the commit")) return 1;

  if (!require(plainroot_ui_widget_set_input_callbacks_v1(
                   field, consume_without_default, nullptr, nullptr, nullptr) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets an exclusive custom input callback"))
    return 1;
  auto copy = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0,
                    PLAINROOT_UI_KEY_COPY);
  copy.modifiers = PLAINROOT_UI_MODIFIER_CONTROL;
  uint8_t exclusive_handling = PLAINROOT_UI_EVENT_UNHANDLED;
  if (!require(plainroot_ui_context_handle_event_v2(
                   ui, &copy, &exclusive_handling) == PLAINROOT_UI_RESULT_OK &&
                   exclusive_handling ==
                       PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT,
               "preserves the request to suppress toolkit clipboard defaults"))
    return 1;

  if (!require(plainroot_ui_widget_set_input_callbacks_v1(
                   field, consume_and_defer_redraw, nullptr, nullptr, nullptr) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets a callback that defers its refresh"))
    return 1;
  auto deferred = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0,
                        PLAINROOT_UI_KEY_RIGHT);
  uint8_t deferred_handling = PLAINROOT_UI_EVENT_UNHANDLED;
  if (!require(plainroot_ui_context_handle_event_v2(
                   ui, &deferred, &deferred_handling) ==
                       PLAINROOT_UI_RESULT_OK &&
                   deferred_handling ==
                       PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT_NO_REDRAW,
               "preserves the asynchronous no-immediate-redraw result"))
    return 1;

  auto* slider = plainroot_ui_slider_create_v1(
      ui, "Position", 8, 0.0, 1.0, 0.0, 0.0, 0.0F, nullptr, nullptr);
  if (!require(slider != nullptr && add(root, slider) &&
                   layout(ui, 0, 0, 240, 200) &&
                   plainroot_ui_widget_set_input_callbacks_v1(
                       slider, update_slider_and_defer_redraw,
                       nullptr, nullptr, nullptr) == PLAINROOT_UI_RESULT_OK,
               "sets up a custom slider that updates before deferring redraw"))
    return 1;
  const auto slider_rect = bounds(slider);
  auto slider_down = event(
      PLAINROOT_UI_EVENT_POINTER_DOWN,
      slider_rect.x + slider_rect.width / 2.0F,
      slider_rect.y + slider_rect.height / 2.0F);
  uint8_t slider_handling = PLAINROOT_UI_EVENT_UNHANDLED;
  double slider_value = 0.0;
  if (!require(plainroot_ui_context_handle_event_v2(
                   ui, &slider_down, &slider_handling) ==
                       PLAINROOT_UI_RESULT_OK &&
                   slider_handling ==
                       PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT_NO_REDRAW &&
                   plainroot_ui_slider_get_value_v1(slider, &slider_value) ==
                       PLAINROOT_UI_RESULT_OK && near(slider_value, 0.75),
               "slider mutation preserves a callback's deferred-redraw result"))
    return 1;

  Context pass_through_context;
  auto* pass_through_ui = pass_through_context.get();
  auto* pass_through_root = plainroot_ui_box_create_v1(
      pass_through_ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* pass_through_area = plainroot_ui_text_area_create_v1(
      pass_through_ui, "seed", 4, nullptr, 0, 32, 2, 0.0F, nullptr, nullptr);
  if (!require(pass_through_root != nullptr && pass_through_area != nullptr &&
                   add(pass_through_root, pass_through_area) &&
                   plainroot_ui_context_set_root_v1(
                       pass_through_ui, pass_through_root) ==
                       PLAINROOT_UI_RESULT_OK &&
                   layout(pass_through_ui, 0, 0, 240, 120) &&
                   plainroot_ui_widget_set_input_callbacks_v1(
                       pass_through_area, pass_through_and_defer_redraw,
                       nullptr, nullptr, nullptr) == PLAINROOT_UI_RESULT_OK,
               "sets up a text area with pass-through deferred redraw"))
    return 1;
  const auto pass_through_rect = bounds(pass_through_area);
  auto pass_through_down = event(
      PLAINROOT_UI_EVENT_POINTER_DOWN,
      pass_through_rect.x + pass_through_rect.width - 2.0F,
      pass_through_rect.y + pass_through_rect.height / 2.0F);
  uint8_t pass_through_handling = PLAINROOT_UI_EVENT_HANDLED;
  size_t pointer_anchor = 0;
  size_t pointer_cursor = 0;
  if (!require(plainroot_ui_context_handle_event_v2(
                   pass_through_ui, &pass_through_down,
                   &pass_through_handling) == PLAINROOT_UI_RESULT_OK &&
                   pass_through_handling ==
                       PLAINROOT_UI_EVENT_UNHANDLED_NO_REDRAW &&
                   plainroot_ui_text_area_get_selection_v1(
                       pass_through_area, &pointer_anchor, &pointer_cursor) ==
                       PLAINROOT_UI_RESULT_OK &&
                   pointer_anchor == pointer_cursor && pointer_cursor > 0,
               "deferred refresh still runs the built-in text-area pointer behavior"))
    return 1;

  uint8_t has_modal = 99;
  if (!require(plainroot_ui_context_has_modal_v1(ui, &has_modal) ==
                   PLAINROOT_UI_RESULT_OK && has_modal == 0,
               "reports no modal when the context has none")) return 1;
  return 0;
}
