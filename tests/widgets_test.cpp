#include <plainroot/ui/style.h>
#include <plainroot/render/text.h>
#include <string_view>
#include <array>
#include "test_support.hpp"

#include <plainroot/ui/motion.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <thread>
#include <chrono>

using namespace ui_test;

namespace {

struct CallbackState {
  int button_activations = 0;
  int value_changes = 0;
};

struct PathCallbackState {
  uint32_t calls = 0;
};

void button_activated(void* data, plainroot_ui_widget*) {
  ++static_cast<CallbackState*>(data)->button_activations;
}

void value_changed(void* data, plainroot_ui_widget*) {
  ++static_cast<CallbackState*>(data)->value_changes;
}

int emit_custom_path(void* data, const plainroot_ui_rect_v1* bounds,
                     const plainroot_ui_theme_v1* theme,
                     plainroot_render_command_list_v2* commands) {
  if (data == nullptr || bounds == nullptr || theme == nullptr ||
      commands == nullptr)
    return 0;
  ++static_cast<PathCallbackState*>(data)->calls;
  const double path[] = {
      PLAINROOT_RENDER_PATH_MOVE_TO, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
      PLAINROOT_RENDER_PATH_LINE_TO, bounds->width, 0.0, 0.0, 0.0, 0.0, 0.0,
      PLAINROOT_RENDER_PATH_LINE_TO, bounds->width, bounds->height,
      0.0, 0.0, 0.0, 0.0,
      PLAINROOT_RENDER_PATH_CLOSE, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
  };
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_PATH_FILL;
  command.base.x = bounds->x;
  command.base.y = bounds->y;
  command.base.width = bounds->width;
  command.base.height = bounds->height;
  command.base.color[0] = theme->colors[PLAINROOT_UI_COLOR_ACCENT][0];
  command.base.color[1] = theme->colors[PLAINROOT_UI_COLOR_ACCENT][1];
  command.base.color[2] = theme->colors[PLAINROOT_UI_COLOR_ACCENT][2];
  command.base.color[3] = theme->colors[PLAINROOT_UI_COLOR_ACCENT][3];
  command.base.bar_count = 4;
  command.base.bar_channel = PLAINROOT_RENDER_PATH_FILL_NONZERO;
  command.base.spectrum = path;
  command.base.spectrum_count = 28;
  return plainroot_render_command_list_v2_emit(commands, &command);
}

int emit_custom_transform(void* data, const plainroot_ui_rect_v1* bounds,
                          const plainroot_ui_theme_v1* theme,
                          plainroot_render_command_list_v2* commands) {
  if (data == nullptr || bounds == nullptr || theme == nullptr ||
      commands == nullptr)
    return 0;
  ++static_cast<PathCallbackState*>(data)->calls;
  plainroot_render_command_v2 push{};
  push.struct_size = sizeof(push);
  push.base.struct_size = sizeof(push.base);
  push.base.type = PLAINROOT_RENDER_COMMAND_PUSH_TRANSFORM;
  push.uv[0] = 1.0F;
  push.uv[3] = 1.0F;
  plainroot_render_command_v2 rectangle{};
  rectangle.struct_size = sizeof(rectangle);
  rectangle.base.struct_size = sizeof(rectangle.base);
  rectangle.base.type = PLAINROOT_RENDER_COMMAND_RECTANGLE;
  rectangle.base.x = bounds->x;
  rectangle.base.y = bounds->y;
  rectangle.base.width = std::min(20.0F, bounds->width);
  rectangle.base.height = std::min(20.0F, bounds->height);
  std::copy(std::begin(theme->colors[PLAINROOT_UI_COLOR_ACCENT]),
            std::end(theme->colors[PLAINROOT_UI_COLOR_ACCENT]),
            std::begin(rectangle.base.color));
  plainroot_render_command_v2 pop{};
  pop.struct_size = sizeof(pop);
  pop.base.struct_size = sizeof(pop.base);
  pop.base.type = PLAINROOT_RENDER_COMMAND_POP_TRANSFORM;
  return plainroot_render_command_list_v2_emit(commands, &push) &&
         plainroot_render_command_list_v2_emit(commands, &rectangle) &&
         plainroot_render_command_list_v2_emit(commands, &pop);
}

bool click(plainroot_ui_context* context, plainroot_ui_widget* widget) {
  const auto rect = bounds(widget);
  if (!require(rect.width >= 0 && rect.width > 0 && rect.height > 0,
               "interactive widget has laid-out bounds")) return false;
  auto down = event(PLAINROOT_UI_EVENT_POINTER_DOWN,
                    rect.x + rect.width / 2, rect.y + rect.height / 2);
  auto up = event(PLAINROOT_UI_EVENT_POINTER_UP,
                  rect.x + rect.width / 2, rect.y + rect.height / 2);
  return require(plainroot_ui_context_handle_event_v1(context, &down) ==
                     PLAINROOT_UI_RESULT_OK &&
                     plainroot_ui_context_handle_event_v1(context, &up) ==
                     PLAINROOT_UI_RESULT_OK,
                 "pointer click is handled");
}

bool check_role(plainroot_ui_widget* widget, uint32_t expected_role,
               const char* expected_name = nullptr) {
  plainroot_ui_accessibility_info_v1 info{};
  info.struct_size = sizeof(info);
  if (!require(plainroot_ui_widget_accessibility_v1(widget, &info) ==
                   PLAINROOT_UI_RESULT_OK && info.role == expected_role,
               "widget exposes the expected accessibility role")) return false;
  if (expected_name == nullptr) return true;
  return require(info.name_utf8 != nullptr &&
                     std::string(info.name_utf8, info.name_length) == expected_name,
                 "widget exposes its accessible name");
}

bool drain_accessibility_events(plainroot_ui_context* context) {
  plainroot_ui_accessibility_event_v1 pending{};
  pending.struct_size = sizeof(pending);
  for (;;) {
    if (plainroot_ui_context_next_accessibility_event_v1(context, &pending) !=
        PLAINROOT_UI_RESULT_OK)
      return false;
    if (pending.changes == 0) return true;
  }
}

bool pointer_click_gestures() {
  Context context;
  if (!context) return false;
  auto* ui = context.get();
  struct Counts { int single = 0; int double_click = 0; } counts;
  auto single = [](void* data, plainroot_ui_widget*) { ++static_cast<Counts*>(data)->single; };
  auto double_click = [](void* data, plainroot_ui_widget*) { ++static_cast<Counts*>(data)->double_click; };
  CallbackState keyboard{};
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_HORIZONTAL, 0, 0);
  auto* tile = plainroot_ui_selection_tile_create_v1(
      ui, PLAINROOT_UI_ICON_HOME, "Home", 4, 1, 0, 0, button_activated, &keyboard);
  if (!root || !tile || !add(root, tile) ||
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_widget_set_click_handlers_v1(tile, single, double_click, &counts) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 120, 100) || !click(ui, tile) ||
      !require(counts.single == 0, "single click is delayed") || !click(ui, tile) ||
      !require(counts.single == 0 && counts.double_click == 1, "double click replaces single"))
    return false;
  auto key = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_ENTER);
  if (!require(plainroot_ui_context_handle_event_v1(ui, &key) == PLAINROOT_UI_RESULT_OK &&
                   keyboard.button_activations == 1, "keyboard activation is unchanged") ||
      !click(ui, tile)) return false;
  std::this_thread::sleep_for(std::chrono::milliseconds(420));
  uint32_t redraw = 0, active = 0;
  if (!require(plainroot_ui_context_advance_animations_v1(ui, 0.1F, &redraw, &active) == PLAINROOT_UI_RESULT_OK &&
                   counts.single == 1, "single click delivered after interval"))
    return false;
  auto* menu = plainroot_ui_menu_create_v1(ui, tile, 0);
  auto* item = plainroot_ui_menu_item_create_v1(ui, "Action", 6, 0, nullptr, nullptr);
  if (!menu || !item || !add(menu, item) || !layout(ui, 0, 0, 500, 300) ||
      plainroot_ui_menu_set_position_v1(menu, 260, 40) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_menu_set_click_through_v1(menu, 1) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_menu_set_open_v1(menu, 1) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 500, 300) || !click(ui, tile) || !click(ui, tile) ||
      !require(counts.double_click == 2, "outside click starts a gesture while dismissing an opt-in menu") ||
      !click(ui, tile) || plainroot_ui_widget_remove_child_v1(root, tile) != PLAINROOT_UI_RESULT_OK)
    return false;
  std::this_thread::sleep_for(std::chrono::milliseconds(420));
  return require(plainroot_ui_context_advance_animations_v1(ui, 0.1F, &redraw, &active) == PLAINROOT_UI_RESULT_OK &&
                     counts.single == 1 && counts.double_click == 2,
                 "detachment cancels pending click");
}

