#include <plainroot/ui/motion.h>
#include <plainroot/ui/widgets.h>
#include <plainroot/render/render.h>

#include "test_support.hpp"

#include <algorithm>
#include <vector>

using namespace ui_test;

namespace {

void activated(void* data, plainroot_ui_widget*) {
  ++*static_cast<uint32_t*>(data);
}

bool has_layer_opacity(plainroot_ui_context* context,
                       const plainroot_ui_rect_v1& bounds, float opacity) {
  auto* commands = plainroot_render_command_list_v2_create();
  if (commands == nullptr) return false;
  const auto emit_result = plainroot_ui_context_emit_v1(context, commands);
  const bool emitted = emit_result == PLAINROOT_UI_RESULT_OK;
  bool found = false;
  for (size_t index = 0; emitted &&
       index < plainroot_render_command_list_v2_count(commands); ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, index, &command) != 1 ||
        command.base.type != PLAINROOT_RENDER_COMMAND_PUSH_LAYER ||
        command.base.has_clip == 0U ||
        !near(command.base.clip_x, bounds.x) ||
        !near(command.base.clip_y, bounds.y) ||
        !near(command.base.clip_width, bounds.width) ||
        !near(command.base.clip_height, bounds.height) ||
        !near(command.base.color[3], opacity)) {
      continue;
    }
    found = true;
    break;
  }
  plainroot_render_command_list_v2_destroy(commands);
  return found;
}

bool has_nested_transition_scopes(plainroot_ui_context* context) {
  auto* commands = plainroot_render_command_list_v2_create();
  if (commands == nullptr) return false;
  const bool emitted =
      plainroot_ui_context_emit_v1(context, commands) == PLAINROOT_UI_RESULT_OK;
  size_t pushes = 0U;
  size_t pops = 0U;
  size_t depth = 0U;
  size_t maximum_depth = 0U;
  bool balanced = emitted;
  for (size_t index = 0;
       emitted && index < plainroot_render_command_list_v2_count(commands);
       ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, index, &command) != 1)
      continue;
    if (command.base.type == PLAINROOT_RENDER_COMMAND_PUSH_LAYER) {
      ++pushes;
      maximum_depth = std::max(maximum_depth, ++depth);
    } else if (command.base.type == PLAINROOT_RENDER_COMMAND_POP_LAYER) {
      ++pops;
      if (depth == 0U) balanced = false;
      else --depth;
    }
  }
  balanced = balanced && depth == 0U && pushes == 2U && pops == 2U &&
             maximum_depth == 2U;
  plainroot_render_command_list_v2_destroy(commands);
  return balanced;
}

size_t clipped_transition_layer_count(plainroot_ui_context* context) {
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

bool tab_key(plainroot_ui_context* context, uint32_t type) {
  const auto key = event(type, 0.0F, 0.0F, PLAINROOT_UI_KEY_TAB);
  return plainroot_ui_context_handle_event_v1(context, &key) ==
         PLAINROOT_UI_RESULT_OK;
}

}  // namespace

