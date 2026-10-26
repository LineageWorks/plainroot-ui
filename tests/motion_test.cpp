#include <plainroot/ui/motion.h>
#include <plainroot/ui/theme.h>

#include "test_support.hpp"

#include <vector>

using ui_test::near;
using ui_test::require;

namespace {

plainroot_ui_motion_spring_v1 default_spring() {
  plainroot_ui_motion_spring_v1 spring{};
  spring.struct_size = sizeof(spring);
  plainroot_ui_theme_motion_token_v1(PLAINROOT_UI_MOTION_SCHEME_STANDARD,
                                    PLAINROOT_UI_MOTION_DEFAULT_SPATIAL,
                                    &spring);
  return spring;
}

plainroot_ui_motion_policy_v1 policy(float scale, uint32_t reduced) {
  plainroot_ui_motion_policy_v1 result{};
  result.struct_size = sizeof(result);
  result.motion_scale = scale;
  result.reduced_motion = reduced;
  return result;
}

plainroot_ui_motion_state_v1 state(float value, float velocity = 0.0F) {
  plainroot_ui_motion_state_v1 result{};
  result.struct_size = sizeof(result);
  result.value = value;
  result.velocity = velocity;
  return result;
}

bool has_transition_layer(plainroot_ui_context* context) {
  auto* commands = plainroot_render_command_list_v2_create();
  if (commands == nullptr) return false;
  const bool emitted =
      plainroot_ui_context_emit_v1(context, commands) == PLAINROOT_UI_RESULT_OK;
  bool found = false;
  for (size_t index = 0;
       emitted && index < plainroot_render_command_list_v2_count(commands);
       ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, index, &command) == 1 &&
        command.base.type == PLAINROOT_RENDER_COMMAND_PUSH_LAYER &&
        command.base.has_clip != 0U) {
      found = true;
      break;
    }
  }
  plainroot_render_command_list_v2_destroy(commands);
  return found;
}

size_t transition_layer_count(plainroot_ui_context* context) {
  auto* commands = plainroot_render_command_list_v2_create();
  if (commands == nullptr) return 0U;
  const bool emitted =
      plainroot_ui_context_emit_v1(context, commands) == PLAINROOT_UI_RESULT_OK;
  size_t count = 0U;
  for (size_t index = 0;
       emitted && index < plainroot_render_command_list_v2_count(commands);
       ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, index, &command) == 1 &&
        command.base.type == PLAINROOT_RENDER_COMMAND_PUSH_LAYER &&
        command.base.has_clip != 0U)
      ++count;
  }
  plainroot_render_command_list_v2_destroy(commands);
  return count;
}

}  // namespace