bool selection_tile_behavior() {
  Context context;
  if (!context) return false;
  auto* ui = context.get();
  CallbackState state{};
  auto* tile = plainroot_ui_selection_tile_create_v1(
      ui, PLAINROOT_UI_ICON_HOME, "Documents", 9, 1, 1, 0,
      button_activated, &state);
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_HORIZONTAL, 0, 0);
  if (!root || !tile || !add(root, tile) ||
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 120, 100) || !check_role(tile, PLAINROOT_UI_WIDGET_BUTTON, "Documents"))
    return false;
  plainroot_ui_accessibility_info_v1 info{};
  info.struct_size = sizeof(info);
  if (!require(plainroot_ui_widget_accessibility_v1(tile, &info) == PLAINROOT_UI_RESULT_OK &&
                   (info.state & PLAINROOT_UI_WIDGET_STATE_SELECTED) &&
                   (info.state & PLAINROOT_UI_WIDGET_STATE_CHECKED),
               "selected tile exposes selected and checked states") ||
      !click(ui, tile) || !click(ui, tile) ||
      !require(state.button_activations == 2, "tile activates on repeated clicks"))
    return false;
  info = {};
  info.struct_size = sizeof(info);
  if (!require(plainroot_ui_widget_accessibility_v1(tile, &info) == PLAINROOT_UI_RESULT_OK &&
                   (info.state & PLAINROOT_UI_WIDGET_STATE_SELECTED),
               "activation does not change caller-owned selection"))
    return false;
  auto activate = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_ENTER);
  if (!require(plainroot_ui_context_handle_event_v1(ui, &activate) == PLAINROOT_UI_RESULT_OK &&
                   state.button_activations == 3, "tile supports keyboard activation") ||
      plainroot_ui_selection_tile_set_selected_v1(tile, 0) != PLAINROOT_UI_RESULT_OK)
    return false;
  info = {};
  info.struct_size = sizeof(info);
  return require(plainroot_ui_widget_accessibility_v1(tile, &info) == PLAINROOT_UI_RESULT_OK &&
                     !(info.state & PLAINROOT_UI_WIDGET_STATE_SELECTED),
                 "caller can clear tile selection");
}

bool icon_button_with_runtime_image() {
  Context context;
  if (!context) return false;
  auto* ui = context.get();
  CallbackState state{};
  auto* button = plainroot_ui_icon_button_create_v1(
      ui, PLAINROOT_UI_ICON_INFO, "Application", 11, 0, button_activated, &state);
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_HORIZONTAL, 0, 0);
  if (!root || !button || !add(root, button) ||
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_icon_button_set_image_v1(button, 93, 32, 16) !=
          PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 10, 20, 40, 40))
    return false;

  const std::unique_ptr<plainroot_render_command_list_v2,
      decltype(&plainroot_render_command_list_v2_destroy)> commands(
      plainroot_render_command_list_v2_create(),
      plainroot_render_command_list_v2_destroy);
  if (!commands || plainroot_ui_context_emit_v1(ui, commands.get()) !=
                       PLAINROOT_UI_RESULT_OK)
    return false;
  bool centered = false;
  const size_t count = plainroot_render_command_list_v2_count(commands.get());
  for (size_t i = 0; i < count; ++i) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (!plainroot_render_command_list_v2_get(commands.get(), i, &command) ||
        command.base.type != PLAINROOT_RENDER_COMMAND_IMAGE ||
        command.image_id != 93)
      continue;
    centered = near(command.base.x, 18) && near(command.base.y, 34) &&
               near(command.base.width, 24) && near(command.base.height, 12);
  }
  return require(centered, "icon button emits a centered, contained image") &&
         require(click(ui, button) && state.button_activations == 1,
                 "image icon button retains pointer activation") &&
         check_role(button, PLAINROOT_UI_WIDGET_BUTTON, "Application") &&
         plainroot_ui_icon_button_set_image_v1(button, 0, 0, 0) ==
             PLAINROOT_UI_RESULT_OK;
}

