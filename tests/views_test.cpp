#include "test_support.hpp"

using namespace ui_test;

namespace {

bool send(plainroot_ui_context* context, uint32_t type, float x, float y,
          uint32_t key = 0) {
  auto input = event(type, x, y, key);
  const auto result = plainroot_ui_context_handle_event_v1(context, &input);
  if (result != PLAINROOT_UI_RESULT_OK)
    std::cerr << "event type=" << type << " key=" << key
              << " returned=" << result << '\n';
  return require(result == PLAINROOT_UI_RESULT_OK,
                 "view input event succeeds");
}

bool generic_switcher(plainroot_ui_context* ui) {
  auto* switcher = plainroot_ui_view_switcher_create_v1(ui, 0.0F);
  auto* first = plainroot_ui_button_create_v1(ui, "First view", 10, 0.0F,
                                             nullptr, nullptr);
  auto* second = plainroot_ui_button_create_v1(ui, "Second view", 11, 0.0F,
                                              nullptr, nullptr);
  if (!require(switcher && first && second, "creates switcher and views") ||
      !add(switcher, first) || !add(switcher, second) ||
      plainroot_ui_context_set_root_v1(ui, switcher) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 480.0F, 320.0F))
    return false;

  uint32_t index = 99;
  const auto first_bounds = bounds(first);
  const auto hidden_bounds = bounds(second);
  if (!require(plainroot_ui_view_switcher_get_active_v1(switcher, &index) ==
                   PLAINROOT_UI_RESULT_OK && index == 0,
               "switcher initially selects the first child") ||
      !require(first_bounds.width > 0.0F && hidden_bounds.width == 0.0F &&
                   hidden_bounds.height == 0.0F,
               "inactive view receives empty bounds") ||
      !require(plainroot_ui_view_switcher_set_active_v1(switcher, 4) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "switcher rejects an out-of-range view"))
    return false;
  if (plainroot_ui_view_switcher_set_active_v1(switcher, 1) !=
          PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 480.0F, 320.0F))
    return false;
  index = 99;
  return require(plainroot_ui_view_switcher_get_active_v1(switcher, &index) ==
                     PLAINROOT_UI_RESULT_OK && index == 1 &&
                     bounds(first).width == 0.0F &&
                     bounds(second).width > 0.0F,
                 "switcher changes its active view");
}

bool tabs_container(plainroot_ui_context* ui) {
  auto* tabs = plainroot_ui_tabs_create_v1(ui, 0.0F);
  auto* settings = plainroot_ui_tab_create_v1(ui, "Settings", 8);
  auto* about = plainroot_ui_tab_create_v1(ui, "About", 5);
  auto* settings_content = plainroot_ui_button_create_v1(
      ui, "Settings action", 15, 0.0F, nullptr, nullptr);
  auto* about_content = plainroot_ui_button_create_v1(
      ui, "About action", 12, 0.0F, nullptr, nullptr);
  if (!require(tabs && settings && about && settings_content && about_content,
               "creates tabs, pages, and controls") ||
      !add(settings, settings_content) || !add(about, about_content) ||
      !add(tabs, settings) || !add(tabs, about) ||
      plainroot_ui_context_set_root_v1(ui, tabs) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 500.0F, 320.0F))
    return false;

  plainroot_ui_accessibility_info_v1 info{};
  info.struct_size = sizeof(info);
  if (!require(plainroot_ui_widget_accessibility_v1(settings, &info) ==
                   PLAINROOT_UI_RESULT_OK &&
                   (info.state & PLAINROOT_UI_WIDGET_STATE_SELECTED) != 0 &&
                   std::string(info.name_utf8, info.name_length) == "Settings",
               "active tab exposes its label and selected state") ||
      !require(bounds(settings_content).height > 0.0F &&
                   bounds(about_content).height == 0.0F,
               "only the active tab page is laid out"))
    return false;

  if (plainroot_ui_tabs_set_active_v1(tabs, 1) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 500.0F, 320.0F))
    return false;
  uint32_t index = 99;
  if (!require(plainroot_ui_tabs_get_active_v1(tabs, &index) ==
                   PLAINROOT_UI_RESULT_OK && index == 1,
               "applications can select the active tab"))
    return false;
  if (plainroot_ui_tabs_set_active_v1(tabs, 0) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 500.0F, 320.0F))
    return false;

  const auto strip = bounds(tabs);
  if (!send(ui, PLAINROOT_UI_EVENT_POINTER_DOWN,
            strip.x + strip.width * 0.75F, strip.y + 2.0F) ||
      !send(ui, PLAINROOT_UI_EVENT_POINTER_UP,
            strip.x + strip.width * 0.75F, strip.y + 2.0F) ||
      !layout(ui, 0.0F, 0.0F, 500.0F, 320.0F))
    return false;
  index = 99;
  if (!require(plainroot_ui_tabs_get_active_v1(tabs, &index) ==
                   PLAINROOT_UI_RESULT_OK && index == 1 &&
                   bounds(settings_content).height == 0.0F &&
                   bounds(about_content).height > 0.0F,
               "pointer selects a tab and exposes its page"))
    return false;

  if (!send(ui, PLAINROOT_UI_EVENT_KEY_DOWN, 0.0F, 0.0F, PLAINROOT_UI_KEY_RIGHT))
    return false;
  if (!require(plainroot_ui_tabs_get_active_v1(tabs, &index) ==
                   PLAINROOT_UI_RESULT_OK && index == 0,
               "focused tabs wrap to the next tab with Right"))
    return false;
  if (!layout(ui, 0.0F, 0.0F, 500.0F, 320.0F)) return false;

  if (!send(ui, PLAINROOT_UI_EVENT_KEY_DOWN, 0.0F, 0.0F, PLAINROOT_UI_KEY_TAB))
    return false;

  info = {};
  info.struct_size = sizeof(info);
  return require(plainroot_ui_widget_accessibility_v1(about, &info) ==
                     PLAINROOT_UI_RESULT_OK &&
                     (info.state & PLAINROOT_UI_WIDGET_STATE_SELECTED) == 0 &&
                     plainroot_ui_widget_accessibility_v1(settings_content,
                                                        &info) ==
                         PLAINROOT_UI_RESULT_OK &&
                     (info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) != 0,
                 "Tab moves focus into the active page");
}

