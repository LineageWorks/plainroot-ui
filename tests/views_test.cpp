#include "test_support.hpp"

using namespace ui_test;

namespace {

bool send(lattice_ui_context* context, uint32_t type, float x, float y,
          uint32_t key = 0) {
  auto input = event(type, x, y, key);
  const auto result = lattice_ui_context_handle_event_v1(context, &input);
  if (result != LATTICE_UI_RESULT_OK)
    std::cerr << "event type=" << type << " key=" << key
              << " returned=" << result << '\n';
  return require(result == LATTICE_UI_RESULT_OK,
                 "view input event succeeds");
}

bool generic_switcher(lattice_ui_context* ui) {
  auto* switcher = lattice_ui_view_switcher_create_v1(ui, 0.0F);
  auto* first = lattice_ui_button_create_v1(ui, "First view", 10, 0.0F,
                                             nullptr, nullptr);
  auto* second = lattice_ui_button_create_v1(ui, "Second view", 11, 0.0F,
                                              nullptr, nullptr);
  if (!require(switcher && first && second, "creates switcher and views") ||
      !add(switcher, first) || !add(switcher, second) ||
      lattice_ui_context_set_root_v1(ui, switcher) != LATTICE_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 480.0F, 320.0F))
    return false;

  uint32_t index = 99;
  const auto first_bounds = bounds(first);
  const auto hidden_bounds = bounds(second);
  if (!require(lattice_ui_view_switcher_get_active_v1(switcher, &index) ==
                   LATTICE_UI_RESULT_OK && index == 0,
               "switcher initially selects the first child") ||
      !require(first_bounds.width > 0.0F && hidden_bounds.width == 0.0F &&
                   hidden_bounds.height == 0.0F,
               "inactive view receives empty bounds") ||
      !require(lattice_ui_view_switcher_set_active_v1(switcher, 4) ==
                   LATTICE_UI_RESULT_INVALID_ARGUMENT,
               "switcher rejects an out-of-range view"))
    return false;
  if (lattice_ui_view_switcher_set_active_v1(switcher, 1) !=
          LATTICE_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 480.0F, 320.0F))
    return false;
  index = 99;
  return require(lattice_ui_view_switcher_get_active_v1(switcher, &index) ==
                     LATTICE_UI_RESULT_OK && index == 1 &&
                     bounds(first).width == 0.0F &&
                     bounds(second).width > 0.0F,
                 "switcher changes its active view");
}

bool tabs_container(lattice_ui_context* ui) {
  auto* tabs = lattice_ui_tabs_create_v1(ui, 0.0F);
  auto* settings = lattice_ui_tab_create_v1(ui, "Settings", 8);
  auto* about = lattice_ui_tab_create_v1(ui, "About", 5);
  auto* settings_content = lattice_ui_button_create_v1(
      ui, "Settings action", 15, 0.0F, nullptr, nullptr);
  auto* about_content = lattice_ui_button_create_v1(
      ui, "About action", 12, 0.0F, nullptr, nullptr);
  if (!require(tabs && settings && about && settings_content && about_content,
               "creates tabs, pages, and controls") ||
      !add(settings, settings_content) || !add(about, about_content) ||
      !add(tabs, settings) || !add(tabs, about) ||
      lattice_ui_context_set_root_v1(ui, tabs) != LATTICE_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 500.0F, 320.0F))
    return false;

  lattice_ui_accessibility_info_v1 info{};
  info.struct_size = sizeof(info);
  if (!require(lattice_ui_widget_accessibility_v1(settings, &info) ==
                   LATTICE_UI_RESULT_OK &&
                   (info.state & LATTICE_UI_WIDGET_STATE_SELECTED) != 0 &&
                   std::string(info.name_utf8, info.name_length) == "Settings",
               "active tab exposes its label and selected state") ||
      !require(bounds(settings_content).height > 0.0F &&
                   bounds(about_content).height == 0.0F,
               "only the active tab page is laid out"))
    return false;

  if (lattice_ui_tabs_set_active_v1(tabs, 1) != LATTICE_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 500.0F, 320.0F))
    return false;
  uint32_t index = 99;
  if (!require(lattice_ui_tabs_get_active_v1(tabs, &index) ==
                   LATTICE_UI_RESULT_OK && index == 1,
               "applications can select the active tab"))
    return false;
  if (lattice_ui_tabs_set_active_v1(tabs, 0) != LATTICE_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 500.0F, 320.0F))
    return false;

  const auto strip = bounds(tabs);
  if (!send(ui, LATTICE_UI_EVENT_POINTER_DOWN,
            strip.x + strip.width * 0.75F, strip.y + 2.0F) ||
      !send(ui, LATTICE_UI_EVENT_POINTER_UP,
            strip.x + strip.width * 0.75F, strip.y + 2.0F) ||
      !layout(ui, 0.0F, 0.0F, 500.0F, 320.0F))
    return false;
  index = 99;
  if (!require(lattice_ui_tabs_get_active_v1(tabs, &index) ==
                   LATTICE_UI_RESULT_OK && index == 1 &&
                   bounds(settings_content).height == 0.0F &&
                   bounds(about_content).height > 0.0F,
               "pointer selects a tab and exposes its page"))
    return false;

  if (!send(ui, LATTICE_UI_EVENT_KEY_DOWN, 0.0F, 0.0F, LATTICE_UI_KEY_RIGHT))
    return false;
  if (!require(lattice_ui_tabs_get_active_v1(tabs, &index) ==
                   LATTICE_UI_RESULT_OK && index == 0,
               "focused tabs wrap to the next tab with Right"))
    return false;
  if (!layout(ui, 0.0F, 0.0F, 500.0F, 320.0F)) return false;

  if (!send(ui, LATTICE_UI_EVENT_KEY_DOWN, 0.0F, 0.0F, LATTICE_UI_KEY_TAB))
    return false;

  info = {};
  info.struct_size = sizeof(info);
  return require(lattice_ui_widget_accessibility_v1(about, &info) ==
                     LATTICE_UI_RESULT_OK &&
                     (info.state & LATTICE_UI_WIDGET_STATE_SELECTED) == 0 &&
                     lattice_ui_widget_accessibility_v1(settings_content,
                                                        &info) ==
                         LATTICE_UI_RESULT_OK &&
                     (info.state & LATTICE_UI_WIDGET_STATE_FOCUSED) != 0,
                 "Tab moves focus into the active page");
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
  return 0;
}