bool progress_accessibility_and_motion() {
  Context context;
  if (!require(static_cast<bool>(context), "creates a progress test context"))
    return false;
  auto* ui = context.get();
  plainroot_ui_theme_v3 theme{};
  theme.struct_size = sizeof(theme);
  if (!require(plainroot_ui_theme_default_v3(PLAINROOT_UI_THEME_LIGHT,
                                            &theme) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_set_theme_v3(ui, &theme) ==
                       PLAINROOT_UI_RESULT_OK,
               "uses a standard motion policy for progress"))
    return false;

  auto* root = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 12.0F, 0.0F);
  auto* determinate = plainroot_ui_progress_indicator_create_v1(
      ui, PLAINROOT_UI_PROGRESS_LINEAR, 1U, 0.35F, 1.0F);
  auto* indeterminate = plainroot_ui_progress_indicator_create_v1(
      ui, PLAINROOT_UI_PROGRESS_CIRCULAR, 0U, 0.0F, 0.0F);
  constexpr char download_name[] = "Download progress";
  constexpr char loading_name[] = "Loading progress";
  if (!require(root != nullptr && determinate != nullptr &&
                   indeterminate != nullptr &&
                   plainroot_ui_widget_set_accessible_name_v1(
                       determinate, download_name,
                       sizeof(download_name) - 1U) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_widget_set_accessible_name_v1(
                       indeterminate, loading_name,
                       sizeof(loading_name) - 1U) == PLAINROOT_UI_RESULT_OK,
               "creates named determinate and indeterminate progress") ||
      !add(root, determinate) || !add(root, indeterminate) ||
      !require(plainroot_ui_context_set_root_v1(ui, root) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets the progress test root") ||
      !layout(ui, 0.0F, 0.0F, 320.0F, 160.0F))
    return false;

  plainroot_ui_accessibility_info_v1 info{};
  info.struct_size = sizeof(info);
  if (!require(plainroot_ui_widget_accessibility_v1(determinate, &info) ==
                   PLAINROOT_UI_RESULT_OK &&
                   info.role == PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR &&
                   info.name_utf8 != nullptr &&
                   std::string(info.name_utf8, info.name_length) ==
                       download_name &&
                   info.has_value != 0U && near(info.value, 0.35F),
               "determinate progress exposes its accessible value and name"))
    return false;
  float value = 0.0F;
  uint32_t is_determinate = 0U;
  if (!require(plainroot_ui_progress_indicator_get_value_v1(
                   determinate, &value, &is_determinate) ==
                   PLAINROOT_UI_RESULT_OK &&
                   is_determinate == 1U && near(value, 0.35F) &&
                   plainroot_ui_progress_indicator_set_value_v1(
                       determinate, 0.75F) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_progress_indicator_get_value_v1(
                       determinate, &value, &is_determinate) ==
                       PLAINROOT_UI_RESULT_OK &&
                   is_determinate == 1U && near(value, 0.75F) &&
                   plainroot_ui_progress_indicator_set_value_v1(
                       determinate, 1.1F) ==
                       PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "progress values stay normalized and reject invalid input"))
    return false;

  info = {};
  info.struct_size = sizeof(info);
  if (!require(plainroot_ui_widget_accessibility_v1(indeterminate, &info) ==
                   PLAINROOT_UI_RESULT_OK &&
                   info.name_utf8 != nullptr &&
                   std::string(info.name_utf8, info.name_length) ==
                       loading_name &&
                   info.has_value == 0U &&
                   (info.state & PLAINROOT_UI_WIDGET_STATE_BUSY) != 0U,
               "indeterminate progress exposes busy state without a value"))
    return false;

  uint32_t needs_redraw = 0U;
  uint32_t active = 0U;
  if (!require(plainroot_ui_context_advance_animations_v1(
                   ui, 0.25F, &needs_redraw, &active) ==
                   PLAINROOT_UI_RESULT_OK &&
                   needs_redraw == 1U && active == 1U &&
                   plainroot_ui_progress_indicator_set_running_v1(
                       indeterminate, 0U) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_advance_animations_v1(
                       ui, 0.25F, &needs_redraw, &active) ==
                       PLAINROOT_UI_RESULT_OK &&
                   active == 0U &&
                   plainroot_ui_progress_indicator_set_running_v1(
                       indeterminate, 1U) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_advance_animations_v1(
                       ui, 0.25F, &needs_redraw, &active) ==
                       PLAINROOT_UI_RESULT_OK &&
                   needs_redraw == 1U && active == 1U,
               "indeterminate progress can run, pause, and resume"))
    return false;

  theme.base.base.reduced_motion = 1U;
  if (!require(plainroot_ui_context_set_theme_v3(ui, &theme) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_advance_animations_v1(
                       ui, 0.25F, &needs_redraw, &active) ==
                       PLAINROOT_UI_RESULT_OK &&
                   needs_redraw == 0U && active == 0U,
               "reduced motion stops continuous progress animation"))
    return false;

  return require(plainroot_ui_progress_indicator_set_value_v1(
                     indeterminate, 0.6F) == PLAINROOT_UI_RESULT_OK &&
                     plainroot_ui_progress_indicator_get_value_v1(
                         indeterminate, &value, &is_determinate) ==
                         PLAINROOT_UI_RESULT_OK &&
                     is_determinate == 1U && near(value, 0.6F),
                 "progress can switch to a determinate value");
}

}  // namespace

// Exercise semantic paint after a consumer replaces the theme palette.
static bool check_custom_state_palette(uint32_t preset) {
  Context context;
  auto* ui = context.get();
  plainroot_ui_theme_v3 theme{};
  theme.struct_size = sizeof(theme);
  if (!ui || plainroot_ui_theme_default_v3(preset, &theme) != PLAINROOT_UI_RESULT_OK)
    return false;
  const bool light = preset == PLAINROOT_UI_THEME_LIGHT;
  const std::array<float, 4> on_surface = light ? std::array{0.07F, 0.12F, 0.22F, 1.F}
                                                 : std::array{0.94F, 0.98F, 0.90F, 1.F};
  const std::array<float, 4> error = light ? std::array{0.56F, 0.02F, 0.14F, 1.F}
                                            : std::array{1.0F, 0.74F, 0.64F, 1.F};
  std::copy(on_surface.begin(), on_surface.end(), theme.colors[PLAINROOT_UI_COLOR_ON_SURFACE_V3]);
  std::copy(error.begin(), error.end(), theme.colors[PLAINROOT_UI_COLOR_ERROR_V3]);
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* button = plainroot_ui_button_create_v1(ui, "Save", 4, 0, nullptr, nullptr);
  auto* form = plainroot_ui_form_field_create_v1(ui, "Email", 5, nullptr, 0, 2, 0);
  auto* field = plainroot_ui_text_field_create_v1(ui, "", 0, "", 0, 32, 0, nullptr, nullptr);
  if (plainroot_ui_context_set_theme_v3(ui, &theme) != PLAINROOT_UI_RESULT_OK ||
      !add(form, field) || !add(root, button) || !add(root, form) ||
      plainroot_ui_widget_set_enabled_v1(button, 0) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_form_field_set_error_v1(form, "Required", 8) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 390, 844)) return false;
  auto* commands = plainroot_render_command_list_v2_create();
  if (!commands) return false;
  bool disabled_text = false, disabled_face = false, error_text = false, error_outline = false;
  const bool emitted = plainroot_ui_context_emit_v1(ui, commands) == PLAINROOT_UI_RESULT_OK;
  for (size_t i = 0; emitted && i < plainroot_render_command_list_v2_count(commands); ++i) {
    plainroot_render_command_v2 c{};
    c.struct_size = sizeof(c);
    if (!plainroot_render_command_list_v2_get(commands, i, &c)) continue;
    auto matches = [&](const std::array<float, 4>& rgb, float alpha) {
      return near(c.base.color[0], rgb[0]) && near(c.base.color[1], rgb[1]) &&
             near(c.base.color[2], rgb[2]) && near(c.base.color[3], alpha);
    };
    if (c.layout) {
      uint32_t length = 0;
      const char* text = plainroot_render_text_layout_utf8(c.layout, &length);
      std::string_view label(text, length);
      disabled_text |= label == "Save" && matches(on_surface, 0.38F);
      error_text |= label == "Required" && matches(error, 1.F);
    } else if (c.base.type == PLAINROOT_RENDER_COMMAND_RECTANGLE) {
      disabled_face |= matches(on_surface, 0.12F);
      error_outline |= matches(error, 1.F);
    }
  }
  plainroot_render_command_list_v2_destroy(commands);
  return require(emitted && disabled_text && disabled_face && error_text && error_outline,
                 "custom palette supplies disabled content and fill, error message and field outline");
}