bool nested_tabs_layout(plainroot_ui_context* ui) {
  auto* scroll = plainroot_ui_scroll_area_create_v1(ui, 0.0F, 0.0F, 1.0F);
  auto* content = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 14.0F, 1.0F);
  auto* heading = plainroot_ui_label_create_v1(
      ui, "Showcase", 8, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0.0F);
  auto* tabs = plainroot_ui_tabs_create_v1(ui, 0.0F);
  auto* first = plainroot_ui_tab_create_v1(ui, "General", 7);
  auto* second = plainroot_ui_tab_create_v1(ui, "Details", 7);
  auto* first_content = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 8.0F, 0.0F);
  auto* second_content = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 8.0F, 0.0F);
  auto* first_label = plainroot_ui_label_create_v1(
      ui, "General settings", 16, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0.0F);
  auto* first_toggle = plainroot_ui_checkbox_create_v1(
      ui, "Open at startup", 15, 1, 0.0F, nullptr, nullptr);
  auto* second_label = plainroot_ui_label_create_v1(
      ui, "Additional settings", 19, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0.0F);
  auto* second_toggle = plainroot_ui_switch_create_v1(
      ui, "Detailed logging", 16, 0, 0.0F, nullptr, nullptr);
  if (!scroll || !content || !heading || !tabs || !first || !second ||
      !first_content || !second_content || !first_label || !first_toggle ||
      !second_label || !second_toggle ||
      !add(scroll, content) || !add(content, heading) || !add(content, tabs) ||
      !add(first, first_content) || !add(second, second_content) ||
      !add(first_content, first_label) || !add(first_content, first_toggle) ||
      !add(second_content, second_label) || !add(second_content, second_toggle) ||
      !add(tabs, first) || !add(tabs, second) ||
      plainroot_ui_context_set_root_v1(ui, scroll) != PLAINROOT_UI_RESULT_OK)
    return false;
  if (!layout(ui, 0.0F, 0.0F, 1024.0F, 720.0F) ||
      !require(bounds(second_content).width == 0.0F &&
                   bounds(second_content).height == 0.0F &&
                   bounds(second_toggle).height == 0.0F,
               "hidden tab page descendants have empty bounds"))
    return false;
  return layout(ui, 0.0F, 0.0F, 480.0F, 320.0F);
}

}  // namespace

int main() {
  Context context;
  if (!require(static_cast<bool>(context), "UI context creation")) return 1;
  if (!generic_switcher(context.get())) return 1;

  Context tabs_context;
  if (!require(static_cast<bool>(tabs_context), "second UI context creation") ||
      !tabs_container(tabs_context.get()))
    return 1;
  Context nested_context;
  if (!require(static_cast<bool>(nested_context), "third UI context creation") ||
      !nested_tabs_layout(nested_context.get()))
    return 1;
  return 0;
}