int main() {
  Context context;
  if (!require(static_cast<bool>(context), "UI context creation")) return 1;

  auto* root = plainroot_ui_box_create_v1(
      context.get(), PLAINROOT_UI_AXIS_VERTICAL, 8.0F, 0.0F);
  uint32_t activation_count = 0;
  auto* outgoing = plainroot_ui_button_create_v1(
      context.get(), "Hide me", 7, 0.0F, activated, &activation_count);
  auto* remaining = plainroot_ui_button_create_v1(
      context.get(), "Stay visible", 12, 0.0F, nullptr, nullptr);
  if (!require(root != nullptr && outgoing != nullptr && remaining != nullptr,
               "creates content for presence transitions") ||
      !add(root, outgoing) || !add(root, remaining) ||
      plainroot_ui_context_set_root_v1(context.get(), root) !=
          PLAINROOT_UI_RESULT_OK ||
      !layout(context.get(), 0.0F, 0.0F, 400.0F, 240.0F))
    return 1;

  if (!require(tab_key(context.get(), PLAINROOT_UI_EVENT_KEY_DOWN) &&
                   tab_key(context.get(), PLAINROOT_UI_EVENT_KEY_UP),
               "Tab focuses the first child"))
    return 1;

  const plainroot_ui_transition_options_v1 transition{
      sizeof(plainroot_ui_transition_options_v1),
      PLAINROOT_UI_TRANSITION_FADE,
      PLAINROOT_UI_TRANSITION_AXIS_NONE,
      PLAINROOT_UI_TRANSITION_FORWARD,
      1U,
      PLAINROOT_UI_TRANSITION_EASING_LINEAR,
      1.0F};
  if (!require(plainroot_ui_widget_set_visible_transition_v1(
                   outgoing, 0, &transition) == PLAINROOT_UI_RESULT_OK &&
                   layout(context.get(), 0.0F, 0.0F, 400.0F, 240.0F),
               "starts the exit transition"))
    return 1;

  size_t visible_children = 0;
  plainroot_ui_accessibility_info_v1 info{};
  info.struct_size = sizeof(info);
  const auto outgoing_bounds = bounds(outgoing);
  if (!require(plainroot_ui_widget_accessibility_child_count_v1(
                   root, &visible_children) == PLAINROOT_UI_RESULT_OK &&
                   visible_children == 1U && outgoing_bounds.height > 0.0F &&
                   plainroot_ui_widget_accessibility_v1(outgoing, &info) ==
                       PLAINROOT_UI_RESULT_OK &&
                   (info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) == 0,
               "exiting content leaves accessibility and focus immediately"))
    return 1;

  auto down = event(PLAINROOT_UI_EVENT_POINTER_DOWN,
                    outgoing_bounds.x + outgoing_bounds.width * 0.5F,
                    outgoing_bounds.y + outgoing_bounds.height * 0.5F);
  auto up = event(PLAINROOT_UI_EVENT_POINTER_UP, down.x, down.y);
  auto enter = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0.0F, 0.0F,
                     PLAINROOT_UI_KEY_ENTER);
  if (!require(plainroot_ui_context_handle_event_v1(context.get(), &down) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_handle_event_v1(context.get(), &up) ==
                       PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_handle_event_v1(context.get(), &enter) ==
                       PLAINROOT_UI_RESULT_OK && activation_count == 0U &&
                   layout(context.get(), 0.0F, 0.0F, 400.0F, 240.0F),
               "exiting content does not receive pointer or keyboard input"))
    return 1;

  uint32_t redraw = 0;
  uint32_t active = 0;
  if (!require(plainroot_ui_context_advance_animations_v1(
                   context.get(), 0.25F, &redraw, &active) ==
                       PLAINROOT_UI_RESULT_OK &&
                   redraw == 1U && active == 1U &&
                   layout(context.get(), 0.0F, 0.0F, 400.0F, 240.0F),
               "exit advances and requests another frame"))
    return 1;
  if (!require(has_layer_opacity(context.get(), outgoing_bounds, 0.75F),
               "exit remains rendered at its intermediate opacity"))
    return 1;

  if (!require(layout(context.get(), 20.0F, 30.0F, 600.0F, 300.0F),
               "resizes during the exit transition"))
    return 1;
  const auto resized_bounds = bounds(outgoing);
  if (!require(has_layer_opacity(context.get(), resized_bounds, 0.75F),
               "resize updates the transition clip without resetting progress"))
    return 1;

  if (!require(plainroot_ui_widget_set_visible_transition_v1(
                   outgoing, 1, &transition) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_widget_accessibility_child_count_v1(
                       root, &visible_children) == PLAINROOT_UI_RESULT_OK &&
                   visible_children == 2U &&
                   layout(context.get(), 0.0F, 0.0F, 400.0F, 240.0F) &&
                   has_layer_opacity(context.get(), outgoing_bounds, 0.75F),
               "reversing an exit restores visibility without a jump"))
    return 1;

  if (!require(plainroot_ui_context_advance_animations_v1(
                   context.get(), 0.1F, &redraw, &active) ==
                       PLAINROOT_UI_RESULT_OK &&
                   active == 1U &&
                   layout(context.get(), 0.0F, 0.0F, 400.0F, 240.0F) &&
                   has_layer_opacity(context.get(), outgoing_bounds, 0.775F),
               "reversed entrance advances from the current opacity"))
    return 1;

  if (!require(plainroot_ui_widget_set_visible_transition_v1(
                   outgoing, 0, &transition) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_advance_animations_v1(
                       context.get(), 1.0F, &redraw, &active) ==
                       PLAINROOT_UI_RESULT_OK &&
                   active == 0U &&
                   layout(context.get(), 0.0F, 0.0F, 400.0F, 240.0F) &&
                   bounds(outgoing).height == 0.0F,
               "completed exit stops animation and removes layout space"))
    return 1;

  if (!require(plainroot_ui_widget_set_visible_transition_v1(
                   remaining, 0, &transition) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_advance_animations_v1(
                       context.get(), 0.2F, &redraw, &active) ==
                       PLAINROOT_UI_RESULT_OK &&
                   active == 1U &&
                   plainroot_ui_widget_destroy_subtree_v1(remaining) ==
                       PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_advance_animations_v1(
                       context.get(), 0.2F, &redraw, &active) ==
                       PLAINROOT_UI_RESULT_OK &&
                   active == 0U &&
                   layout(context.get(), 0.0F, 0.0F, 400.0F, 240.0F) &&
                   plainroot_ui_widget_accessibility_child_count_v1(
                       root, &visible_children) == PLAINROOT_UI_RESULT_OK &&
                   visible_children == 0U,
               "destroying an exiting subtree cancels its pending animation"))
    return 1;

  if (!require(plainroot_ui_widget_set_visible_transition_v1(
                   outgoing, 1, &transition) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_advance_animations_v1(
                       context.get(), 0.1F, &redraw, &active) ==
                       PLAINROOT_UI_RESULT_OK &&
                   active == 1U &&
                   plainroot_ui_context_clear(context.get()) ==
                       PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_advance_animations_v1(
                       context.get(), 0.1F, &redraw, &active) ==
                       PLAINROOT_UI_RESULT_OK &&
                   redraw == 0U && active == 0U,
               "clearing the UI context cancels all scheduled transitions"))
    return 1;

  auto* fresh_root = plainroot_ui_box_create_v1(
      context.get(), PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 0.0F);
  if (!require(fresh_root != nullptr &&
                   plainroot_ui_context_set_root_v1(context.get(), fresh_root) ==
                       PLAINROOT_UI_RESULT_OK &&
                   layout(context.get(), 0.0F, 0.0F, 400.0F, 240.0F),
               "UI context remains reusable after clear"))
    return 1;

  Context nested_context;
  auto* nested_root = plainroot_ui_box_create_v1(
      nested_context.get(), PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
  auto* exiting_card = plainroot_ui_card_create_v1(
      nested_context.get(), PLAINROOT_UI_CARD_FILLED, 0.0F);
  auto* exiting_button = plainroot_ui_button_create_v1(
      nested_context.get(), "Nested exit", 11, 0.0F, nullptr, nullptr);
  if (!require(nested_context && nested_root != nullptr &&
                   exiting_card != nullptr && exiting_button != nullptr,
               "creates nested content for transition scopes") ||
      !add(nested_root, exiting_card) || !add(exiting_card, exiting_button) ||
      plainroot_ui_context_set_root_v1(nested_context.get(), nested_root) !=
          PLAINROOT_UI_RESULT_OK ||
      !layout(nested_context.get(), 0.0F, 0.0F, 400.0F, 240.0F) ||
      plainroot_ui_widget_set_visible_transition_v1(
          exiting_card, 0U, &transition) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_widget_set_visible_transition_v1(
          exiting_button, 0U, &transition) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_advance_animations_v1(
          nested_context.get(), 0.25F, &redraw, &active) !=
          PLAINROOT_UI_RESULT_OK ||
      !layout(nested_context.get(), 0.0F, 0.0F, 400.0F, 240.0F))
    return 1;

  const auto card_bounds = bounds(exiting_card);
  const auto button_bounds = bounds(exiting_button);
  if (!require(active == 1U &&
                   has_layer_opacity(nested_context.get(), card_bounds, 0.75F) &&
                   has_layer_opacity(nested_context.get(), button_bounds,
                                     0.75F) &&
                   has_nested_transition_scopes(nested_context.get()),
               "nested exits emit balanced parent and child opacity scopes"))
    return 1;

  if (!require(plainroot_ui_context_advance_animations_v1(
                   nested_context.get(), 1.0F, &redraw, &active) ==
                       PLAINROOT_UI_RESULT_OK &&
                   active == 0U &&
                   layout(nested_context.get(), 0.0F, 0.0F, 400.0F, 240.0F),
               "nested exits settle together without stale animation work"))
    return 1;

  Context offscreen_context;
  auto* scroll = plainroot_ui_vertical_scroll_area_create_v1(
      offscreen_context.get(), 0.0F, 0.0F, 1.0F);
  auto* scroll_content = plainroot_ui_box_create_v1(
      offscreen_context.get(), PLAINROOT_UI_AXIS_VERTICAL, 8.0F, 0.0F);
  std::vector<plainroot_ui_widget*> scroll_rows;
  for (uint32_t index = 0U; index < 8U; ++index) {
    auto* row = plainroot_ui_button_create_v1(
        offscreen_context.get(), "Scroll row", 10U, 0.0F, nullptr, nullptr);
    if (row == nullptr || !add(scroll_content, row)) return 1;
    scroll_rows.push_back(row);
  }
  if (!require(offscreen_context && scroll != nullptr &&
                   scroll_content != nullptr && !scroll_rows.empty(),
               "creates scrollable content for offscreen transitions") ||
      !add(scroll, scroll_content) ||
      plainroot_ui_context_set_root_v1(offscreen_context.get(), scroll) !=
          PLAINROOT_UI_RESULT_OK ||
      !layout(offscreen_context.get(), 0.0F, 0.0F, 320.0F, 100.0F))
    return 1;

  auto* offscreen_row = scroll_rows.back();
  const auto offscreen_bounds = bounds(offscreen_row);
  if (!require(offscreen_bounds.y >= 100.0F &&
                   plainroot_ui_widget_set_visible_transition_v1(
                       offscreen_row, 0U, &transition) ==
                       PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_advance_animations_v1(
                       offscreen_context.get(), 0.25F, &redraw, &active) ==
                       PLAINROOT_UI_RESULT_OK && active == 1U &&
                   layout(offscreen_context.get(), 0.0F, 0.0F, 320.0F, 100.0F),
               "offscreen presence transitions keep advancing on the timeline"))
    return 1;

  if (!require(clipped_transition_layer_count(offscreen_context.get()) == 0U,
               "fully clipped transitions do not emit empty render layers"))
    return 1;

  return 0;
}