static bool clipped_badge_renders_scroll_content() {
  Context context;
  if (!context) return false;
  auto* ui = context.get();
  auto* scroll = plainroot_ui_vertical_scroll_area_create_v1(ui, 180, 80, 0);
  auto* column = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* first = plainroot_ui_label_create_v1(ui, "First", 5, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0);
  auto* second = plainroot_ui_label_create_v1(ui, "Second", 6, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0);
  if (!add(scroll, column) || !add(column, first) || !add(column, second) ||
      plainroot_ui_widget_set_minimum_size_v1(first, 0, 56) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_widget_set_minimum_size_v1(second, 0, 56) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_widget_set_badge_v1(first, PLAINROOT_UI_BADGE_LABEL, "New", 3, "New", 3) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_set_root_v1(ui, scroll) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 180, 80) ||
      plainroot_ui_scroll_area_set_offset_v1(scroll, 0, 25) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 180, 80))
    return false;
  std::unique_ptr<plainroot_render_command_list_v2, decltype(&plainroot_render_command_list_v2_destroy)>
      commands(plainroot_render_command_list_v2_create(), plainroot_render_command_list_v2_destroy);
  return require(commands && plainroot_ui_context_emit_v1(ui, commands.get()) == PLAINROOT_UI_RESULT_OK,
                 "a badge scrolled out of view does not prevent its visible row from rendering");
}