int main() {
  const auto spring = default_spring();
  const auto normal = policy(1.0F, 0);
  auto normal_state = state(0.0F);
  uint32_t settled = 99;
  if (!require(plainroot_ui_motion_spring_step_v1(
                   &spring, &normal, 1.0F, 1.0F / 60.0F, &normal_state,
                   &settled) == PLAINROOT_UI_RESULT_OK &&
                   settled == 0U && normal_state.value > 0.0F &&
                   normal_state.value < 1.0F,
               "spring step advances toward its target without overshooting"))
    return 1;

  const auto slower = policy(2.0F, 0);
  auto slower_state = state(0.0F);
  if (!require(plainroot_ui_motion_spring_step_v1(
                   &spring, &slower, 1.0F, 1.0F / 60.0F, &slower_state,
                   &settled) == PLAINROOT_UI_RESULT_OK &&
                   slower_state.value < normal_state.value,
               "larger motion scale advances more slowly"))
    return 1;

  auto reduced_state = state(0.0F, 4.0F);
  const auto reduced = policy(1.0F, 1);
  if (!require(plainroot_ui_motion_spring_step_v1(
                   &spring, &reduced, 1.0F, 1.0F / 60.0F, &reduced_state,
                   &settled) == PLAINROOT_UI_RESULT_OK &&
                   settled == 1U && near(reduced_state.value, 1.0F) &&
                   near(reduced_state.velocity, 0.0F),
               "reduced motion snaps to target and clears velocity"))
    return 1;

  auto zero_scale_state = state(-3.0F);
  const auto zero_scale = policy(0.0F, 0);
  if (!require(plainroot_ui_motion_spring_step_v1(
                   &spring, &zero_scale, 2.0F, 0.0F, &zero_scale_state,
                   &settled) == PLAINROOT_UI_RESULT_OK &&
                   settled == 1U && near(zero_scale_state.value, 2.0F),
               "zero motion scale snaps to target"))
    return 1;

  auto completing = state(0.0F);
  bool did_settle = false;
  for (uint32_t frame = 0; frame < 240U; ++frame) {
    if (plainroot_ui_motion_spring_step_v1(
            &spring, &normal, 1.0F, 1.0F / 60.0F, &completing,
            &settled) != PLAINROOT_UI_RESULT_OK) {
      require(false, "spring completes without evaluation errors");
      return 1;
    }
    if (settled != 0U) {
      did_settle = true;
      break;
    }
  }
  if (!require(did_settle && near(completing.value, 1.0F) &&
                   near(completing.velocity, 0.0F),
               "spring eventually settles exactly at target"))
    return 1;

  auto unchanged = state(3.0F, 2.0F);
  const auto bad_policy = policy(2.1F, 0);
  settled = 77U;
  if (!require(plainroot_ui_motion_spring_step_v1(
                   &spring, &bad_policy, 5.0F, 0.016F, &unchanged,
                   &settled) == PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
                   near(unchanged.value, 3.0F) &&
                   near(unchanged.velocity, 2.0F) && settled == 77U,
               "invalid policy leaves state and settled output unchanged"))
    return 1;

  ui_test::Context context;
  auto* tabs = plainroot_ui_tabs_create_v1(context.get(), 0.0F);
  auto* first = plainroot_ui_tab_create_v1(context.get(), "First", 5);
  auto* second = plainroot_ui_tab_create_v1(context.get(), "Second", 6);
  if (!require(context && tabs != nullptr && first != nullptr &&
                   second != nullptr,
               "creates a context and tab controls") ||
      !ui_test::add(tabs, first) || !ui_test::add(tabs, second) ||
      !require(plainroot_ui_context_set_root_v1(context.get(), tabs) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets tabs as the UI root") ||
      !ui_test::layout(context.get(), 0.0F, 0.0F, 400.0F, 200.0F))
    return 1;

  if (!require(plainroot_ui_tabs_set_active_v1(tabs, 1) ==
                   PLAINROOT_UI_RESULT_OK,
               "selects the next tab"))
    return 1;
  uint32_t needs_redraw = 0;
  uint32_t active = 0;
  if (!require(plainroot_ui_context_advance_animations_v1(
                   context.get(), 1.0F / 60.0F, &needs_redraw, &active) ==
                       PLAINROOT_UI_RESULT_OK &&
                   needs_redraw == 1U && active == 1U,
               "tab indicator requests continued compositor frames"))
    return 1;

  plainroot_ui_theme_v4 reduced_theme{};
  reduced_theme.struct_size = sizeof(reduced_theme);
  if (!require(plainroot_ui_theme_default_v4(PLAINROOT_UI_THEME_DARK,
                                             &reduced_theme) ==
                   PLAINROOT_UI_RESULT_OK,
               "creates a V4 motion theme"))
    return 1;
  auto font = ui_test::load_font();
  plainroot_ui_context_options_v5 options{};
  options.struct_size = sizeof(options);
  options.base.struct_size = sizeof(options.base);
  options.base.base.struct_size = sizeof(options.base.base);
  options.base.base.base.struct_size = sizeof(options.base.base.base);
  options.base.base.base.base.struct_size =
      sizeof(options.base.base.base.base);
  options.base.base.base.base.font_data = font.data();
  options.base.base.base.base.font_data_size = font.size();
  options.base.base.base.base.text_direction = PLAINROOT_UI_TEXT_LTR;
  options.theme = &reduced_theme;
  auto* v5_context = plainroot_ui_context_create_v5(&options);
  if (!require(v5_context != nullptr,
               "creates a context with a V4 motion theme"))
    return 1;
  plainroot_ui_context_destroy(v5_context);

  reduced_theme.base.base.base.reduced_motion = 1U;
  if (!require(plainroot_ui_context_set_theme_v4(context.get(),
                                                 &reduced_theme) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_tabs_set_active_v1(tabs, 0) ==
                       PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_advance_animations_v1(
                       context.get(), 1.0F / 60.0F, &needs_redraw, &active) ==
                       PLAINROOT_UI_RESULT_OK &&
                   needs_redraw == 1U && active == 0U,
               "reduced motion snaps the built-in tab animation"))
    return 1;

  ui_test::Context transition_context;
  auto* transition_tabs =
      plainroot_ui_tabs_create_v1(transition_context.get(), 0.0F);
  auto* first_page = plainroot_ui_tab_create_v1(
      transition_context.get(), "First", 5);
  auto* second_page = plainroot_ui_tab_create_v1(
      transition_context.get(), "Second", 6);
  auto* first_action = plainroot_ui_button_create_v1(
      transition_context.get(), "First action", 12, 0.0F, nullptr, nullptr);
  auto* second_action = plainroot_ui_button_create_v1(
      transition_context.get(), "Second action", 13, 0.0F, nullptr, nullptr);
  if (!require(transition_context && transition_tabs != nullptr &&
                   first_page != nullptr && second_page != nullptr &&
                   first_action != nullptr && second_action != nullptr,
               "creates tabs with focusable page content") ||
      !ui_test::add(first_page, first_action) ||
      !ui_test::add(second_page, second_action) ||
      !ui_test::add(transition_tabs, first_page) ||
      !ui_test::add(transition_tabs, second_page) ||
      !require(plainroot_ui_context_set_root_v1(transition_context.get(),
                                                transition_tabs) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets transition tabs as the UI root") ||
      !ui_test::layout(transition_context.get(), 0.0F, 0.0F, 400.0F, 240.0F))
    return 1;

  const auto send_tab = [ui = transition_context.get()] (uint32_t type) {
    const auto key = ui_test::event(type, 0.0F, 0.0F, PLAINROOT_UI_KEY_TAB);
    return plainroot_ui_context_handle_event_v1(ui, &key) ==
           PLAINROOT_UI_RESULT_OK;
  };
  plainroot_ui_accessibility_info_v1 focus_info{};
  focus_info.struct_size = sizeof(focus_info);
  if (!require(send_tab(PLAINROOT_UI_EVENT_KEY_DOWN) &&
                   send_tab(PLAINROOT_UI_EVENT_KEY_UP) &&
                   send_tab(PLAINROOT_UI_EVENT_KEY_DOWN) &&
                   send_tab(PLAINROOT_UI_EVENT_KEY_UP) &&
                   plainroot_ui_widget_accessibility_v1(first_action,
                                                        &focus_info) ==
                       PLAINROOT_UI_RESULT_OK &&
                   (focus_info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) != 0,
               "focus starts in the active tab page"))
    return 1;

  const plainroot_ui_transition_options_v1 tab_transition{
      sizeof(plainroot_ui_transition_options_v1),
      PLAINROOT_UI_TRANSITION_FADE,
      PLAINROOT_UI_TRANSITION_AXIS_NONE,
      PLAINROOT_UI_TRANSITION_FORWARD,
      1U,
      PLAINROOT_UI_TRANSITION_EASING_LINEAR,
      2.0F};
  if (!require(plainroot_ui_tabs_set_active_transition_v1(
                   transition_tabs, 1, &tab_transition) ==
                   PLAINROOT_UI_RESULT_OK &&
                   ui_test::layout(transition_context.get(), 0.0F, 0.0F,
                                   400.0F, 240.0F) &&
                   plainroot_ui_widget_accessibility_v1(transition_tabs,
                                                        &focus_info) ==
                       PLAINROOT_UI_RESULT_OK &&
                   (focus_info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) != 0,
               "tab change moves focus out of the outgoing page"))
    return 1;

  if (!require(send_tab(PLAINROOT_UI_EVENT_KEY_DOWN) &&
                   send_tab(PLAINROOT_UI_EVENT_KEY_UP) &&
                   plainroot_ui_widget_accessibility_v1(second_action,
                                                        &focus_info) ==
                       PLAINROOT_UI_RESULT_OK &&
                   (focus_info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) != 0 &&
                   plainroot_ui_widget_accessibility_v1(first_action,
                                                        &focus_info) ==
                       PLAINROOT_UI_RESULT_OK &&
                   (focus_info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) == 0,
               "Tab enters the incoming page while its transition runs"))
    return 1;

  uint32_t transition_redraw = 0;
  uint32_t transition_active = 0;
  if (!require(plainroot_ui_context_advance_animations_v1(
                   transition_context.get(), 1.0F, &transition_redraw,
                   &transition_active) == PLAINROOT_UI_RESULT_OK &&
                   transition_redraw == 1U && transition_active == 1U,
               "tab page transition keeps requesting frames"))
    return 1;
  if (!require(plainroot_ui_tabs_set_active_transition_v1(
                   transition_tabs, 0, &tab_transition) ==
                   PLAINROOT_UI_RESULT_OK &&
                   ui_test::layout(transition_context.get(), 0.0F, 0.0F,
                                   400.0F, 240.0F) &&
                   plainroot_ui_widget_accessibility_v1(transition_tabs,
                                                        &focus_info) ==
                       PLAINROOT_UI_RESULT_OK &&
                   (focus_info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) != 0,
               "interrupted tab change restores focus to the tab strip"))
    return 1;
  if (!require(send_tab(PLAINROOT_UI_EVENT_KEY_DOWN) &&
                   send_tab(PLAINROOT_UI_EVENT_KEY_UP) &&
                   plainroot_ui_widget_accessibility_v1(first_action,
                                                        &focus_info) ==
                       PLAINROOT_UI_RESULT_OK &&
                   (focus_info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) != 0,
               "keyboard focus follows the latest tab selection"))
    return 1;
  if (!require(plainroot_ui_context_advance_animations_v1(
                   transition_context.get(), 1.0F, &transition_redraw,
                   &transition_active) == PLAINROOT_UI_RESULT_OK &&
                   transition_active == 1U,
               "replacement transition remains active through its timeline"))
    return 1;
  if (!require(plainroot_ui_context_advance_animations_v1(
                   transition_context.get(), 1.0F, &transition_redraw,
                   &transition_active) == PLAINROOT_UI_RESULT_OK &&
                   transition_active == 0U,
               "tab page transition settles and stops requesting frames"))
    return 1;

  if (!require(plainroot_ui_tabs_set_active_transition_v1(
                   transition_tabs, 1, &tab_transition) ==
                   PLAINROOT_UI_RESULT_OK &&
                   ui_test::layout(transition_context.get(), 0.0F, 0.0F,
                                   400.0F, 240.0F) &&
                   plainroot_ui_context_advance_animations_v1(
                       transition_context.get(), 0.5F, &transition_redraw,
                       &transition_active) == PLAINROOT_UI_RESULT_OK &&
                   transition_active == 1U &&
                   ui_test::layout(transition_context.get(), 0.0F, 0.0F,
                                   400.0F, 240.0F) &&
                   transition_layer_count(transition_context.get()) == 2U,
               "tab transition retains outgoing and incoming page layers"))
    return 1;
  const auto left = ui_test::event(PLAINROOT_UI_EVENT_KEY_DOWN, 0.0F, 0.0F,
                                   PLAINROOT_UI_KEY_LEFT);
  uint32_t active_tab = 99U;
  if (!require(plainroot_ui_context_handle_event_v1(transition_context.get(),
                                                   &left) ==
                       PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_tabs_get_active_v1(transition_tabs,
                                                   &active_tab) ==
                       PLAINROOT_UI_RESULT_OK &&
                   active_tab == 0U &&
                   ui_test::layout(transition_context.get(), 0.0F, 0.0F,
                                   400.0F, 240.0F) &&
                   !has_transition_layer(transition_context.get()),
               "keyboard tab selection cancels stale outgoing page layers"))
    return 1;

  return 0;
}