int main() {
  for (auto preset : {PLAINROOT_UI_THEME_LIGHT, PLAINROOT_UI_THEME_DARK, PLAINROOT_UI_THEME_HIGH_CONTRAST})
    if (!check_custom_state_palette(preset)) return 1;
  if (!clipped_badge_renders_scroll_content()) return 1;
  Context context;
  if (!require(static_cast<bool>(context), "UI context creation")) return 1;
  auto* ui = context.get();
  CallbackState callbacks;
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 5, 0);
  auto* button = plainroot_ui_button_create_v1(
      ui, "Apply", 5, 0, button_activated, &callbacks);
  auto* text_field = plainroot_ui_text_field_create_v1(
      ui, "seed", 4, "Name", 4, 32, 0, value_changed, &callbacks);
  constexpr char initial_text[] = "line one\nline two\nline three\nline four";
  constexpr size_t text_end = sizeof(initial_text) - 1;
  auto* text_area = plainroot_ui_text_area_create_v1(
      ui, initial_text, text_end,
      "Notes", 5, 512, 2, 0, value_changed, &callbacks);
  auto* checkbox = plainroot_ui_checkbox_create_v1(
      ui, "Enable", 6, 0, 0, value_changed, &callbacks);
  auto* toggle = plainroot_ui_switch_create_v1(
      ui, "Visible", 7, 1, 0, value_changed, &callbacks);
  auto* radio = plainroot_ui_radio_group_create_v1(ui, 3, 0, value_changed,
                                                  &callbacks);
  auto* radio_one = plainroot_ui_radio_button_create_v1(ui, "First", 5, 11, 0);
  auto* radio_two = plainroot_ui_radio_button_create_v1(ui, "Second", 6, 12, 0);
  auto* list = plainroot_ui_list_box_create_v1(ui, 3, 0, value_changed,
                                              &callbacks);
  auto* option_one = plainroot_ui_list_box_option_create_v1(ui, "Alpha", 5, 1, 0);
  auto* option_two = plainroot_ui_list_box_option_create_v1(ui, "Beta", 4, 2, 0);
  auto* slider = plainroot_ui_slider_create_v1(
      ui, "Volume", 6, 0, 10, 2, 4, 0, value_changed, &callbacks);
  auto* stepper = plainroot_ui_number_stepper_create_v1(
      ui, "Count", 5, 0, 20, 1, 3, 0, value_changed, &callbacks);
  auto* search = plainroot_ui_search_field_create_v1(
      ui, "", 0, "Search", 6, 64, 0, value_changed, &callbacks);
  auto* password = plainroot_ui_password_field_create_v1(
      ui, "hidden", 6, "Password", 8, 64, 0, value_changed, &callbacks);
  auto* form = plainroot_ui_form_field_create_v1(
      ui, "Email", 5, "For account notices", 19, 2, 0);
  auto* form_input = plainroot_ui_text_field_create_v1(
      ui, "a@example.test",
      static_cast<uint32_t>(std::strlen("a@example.test")), "", 0, 128, 0,
      nullptr, nullptr);
  auto* image = plainroot_ui_image_create_v1(
      ui, 0, 64, 48, 48, 32, PLAINROOT_UI_IMAGE_FIT_CONTAIN,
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
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 420, 1800)) return 1;

  const plainroot_ui_widget* accessibility_root = nullptr;
  const plainroot_ui_widget* first_accessible_child = nullptr;
  size_t accessible_child_count = 0;
  uint64_t root_node_id = 0;
  uint64_t button_node_id = 0;
  uint64_t checkbox_node_id = 0;
  if (!require(plainroot_ui_context_get_accessibility_root_v1(
                   ui, &accessibility_root) == PLAINROOT_UI_RESULT_OK &&
                   accessibility_root == root,
               "accessibility exposes the context root") ||
      !require(plainroot_ui_widget_get_accessibility_id_v1(
                   root, &root_node_id) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_widget_get_accessibility_id_v1(
                       button, &button_node_id) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_widget_get_accessibility_id_v1(
                       checkbox, &checkbox_node_id) == PLAINROOT_UI_RESULT_OK &&
                   root_node_id != 0 && button_node_id != 0 &&
                   checkbox_node_id != 0 && root_node_id != button_node_id,
               "accessibility node IDs are nonzero and distinct") ||
      !require(plainroot_ui_widget_accessibility_child_count_v1(
                   root, &accessible_child_count) == PLAINROOT_UI_RESULT_OK &&
                   accessible_child_count != 0 &&
                   plainroot_ui_widget_accessibility_child_at_v1(
                       root, 0, &first_accessible_child) ==
                       PLAINROOT_UI_RESULT_OK &&
                   first_accessible_child == button,
               "accessibility traverses ordered direct children")) return 1;
  if (!drain_accessibility_events(ui)) return 1;

  if (!check_role(button, PLAINROOT_UI_WIDGET_BUTTON, "Apply") ||
      !check_role(text_field, PLAINROOT_UI_WIDGET_TEXT_FIELD, "seed") ||
      !check_role(text_area, PLAINROOT_UI_WIDGET_TEXT_AREA) ||
      !check_role(checkbox, PLAINROOT_UI_WIDGET_CHECKBOX, "Enable") ||
      !check_role(toggle, PLAINROOT_UI_WIDGET_SWITCH, "Visible") ||
      !check_role(radio, PLAINROOT_UI_WIDGET_RADIO_GROUP) ||
      !check_role(list, PLAINROOT_UI_WIDGET_LIST_BOX) ||
      !check_role(slider, PLAINROOT_UI_WIDGET_SLIDER, "Volume") ||
      !check_role(stepper, PLAINROOT_UI_WIDGET_NUMBER_STEPPER, "Count") ||
      !check_role(search, PLAINROOT_UI_WIDGET_TEXT_FIELD) ||
      !check_role(password, PLAINROOT_UI_WIDGET_TEXT_FIELD) ||
      !check_role(image, PLAINROOT_UI_WIDGET_IMAGE, "Preview") ||
      !check_role(form_input, PLAINROOT_UI_WIDGET_TEXT_FIELD, "Email")) return 1;

  plainroot_ui_accessibility_info_v1 slider_accessibility{};
  slider_accessibility.struct_size = sizeof(slider_accessibility);
  if (!require(plainroot_ui_widget_accessibility_v1(
                   slider, &slider_accessibility) == PLAINROOT_UI_RESULT_OK &&
                   slider_accessibility.has_value != 0U &&
                   near(slider_accessibility.value, 4.0F),
               "slider exposes its current numeric accessibility value"))
    return 1;

  uint32_t checked = 99;
  if (!require(plainroot_ui_checkbox_get_checked_v1(checkbox, &checked) ==
                   PLAINROOT_UI_RESULT_OK && checked == 0,
               "checkbox initial value") ||
      plainroot_ui_checkbox_set_checked_v1(checkbox, 1) != PLAINROOT_UI_RESULT_OK ||
      !require(plainroot_ui_checkbox_get_checked_v1(checkbox, &checked) ==
                   PLAINROOT_UI_RESULT_OK && checked == 1,
               "checkbox value can be changed") ||
      plainroot_ui_switch_get_checked_v1(toggle, &checked) !=
          PLAINROOT_UI_RESULT_OK ||
      !require(checked == 1, "switch initial value") ||
      plainroot_ui_switch_set_checked_v1(toggle, 0) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_switch_get_checked_v1(toggle, &checked) !=
          PLAINROOT_UI_RESULT_OK ||
      !require(checked == 0, "switch value can be changed")) return 1;

  int32_t selected = 0;
  uint32_t has_selected = 0;
  if (plainroot_ui_radio_group_set_value_v1(radio, 12) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_radio_group_get_value_v1(radio, &selected, &has_selected) !=
          PLAINROOT_UI_RESULT_OK ||
      !require(has_selected == 1 && selected == 12,
               "radio group selects an attached option") ||
      plainroot_ui_list_box_set_value_v1(list, 2) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_list_box_get_value_v1(list, &selected, &has_selected) !=
          PLAINROOT_UI_RESULT_OK ||
      !require(has_selected == 1 && selected == 2,
               "list box selects an attached option")) return 1;

  double number = 0;
  if (plainroot_ui_slider_set_value_v1(slider, 7.1) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_slider_get_value_v1(slider, &number) != PLAINROOT_UI_RESULT_OK ||
      !require(std::abs(number - 8.0) < 0.001,
               "slider clamps and snaps to step") ||
      plainroot_ui_widget_accessibility_v1(slider, &slider_accessibility) !=
          PLAINROOT_UI_RESULT_OK ||
      !require(slider_accessibility.has_value != 0U &&
                   near(slider_accessibility.value, 8.0F),
               "slider accessibility value follows control changes") ||
      plainroot_ui_slider_set_value_v1(slider, 50) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_slider_get_value_v1(slider, &number) != PLAINROOT_UI_RESULT_OK ||
      !require(std::abs(number - 10.0) < 0.001, "slider clamps maximum") ||
      plainroot_ui_number_stepper_set_value_v1(stepper, 5) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_number_stepper_get_value_v1(stepper, &number) !=
          PLAINROOT_UI_RESULT_OK ||
      !require(std::abs(number - 5.0) < 0.001,
               "numeric stepper reads and writes its value")) return 1;
  plainroot_ui_accessibility_info_v1 stepper_accessibility{};
  stepper_accessibility.struct_size = sizeof(stepper_accessibility);
  if (!require(plainroot_ui_widget_accessibility_v1(
                   stepper, &stepper_accessibility) ==
                       PLAINROOT_UI_RESULT_OK &&
                   stepper_accessibility.has_value != 0U &&
                   near(stepper_accessibility.value, 5.0F),
               "numeric stepper exposes its current accessibility value"))
    return 1;

  if (plainroot_ui_form_field_set_error_v1(form, "Required", 8) !=
          PLAINROOT_UI_RESULT_OK ||
      !require(check_role(form_input, PLAINROOT_UI_WIDGET_TEXT_FIELD, "Email"),
               "form error does not lose field labeling") ||
      plainroot_ui_form_field_set_error_v1(form, "", 0) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_image_set_resource_v1(image, 42, 64, 64) !=
          PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 420, 1800)) return 1;
  plainroot_ui_accessibility_info_v1 field_info{};
  field_info.struct_size = sizeof(field_info);
  if (!require(plainroot_ui_widget_accessibility_v1(form_input, &field_info) ==
                   PLAINROOT_UI_RESULT_OK,
               "form field accessibility can be queried") ||
      !require((field_info.state & PLAINROOT_UI_WIDGET_STATE_INVALID) == 0,
               "clearing a form error clears the invalid state")) return 1;

  if (!click(ui, button) || callbacks.button_activations != 1) return 1;
  auto activate = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_ENTER);
  if (plainroot_ui_context_handle_event_v1(ui, &activate) !=
          PLAINROOT_UI_RESULT_OK ||
      !require(callbacks.button_activations == 2,
               "focused button activates from the keyboard") ||
      !require(click(ui, checkbox), "checkbox accepts pointer activation"))
    return 1;
  if (!require(plainroot_ui_checkbox_get_checked_v1(checkbox, &checked) ==
                   PLAINROOT_UI_RESULT_OK && checked == 0,
               "checkbox toggles through pointer activation")) return 1;

  if (!require(plainroot_ui_widget_accessibility_perform_action_v1(
                   button, PLAINROOT_UI_ACCESSIBILITY_ACTION_DEFAULT) ==
                   PLAINROOT_UI_RESULT_OK &&
                   callbacks.button_activations == 3,
               "accessible default action invokes the button") ||
      !require(plainroot_ui_widget_accessibility_perform_action_v1(
                   checkbox, PLAINROOT_UI_ACCESSIBILITY_ACTION_DEFAULT) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_checkbox_get_checked_v1(checkbox, &checked) ==
                       PLAINROOT_UI_RESULT_OK && checked == 1,
               "accessible default action toggles a checkbox") ||
      !require(plainroot_ui_widget_accessibility_perform_action_v1(
                   slider, PLAINROOT_UI_ACCESSIBILITY_ACTION_DECREMENT) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_slider_get_value_v1(slider, &number) ==
                       PLAINROOT_UI_RESULT_OK &&
                   std::abs(number - 8.0) < 0.001,
               "accessible decrement adjusts a range control") ||
      plainroot_ui_widget_accessibility_v1(slider, &slider_accessibility) !=
          PLAINROOT_UI_RESULT_OK ||
      !require(slider_accessibility.has_value != 0U &&
                   near(slider_accessibility.value, 8.0F),
               "accessible slider value updates after keyboard adjustment") ||
      !require(plainroot_ui_widget_accessibility_perform_action_v1(
                   root, PLAINROOT_UI_ACCESSIBILITY_ACTION_DEFAULT) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "unsupported accessible actions are rejected") ||
      !require(plainroot_ui_widget_accessibility_perform_action_v1(
                   text_field, PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS) ==
                   PLAINROOT_UI_RESULT_OK,
               "accessible focus action focuses an editable control")) return 1;
  plainroot_ui_accessibility_info_v1 focused_info{};
  focused_info.struct_size = sizeof(focused_info);
  if (!require(plainroot_ui_widget_accessibility_v1(text_field, &focused_info) ==
                   PLAINROOT_UI_RESULT_OK &&
                   (focused_info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) != 0,
               "accessible focus is reflected in the widget state")) return 1;

  bool got_checkbox_value_event = false;
  bool got_focus_event = false;
  plainroot_ui_accessibility_event_v1 accessibility_event{};
  accessibility_event.struct_size = sizeof(accessibility_event);
  while (plainroot_ui_context_next_accessibility_event_v1(
             ui, &accessibility_event) == PLAINROOT_UI_RESULT_OK &&
         accessibility_event.changes != 0) {
    got_checkbox_value_event = got_checkbox_value_event ||
        (accessibility_event.node_id == checkbox_node_id &&
         (accessibility_event.changes &
          (PLAINROOT_UI_ACCESSIBILITY_CHANGE_VALUE |
           PLAINROOT_UI_ACCESSIBILITY_CHANGE_STATE)) != 0);
    got_focus_event = got_focus_event ||
        (accessibility_event.node_id == button_node_id &&
         (accessibility_event.changes &
          PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS) != 0);
  }
  if (!require(got_checkbox_value_event,
               "accessible value actions queue state and value changes") ||
      !require(got_focus_event,
               "focus changes are queued for the focused node") ||
      !require(plainroot_ui_context_announce_accessibility_v1(
                   ui, button, "Saved", 5,
                   PLAINROOT_UI_ACCESSIBILITY_ANNOUNCEMENT_POLITE) ==
                   PLAINROOT_UI_RESULT_OK,
               "applications can queue an accessibility announcement"))
    return 1;
  accessibility_event = {};
  accessibility_event.struct_size = sizeof(accessibility_event);
  if (!require(plainroot_ui_context_next_accessibility_event_v1(
                   ui, &accessibility_event) == PLAINROOT_UI_RESULT_OK &&
                   accessibility_event.node_id == button_node_id &&
                   accessibility_event.changes ==
                       PLAINROOT_UI_ACCESSIBILITY_CHANGE_ANNOUNCEMENT &&
                   accessibility_event.priority ==
                       PLAINROOT_UI_ACCESSIBILITY_ANNOUNCEMENT_POLITE &&
                   accessibility_event.message_utf8 != nullptr &&
                   std::string(accessibility_event.message_utf8,
                               accessibility_event.message_length) == "Saved",
               "queued announcements preserve source, priority, and text"))
    return 1;

  if (!layout(ui, 0, 0, 420, 1800)) return 1;
  const auto field_bounds = bounds(text_field);
  auto down = event(PLAINROOT_UI_EVENT_POINTER_DOWN,
                    field_bounds.x + field_bounds.width / 2,
                    field_bounds.y + field_bounds.height / 2);
  auto up = event(PLAINROOT_UI_EVENT_POINTER_UP, down.x, down.y);
  if (!require(plainroot_ui_context_handle_event_v1(ui, &down) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_handle_event_v1(ui, &up) ==
                   PLAINROOT_UI_RESULT_OK,
               "text field receives focus") ||
      plainroot_ui_context_insert_text_v1(ui, "!", 1) != PLAINROOT_UI_RESULT_OK)
    return 1;
  const char* text = nullptr;
  uint32_t text_length = 0;
  if (plainroot_ui_text_field_get_text_v1(text_field, &text, &text_length) !=
          PLAINROOT_UI_RESULT_OK ||
      !require(std::string(text, text_length) == "seed!",
               "focused text field accepts inserted text") ||
      !require(callbacks.value_changes > 0,
               "value changes notify the caller") ||
      !layout(ui, 0, 0, 420, 1800)) return 1;

  const auto area_bounds = bounds(text_area);
  down = event(PLAINROOT_UI_EVENT_POINTER_DOWN,
               area_bounds.x + area_bounds.width / 2,
               area_bounds.y + area_bounds.height / 2);
  up = event(PLAINROOT_UI_EVENT_POINTER_UP, down.x, down.y);
  if (!require(plainroot_ui_context_handle_event_v1(ui, &down) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_handle_event_v1(ui, &up) ==
                   PLAINROOT_UI_RESULT_OK,
               "textarea receives focus") ||
      !require(plainroot_ui_text_area_set_selection_v1(text_area, text_end, text_end) ==
                   PLAINROOT_UI_RESULT_OK,
               "places the caret at the end of the textarea") ||
      !require(plainroot_ui_context_insert_text_v1(ui, "\nnew line", 9) ==
                   PLAINROOT_UI_RESULT_OK,
               "textarea accepts inserted text") ||
      !require(plainroot_ui_text_field_get_text_v1(text_area, &text, &text_length) ==
                   PLAINROOT_UI_RESULT_OK,
               "textarea value can be read") ||
      !require(std::string(text, text_length) == std::string(initial_text) + "\nnew line",
               "multiline editor accepts newline text") ||
      !layout(ui, 0, 0, 420, 1800)) return 1;

  auto* commands = plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr, "render command list creation") ||
      plainroot_ui_context_emit_v1(ui, commands) != PLAINROOT_UI_RESULT_OK ||
      !require(plainroot_render_command_list_v2_count(commands) > 0,
               "controls emit render commands")) {
    plainroot_render_command_list_v2_destroy(commands);
    return 1;
  }
  bool emitted_image = false;
  const size_t command_count = plainroot_render_command_list_v2_count(commands);
  for (size_t index = 0; index < command_count; ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, index, &command) == 1 &&
        command.base.type == PLAINROOT_RENDER_COMMAND_IMAGE &&
        command.image_id == 42)
      emitted_image = true;
  }
  if (!require(emitted_image, "image widget emits its runtime resource")) {
    plainroot_render_command_list_v2_destroy(commands);
    return 1;
  }
  plainroot_render_command_list_v2_destroy(commands);

  auto* scroll = plainroot_ui_scroll_area_create_v1(ui, 180, 80, 0);
  auto* content = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 4, 0);
  if (!require(scroll != nullptr && content != nullptr,
               "creates a scroll area and content") || !add(scroll, content))
    return 1;
  for (int index = 0; index < 8; ++index) {
    const std::string label = "Scrollable row " + std::to_string(index);
    auto* row = plainroot_ui_label_create_v1(
        ui, label.data(), static_cast<uint32_t>(label.size()),
        PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0);
    if (!add(content, row)) return 1;
  }
  if (!require(plainroot_ui_context_set_root_v1(ui, scroll) ==
                   PLAINROOT_UI_RESULT_OK,
               "scroll area can become root") ||
      !layout(ui, 0, 0, 180, 80) ||
      !require(plainroot_ui_scroll_area_set_offset_v1(scroll, 0, 25) ==
                   PLAINROOT_UI_RESULT_OK,
               "scroll offset can be set")) return 1;
  float scroll_x = 0;
  float scroll_y = 0;
  if (!require(plainroot_ui_scroll_area_get_offset_v1(scroll, &scroll_x, &scroll_y) ==
                   PLAINROOT_UI_RESULT_OK,
               "scroll offset can be read") ||
      !require(near(scroll_x, 0) && near(scroll_y, 25),
               "scroll area stores a bounded offset") ||
      !layout(ui, 0, 0, 180, 80) ||
      !require(plainroot_ui_context_handle_scroll_v1(ui, 90, 40, 0, 25) ==
                   PLAINROOT_UI_RESULT_OK,
               "wheel event reaches scroll area") ||
      !require(plainroot_ui_scroll_area_get_offset_v1(scroll, &scroll_x, &scroll_y) ==
                   PLAINROOT_UI_RESULT_OK,
               "wheel-adjusted offset can be read") ||
      !require(scroll_y > 25, "pointer wheel input scrolls the content"))
    return 1;

  PathCallbackState path_callback;
  if (!require(plainroot_ui_widget_set_render_callback_v1(
                   content, emit_custom_path, &path_callback) ==
                   PLAINROOT_UI_RESULT_OK,
               "attaches a custom path renderer to scroll content") ||
      !layout(ui, 0, 0, 180, 80))
    return 1;
  auto* scroll_commands = plainroot_render_command_list_v2_create();
  if (!require(scroll_commands != nullptr,
               "creates commands for a scroll-clipped path") ||
      !require(plainroot_ui_context_emit_v1(ui, scroll_commands) ==
                   PLAINROOT_UI_RESULT_OK && path_callback.calls == 1,
               "custom path renders through the scroll area")) {
    plainroot_render_command_list_v2_destroy(scroll_commands);
    return 1;
  }
  bool found_clipped_path = false;
  const auto viewport = bounds(scroll);
  for (size_t index = 0;
       index < plainroot_render_command_list_v2_count(scroll_commands);
       ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (!plainroot_render_command_list_v2_get(scroll_commands, index,
                                             &command) ||
        command.base.type != PLAINROOT_RENDER_COMMAND_PATH_FILL)
      continue;
    found_clipped_path = command.base.has_clip == 1 &&
        command.base.spectrum_count == 28 &&
        command.base.clip_x >= viewport.x &&
        command.base.clip_y >= viewport.y &&
        command.base.clip_x + command.base.clip_width <=
            viewport.x + viewport.width &&
        command.base.clip_y + command.base.clip_height <=
            viewport.y + viewport.height &&
        plainroot_render_command_v2_validate(&command) == 1;
  }
  plainroot_render_command_list_v2_destroy(scroll_commands);
  if (!require(found_clipped_path,
               "path payload survives UI emission and is clipped to scroll viewport"))
    return 1;

  PathCallbackState transform_callback;
  if (!require(plainroot_ui_widget_set_render_callback_v1(
                   content, emit_custom_transform, &transform_callback) ==
                   PLAINROOT_UI_RESULT_OK,
               "attaches a custom transform renderer to scroll content") ||
      !layout(ui, 0, 0, 180, 80))
    return 1;
  scroll_commands = plainroot_render_command_list_v2_create();
  if (!require(scroll_commands != nullptr,
               "creates commands for a scroll-clipped transform"))
    return 1;
  const auto transform_result = plainroot_ui_context_emit_v1(ui, scroll_commands);
  if (!require(transform_result == PLAINROOT_UI_RESULT_OK &&
                   transform_callback.calls == 1,
               "custom transform renders through the scroll area")) {
    plainroot_render_command_list_v2_destroy(scroll_commands);
    return 1;
  }
  bool found_transform_push = false;
  bool found_transform_pop = false;
  bool found_clipped_transform_draw = false;
  for (size_t index = 0;
       index < plainroot_render_command_list_v2_count(scroll_commands);
       ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (!plainroot_render_command_list_v2_get(scroll_commands, index,
                                             &command))
      continue;
    if (command.base.type == PLAINROOT_RENDER_COMMAND_PUSH_TRANSFORM) {
      found_transform_push = command.base.has_clip == 0 &&
          plainroot_render_command_v2_validate(&command) == 1;
    } else if (command.base.type == PLAINROOT_RENDER_COMMAND_POP_TRANSFORM) {
      found_transform_pop = command.base.has_clip == 0 &&
          plainroot_render_command_v2_validate(&command) == 1;
    } else if (command.base.type == PLAINROOT_RENDER_COMMAND_RECTANGLE) {
      found_clipped_transform_draw |= command.base.width == 20.0F &&
          command.base.height == 20.0F && command.base.has_clip == 1 &&
          command.base.clip_x >= viewport.x &&
          command.base.clip_y >= viewport.y &&
          command.base.clip_x + command.base.clip_width <=
              viewport.x + viewport.width &&
          command.base.clip_y + command.base.clip_height <=
              viewport.y + viewport.height;
    }
  }
  plainroot_render_command_list_v2_destroy(scroll_commands);
  if (!require(found_transform_push && found_transform_pop &&
                   found_clipped_transform_draw,
               "transform scopes stay unclipped while drawing keeps widget clip"))
    return 1;

  auto* vertical_scroll = plainroot_ui_vertical_scroll_area_create_v1(
      ui, 180, 80, 0);
  auto* wide_content = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 4, 0);
  if (!require(vertical_scroll != nullptr && wide_content != nullptr,
               "creates a vertical-only scroll area and content") ||
      !add(vertical_scroll, wide_content))
    return 1;
  const std::string wide_label(80, 'W');
  auto* wide_row = plainroot_ui_label_create_v1(
      ui, wide_label.data(), static_cast<uint32_t>(wide_label.size()),
      PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0);
  if (!add(wide_content, wide_row)) return 1;
  for (int index = 0; index < 8; ++index) {
    const std::string label = "Vertical row " + std::to_string(index);
    auto* row = plainroot_ui_label_create_v1(
        ui, label.data(), static_cast<uint32_t>(label.size()),
        PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0);
    if (!add(wide_content, row)) return 1;
  }
  if (!require(plainroot_ui_context_set_root_v1(ui, vertical_scroll) ==
                   PLAINROOT_UI_RESULT_OK,
               "vertical-only scroll area can become root") ||
      !layout(ui, 0, 0, 180, 80))
    return 1;
  const auto constrained_content = bounds(wide_content);
  if (!require(near(constrained_content.width, 170.0F),
               "vertical-only scrolling reserves its bar and clips horizontal overflow") ||
      !require(plainroot_ui_scroll_area_set_offset_v1(
                   vertical_scroll, 24.0F, 20.0F) == PLAINROOT_UI_RESULT_OK,
               "vertical-only scroll offset can be set") ||
      !layout(ui, 0, 0, 180, 80) ||
      !require(plainroot_ui_scroll_area_get_offset_v1(
                   vertical_scroll, &scroll_x, &scroll_y) ==
                   PLAINROOT_UI_RESULT_OK,
               "vertical-only scroll offset can be read") ||
      !require(near(scroll_x, 0.0F) && near(scroll_y, 20.0F),
               "vertical-only scrolling never keeps a horizontal offset"))
    return 1;

  if (!drain_accessibility_events(ui)) return 1;
  auto* snackbar = plainroot_ui_snackbar_create_v1(
      ui, "File saved", 10, nullptr, 0, nullptr, nullptr);
  if (!require(snackbar != nullptr,
               "creates a snackbar for accessibility announcement coverage") ||
      !drain_accessibility_events(ui) ||
      !require(plainroot_ui_context_show_snackbar_v1(ui, snackbar) ==
                   PLAINROOT_UI_RESULT_OK,
               "shows a snackbar in the UI context"))
    return 1;
  plainroot_ui_accessibility_info_v1 snackbar_info{};
  snackbar_info.struct_size = sizeof(snackbar_info);
  uint64_t snackbar_node_id = 0;
  if (!require(plainroot_ui_widget_accessibility_v1(snackbar, &snackbar_info) ==
                   PLAINROOT_UI_RESULT_OK,
               "reads the snackbar accessibility node") ||
      !require(plainroot_ui_widget_get_accessibility_id_v1(
                   snackbar, &snackbar_node_id) == PLAINROOT_UI_RESULT_OK,
               "reads the snackbar node identifier"))
    return 1;
  const auto announcement_result =
      plainroot_ui_context_next_accessibility_event_v1(ui, &accessibility_event);
  const std::string announcement_text = accessibility_event.message_utf8 == nullptr
      ? std::string{} : std::string(accessibility_event.message_utf8,
                                    accessibility_event.message_length);
  if (announcement_result != PLAINROOT_UI_RESULT_OK ||
      accessibility_event.node_id != snackbar_node_id ||
      accessibility_event.changes !=
          PLAINROOT_UI_ACCESSIBILITY_CHANGE_ANNOUNCEMENT ||
      accessibility_event.priority !=
          PLAINROOT_UI_ACCESSIBILITY_ANNOUNCEMENT_POLITE ||
      announcement_text != "File saved") {
    std::cerr << "snackbar event: result=" << announcement_result
              << " id=" << accessibility_event.node_id
              << " expected=" << snackbar_node_id
              << " changes=" << accessibility_event.changes
              << " priority=" << accessibility_event.priority
              << " message='" << announcement_text << "'\n";
    require(false,
            "showing a snackbar queues a polite announcement with its message");
    return 1;
  }
  if (!require(plainroot_ui_context_show_snackbar_v1(ui, snackbar) ==
                   PLAINROOT_UI_RESULT_OK,
               "can refresh the active snackbar") ||
      !require(plainroot_ui_context_next_accessibility_event_v1(
                   ui, &accessibility_event) == PLAINROOT_UI_RESULT_OK &&
                   accessibility_event.changes == 0U,
               "refreshing the same snackbar does not announce it twice"))
    return 1;

  plainroot_ui_event_v1 escape{};
  escape.struct_size = sizeof(escape);
  escape.type = PLAINROOT_UI_EVENT_KEY_DOWN;
  escape.key = PLAINROOT_UI_KEY_ESCAPE;
  uint8_t escape_handled = 0U;
  if (!require(plainroot_ui_context_handle_event_v2(
                   ui, &escape, &escape_handled) == PLAINROOT_UI_RESULT_OK &&
                   escape_handled == 1U,
               "Escape dismisses an active snackbar") ||
      !require(plainroot_ui_context_show_snackbar_v1(ui, snackbar) ==
                   PLAINROOT_UI_RESULT_OK,
               "a dismissed snackbar can be shown again"))
    return 1;
  accessibility_event = {};
  accessibility_event.struct_size = sizeof(accessibility_event);
  if (!require(plainroot_ui_context_next_accessibility_event_v1(
                   ui, &accessibility_event) == PLAINROOT_UI_RESULT_OK &&
                   accessibility_event.changes ==
                       PLAINROOT_UI_ACCESSIBILITY_CHANGE_ANNOUNCEMENT &&
                   accessibility_event.priority ==
                       PLAINROOT_UI_ACCESSIBILITY_ANNOUNCEMENT_POLITE,
               "showing a snackbar after Escape announces it again"))
    return 1;

  CallbackState snackbar_action_state{};
  constexpr char undo_label[] = "Undo";
  auto* action_snackbar = plainroot_ui_snackbar_create_v1(
      ui, "Profile saved", 13, undo_label, sizeof(undo_label) - 1U,
      button_activated, &snackbar_action_state);
  if (!require(action_snackbar != nullptr,
               "creates a snackbar with an action") ||
      !drain_accessibility_events(ui) ||
      !require(plainroot_ui_context_show_snackbar_v1(ui, action_snackbar) ==
                   PLAINROOT_UI_RESULT_OK,
               "shows the snackbar with an action") ||
      !layout(ui, 0, 0, 420, 1800))
    return 1;
  const plainroot_ui_widget* action_button = nullptr;
  if (!require(plainroot_ui_widget_accessibility_child_at_v1(
                   action_snackbar, 1U, &action_button) ==
                   PLAINROOT_UI_RESULT_OK && action_button != nullptr,
               "finds the snackbar action button") ||
      !click(ui, const_cast<plainroot_ui_widget*>(action_button)) ||
      !require(snackbar_action_state.button_activations == 1,
               "activating the snackbar action invokes its callback"))
    return 1;

  if (!progress_accessibility_and_motion() || !icon_button_with_runtime_image() ||
      !selection_tile_behavior() || !pointer_click_gestures())
    return 1;

  std::cout << "UI widget and control tests passed\n";
  return 0;
}
