#include "test_support.hpp"

#include <array>
#include <limits>
#include <utility>

using namespace ui_test;

namespace {

struct ActivationCounter {
  uint32_t count = 0;
};

void count_activation(void* data, plainroot_ui_widget*) {
  if (data != nullptr) ++static_cast<ActivationCounter*>(data)->count;
}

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

bool carousel_navigation(plainroot_ui_context* ui) {
  const plainroot_ui_carousel_options_v1 options{
      sizeof(options), "Previous", 8, "Next", 4, "Image gallery", 13};
  auto* carousel = plainroot_ui_carousel_create_v1(ui, &options, 0);
  auto* first = plainroot_ui_label_create_v1(ui, "First", 5, PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0);
  auto* second = plainroot_ui_label_create_v1(ui, "Second", 6, PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0);
  const auto active = [&](uint32_t wanted, uint32_t total) {
    uint32_t index = 99, count = 99;
    return plainroot_ui_carousel_get_active_v1(carousel, &index, &count) ==
        PLAINROOT_UI_RESULT_OK && index == wanted && count == total;
  };
  if (!require(carousel && first && second && active(0, 0), "creates empty carousel") ||
      plainroot_ui_carousel_add_slide_v1(carousel, first) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_carousel_add_slide_v1(carousel, second) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_set_root_v1(ui, carousel) != PLAINROOT_UI_RESULT_OK ||
      !require(layout(ui, 0, 0, 180, 280) && active(0, 2),
               "carousel navigation wraps when the buttons do not fit in one row") ||
      !layout(ui, 0, 0, 390, 844))
    return false;
  const auto slide = bounds(first);
  const float x = slide.x + slide.width * 0.5F;
  const float y = slide.y + slide.height * 0.5F;
  return require(active(0, 2) && bounds(second).height == 0,
                 "only the current slide is laid out") &&
      plainroot_ui_context_handle_scroll_v1(ui, x, y, 4, 64) == PLAINROOT_UI_RESULT_OK &&
      require(active(0, 2), "vertical scrolling leaves slide unchanged") &&
      plainroot_ui_context_handle_scroll_v1(ui, x, y, 28, 0) == PLAINROOT_UI_RESULT_OK &&
      require(active(0, 2), "small horizontal deltas accumulate") &&
      plainroot_ui_context_handle_scroll_v1(ui, x, y, 28, 0) == PLAINROOT_UI_RESULT_OK &&
      require(active(1, 2), "horizontal scrolling advances the slide") &&
      plainroot_ui_carousel_set_active_v1(carousel, 0) == PLAINROOT_UI_RESULT_OK &&
      plainroot_ui_widget_set_text_direction_v1(carousel, PLAINROOT_UI_TEXT_RTL) ==
          PLAINROOT_UI_RESULT_OK &&
      layout(ui, 0, 0, 390, 844) &&
      send(ui, PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_TAB) &&
      send(ui, PLAINROOT_UI_EVENT_KEY_UP, 0, 0, PLAINROOT_UI_KEY_TAB) &&
      send(ui, PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_LEFT) &&
      require(active(1, 2), "the left arrow advances the RTL carousel") &&
      plainroot_ui_carousel_set_active_v1(carousel, 2) == PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
      plainroot_ui_carousel_clear_v1(carousel) == PLAINROOT_UI_RESULT_OK &&
      require(active(0, 0), "clearing resets the carousel");
}

bool generic_switcher(plainroot_ui_context* ui) {
  auto* switcher = plainroot_ui_view_switcher_create_v1(ui, 0.0F);
  auto* first = plainroot_ui_button_create_v1(ui, "First view", 10, 0.0F,
                                             nullptr, nullptr);
  auto* second = plainroot_ui_button_create_v1(ui, "Second view", 11, 0.0F,
                                              nullptr, nullptr);
  auto* decoration = plainroot_ui_image_create_v2(
      ui, 1, 16, 16, 16, 16, PLAINROOT_UI_IMAGE_FIT_CONTAIN, nullptr, 0, 1, 0);
  if (!require(switcher && first && second && decoration, "creates switcher and views") ||
      !add(switcher, first) || !add(switcher, second) || !add(switcher, decoration) ||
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
  if (!require(plainroot_ui_view_switcher_get_active_v1(switcher, &index) ==
                     PLAINROOT_UI_RESULT_OK && index == 1 &&
                     bounds(first).width == 0.0F &&
                     bounds(second).width > 0.0F,
                 "switcher changes its active view"))
    return false;

  size_t child_count = 0;
  const plainroot_ui_widget* child = nullptr;
  return require(plainroot_ui_widget_accessibility_child_count_v1(switcher, &child_count) ==
                     PLAINROOT_UI_RESULT_OK && child_count == 1 &&
                     plainroot_ui_widget_accessibility_child_at_v1(switcher, 0, &child) ==
                         PLAINROOT_UI_RESULT_OK && child == second,
                 "accessibility exposes the active button") &&
      plainroot_ui_view_switcher_set_active_v1(switcher, 2) == PLAINROOT_UI_RESULT_OK &&
      require(plainroot_ui_widget_accessibility_child_count_v1(switcher, &child_count) ==
                  PLAINROOT_UI_RESULT_OK && child_count == 0 &&
                  plainroot_ui_widget_accessibility_child_at_v1(switcher, 0, &child) ==
                      PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
              "accessibility omits the active decorative image");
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

  struct Changes {
    uint32_t count = 0;
    uint32_t active = UINT32_MAX;
  } changes;
  if (!require(plainroot_ui_tabs_set_changed_v1(
                   tabs, [](void* data, plainroot_ui_widget* changed_tabs) {
                     auto& record = *static_cast<Changes*>(data);
                     ++record.count;
                     (void)plainroot_ui_tabs_get_active_v1(changed_tabs, &record.active);
                   }, &changes) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_tabs_set_active_v1(tabs, 0) == PLAINROOT_UI_RESULT_OK &&
                   changes.count == 0,
               "registering and reselecting the active tab emit no change"))
    return false;

  if (plainroot_ui_tabs_set_active_v1(tabs, 1) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 500.0F, 320.0F))
    return false;
  uint32_t index = 99;
  if (!require(plainroot_ui_tabs_get_active_v1(tabs, &index) ==
                   PLAINROOT_UI_RESULT_OK && index == 1 &&
                   changes.count == 1 && changes.active == index,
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
                   bounds(about_content).height > 0.0F &&
                   changes.count == 3 && changes.active == index,
               "pointer selects a tab and exposes its page"))
    return false;

  if (!send(ui, PLAINROOT_UI_EVENT_KEY_DOWN, 0.0F, 0.0F, PLAINROOT_UI_KEY_RIGHT))
    return false;
  if (!require(plainroot_ui_tabs_get_active_v1(tabs, &index) ==
                   PLAINROOT_UI_RESULT_OK && index == 0 &&
                   changes.count == 4 && changes.active == index,
               "focused tabs wrap to the next tab with Right"))
    return false;
  if (!layout(ui, 0.0F, 0.0F, 500.0F, 320.0F)) return false;

  if (!send(ui, PLAINROOT_UI_EVENT_KEY_DOWN, 0.0F, 0.0F, PLAINROOT_UI_KEY_TAB))
    return false;
  if (!send(ui, PLAINROOT_UI_EVENT_KEY_UP, 0.0F, 0.0F, PLAINROOT_UI_KEY_TAB))
    return false;

  info = {};
  info.struct_size = sizeof(info);
  if (!require(plainroot_ui_widget_accessibility_v1(about, &info) ==
                     PLAINROOT_UI_RESULT_OK &&
                     (info.state & PLAINROOT_UI_WIDGET_STATE_SELECTED) == 0 &&
                     plainroot_ui_widget_accessibility_v1(settings_content,
                                                        &info) ==
                         PLAINROOT_UI_RESULT_OK &&
                     (info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) != 0,
                 "Tab moves focus into the active page"))
    return false;
  return require(plainroot_ui_widget_accessibility_perform_action_v1(
                     about, PLAINROOT_UI_ACCESSIBILITY_ACTION_SELECT) ==
                     PLAINROOT_UI_RESULT_OK &&
                     changes.count == 5 && changes.active == 1 &&
                     plainroot_ui_tabs_set_changed_v1(tabs, nullptr, nullptr) ==
                         PLAINROOT_UI_RESULT_OK &&
                     plainroot_ui_tabs_set_active_v1(tabs, 0) ==
                         PLAINROOT_UI_RESULT_OK &&
                     changes.count == 5,
                 "accessibility selection emits a change and callback removal works");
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

bool rtl_visual_order(plainroot_ui_context* ui) {
  auto* root = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 8.0F, 0.0F);
  auto* group = plainroot_ui_button_group_create_v1(
      ui, 0.0F, nullptr, nullptr);
  auto* first_option = plainroot_ui_button_group_option_create_v1(
      ui, "First", 5, 1, 1.0F);
  auto* second_option = plainroot_ui_button_group_option_create_v1(
      ui, "Second", 6, 2, 1.0F);
  auto* tabs = plainroot_ui_tabs_create_v1(ui, 0.0F);
  auto* first_tab = plainroot_ui_tab_create_v1(ui, "First", 5);
  auto* second_tab = plainroot_ui_tab_create_v1(ui, "Second", 6);
  auto* first_content = plainroot_ui_label_create_v1(
      ui, "First page", 10, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0.0F);
  auto* second_content = plainroot_ui_label_create_v1(
      ui, "Second page", 11, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0.0F);
  if (!require(root && group && first_option && second_option && tabs &&
                   first_tab && second_tab && first_content && second_content,
               "creates RTL groups and tabs") ||
      !add(group, first_option) || !add(group, second_option) ||
      !add(first_tab, first_content) || !add(second_tab, second_content) ||
      !add(tabs, first_tab) || !add(tabs, second_tab) ||
      !add(root, group) || !add(root, tabs) ||
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 500.0F, 320.0F))
    return false;

  if (!require(bounds(first_option).x > bounds(second_option).x,
               "button group places its first option on the visual right"))
    return false;

  const auto strip = bounds(tabs);
  if (!send(ui, PLAINROOT_UI_EVENT_POINTER_DOWN,
            strip.x + strip.width * 0.25F, strip.y + 2.0F) ||
      !send(ui, PLAINROOT_UI_EVENT_POINTER_UP,
            strip.x + strip.width * 0.25F, strip.y + 2.0F))
    return false;
  uint32_t active = 99;
  if (!require(plainroot_ui_tabs_get_active_v1(tabs, &active) ==
                   PLAINROOT_UI_RESULT_OK && active == 1,
               "clicking the visual left tab selects the second tab"))
    return false;

  if (!send(ui, PLAINROOT_UI_EVENT_KEY_DOWN, 0.0F, 0.0F,
            PLAINROOT_UI_KEY_LEFT))
    return false;
  if (!require(plainroot_ui_tabs_get_active_v1(tabs, &active) ==
                   PLAINROOT_UI_RESULT_OK && active == 0,
               "Left moves to the visually adjacent tab in RTL"))
    return false;
  return send(ui, PLAINROOT_UI_EVENT_KEY_DOWN, 0.0F, 0.0F,
              PLAINROOT_UI_KEY_RIGHT) &&
      require(plainroot_ui_tabs_get_active_v1(tabs, &active) ==
                  PLAINROOT_UI_RESULT_OK && active == 1,
              "Right moves to the visually adjacent tab in RTL");
}

bool rtl_pagination_order(plainroot_ui_context* ui) {
  auto* pagination = plainroot_ui_pagination_create_v1(
      ui, "Previous", 8, "Next", 4, "Pages", 5, 0.0F, nullptr, nullptr);
  if (!require(pagination != nullptr, "creates RTL pagination") ||
      plainroot_ui_context_set_root_v1(ui, pagination) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_pagination_set_page_count_v1(pagination, 3) !=
          PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 500.0F, 80.0F))
    return false;

  auto* commands = plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr, "creates pagination render commands") ||
      plainroot_ui_context_emit_v1(ui, commands) != PLAINROOT_UI_RESULT_OK) {
    plainroot_render_command_list_v2_destroy(commands);
    return false;
  }
  std::vector<float> text_x;
  for (size_t index = 0;
       index < plainroot_render_command_list_v2_count(commands); ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, index, &command) &&
        command.base.type == PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT)
      text_x.push_back(command.base.x);
  }
  plainroot_render_command_list_v2_destroy(commands);
  return require(text_x.size() == 3 && text_x.front() > text_x.back(),
                 "pagination places Previous on the visual right in RTL");
}

bool responsive_width_classes(plainroot_ui_context* ui) {
  auto* responsive = plainroot_ui_responsive_view_create_v1(ui, 1.0F);
  const std::array<uint32_t, 5> classes = {
      PLAINROOT_UI_WINDOW_WIDTH_CLASS_COMPACT,
      PLAINROOT_UI_WINDOW_WIDTH_CLASS_MEDIUM,
      PLAINROOT_UI_WINDOW_WIDTH_CLASS_EXPANDED,
      PLAINROOT_UI_WINDOW_WIDTH_CLASS_LARGE,
      PLAINROOT_UI_WINDOW_WIDTH_CLASS_EXTRA_LARGE};
  std::array<plainroot_ui_widget*, 5> branches{};
  if (!require(responsive != nullptr, "creates a responsive view")) return false;
  for (size_t index = 0; index < branches.size(); ++index) {
    branches[index] = plainroot_ui_box_create_v1(
        ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
    auto* label = plainroot_ui_label_create_v1(
        ui, "Responsive branch", 17, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0.0F);
    if (!require(branches[index] != nullptr && label != nullptr,
                 "creates a responsive branch") ||
        !add(branches[index], label) || !add(responsive, branches[index]))
      return false;
    plainroot_ui_responsive_rule_v1 rule{};
    rule.struct_size = sizeof(rule);
    rule.width_class = classes[index];
    if (!require(plainroot_ui_responsive_view_add_rule_v1(
                     responsive, branches[index], &rule) ==
                     PLAINROOT_UI_RESULT_OK,
                 "adds a width-class branch rule"))
      return false;
  }
  if (plainroot_ui_context_set_root_v1(ui, responsive) !=
          PLAINROOT_UI_RESULT_OK)
    return false;

  const std::array<std::pair<float, size_t>, 8> cases = {{{599.0F, 0},
      {600.0F, 1}, {839.0F, 1}, {840.0F, 2}, {1199.0F, 2},
      {1200.0F, 3}, {1599.0F, 3}, {1600.0F, 4}}};
  for (const auto& [width, expected_index] : cases) {
    if (!layout(ui, 0.0F, 0.0F, width, 700.0F)) return false;
    const plainroot_ui_widget* active = nullptr;
    size_t accessible_children = 0;
    if (!require(plainroot_ui_responsive_view_get_active_v1(
                     responsive, &active) == PLAINROOT_UI_RESULT_OK &&
                     active == branches[expected_index],
                 "selects the matching Material width class at its boundary") ||
        !require(plainroot_ui_widget_accessibility_child_count_v1(
                     responsive, &accessible_children) ==
                     PLAINROOT_UI_RESULT_OK && accessible_children == 1,
                 "exposes only the active branch to accessibility"))
      return false;
    for (size_t index = 0; index < branches.size(); ++index) {
      if (!require((index == expected_index
                        ? bounds(branches[index]).width > 0.0F
                        : bounds(branches[index]).width == 0.0F),
                   "lays out only the matching responsive branch"))
        return false;
    }
  }
  return true;
}

bool responsive_branch_state_and_focus(plainroot_ui_context* ui) {
  auto* responsive = plainroot_ui_responsive_view_create_v1(ui, 1.0F);
  auto* compact = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
  auto* wide = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
  auto* checkbox = plainroot_ui_checkbox_create_v1(
      ui, "Remember preference", 19, 0, 0.0F, nullptr, nullptr);
  auto* wide_button = plainroot_ui_button_create_v1(
      ui, "Wide action", 11, 0.0F, nullptr, nullptr);
  if (!require(responsive && compact && wide && checkbox && wide_button,
               "creates responsive branches and their controls") ||
      !add(compact, checkbox) || !add(wide, wide_button) ||
      !add(responsive, compact) || !add(responsive, wide))
    return false;
  plainroot_ui_responsive_rule_v1 compact_rule{};
  compact_rule.struct_size = sizeof(compact_rule);
  compact_rule.width_class = PLAINROOT_UI_WINDOW_WIDTH_CLASS_COMPACT;
  if (!require(plainroot_ui_responsive_view_add_rule_v1(
                   responsive, compact, &compact_rule) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_responsive_view_set_default_v1(
                       responsive, wide) == PLAINROOT_UI_RESULT_OK,
               "uses a compact rule and a default alternative") ||
      plainroot_ui_context_set_root_v1(ui, responsive) !=
          PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 390.0F, 800.0F))
    return false;
  uint32_t checked = 0;
  if (!require(plainroot_ui_checkbox_set_checked_v1(checkbox, 1) ==
                   PLAINROOT_UI_RESULT_OK,
               "updates local state in the compact branch") ||
      !send(ui, PLAINROOT_UI_EVENT_KEY_DOWN, 0.0F, 0.0F,
            PLAINROOT_UI_KEY_TAB) ||
      !send(ui, PLAINROOT_UI_EVENT_KEY_UP, 0.0F, 0.0F,
            PLAINROOT_UI_KEY_TAB))
    return false;
  plainroot_ui_accessibility_info_v1 info{};
  info.struct_size = sizeof(info);
  if (!require(plainroot_ui_widget_accessibility_v1(checkbox, &info) ==
                   PLAINROOT_UI_RESULT_OK &&
                   (info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) != 0,
               "keyboard focus enters the active branch") ||
      !layout(ui, 0.0F, 0.0F, 768.0F, 800.0F))
    return false;
  info = {};
  info.struct_size = sizeof(info);
  if (!require(plainroot_ui_widget_accessibility_v1(wide_button, &info) ==
                   PLAINROOT_UI_RESULT_OK &&
                   (info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) != 0,
               "branch changes move focus to a control in the new view") ||
      !layout(ui, 0.0F, 0.0F, 390.0F, 800.0F))
    return false;
  info = {};
  info.struct_size = sizeof(info);
  if (!require(plainroot_ui_widget_accessibility_v1(checkbox, &info) ==
                   PLAINROOT_UI_RESULT_OK &&
                   (info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) != 0,
               "returning to a branch restores its prior focus") ||
      !require(plainroot_ui_checkbox_get_checked_v1(checkbox, &checked) ==
                   PLAINROOT_UI_RESULT_OK && checked == 1,
               "inactive branches retain their local control state"))
    return false;
  return true;
}

bool responsive_branch_cancels_transient_interaction(
    plainroot_ui_context* ui) {
  ActivationCounter activations;
  auto* responsive = plainroot_ui_responsive_view_create_v1(ui, 1.0F);
  auto* compact = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
  auto* wide = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
  auto* compact_action = plainroot_ui_button_create_v1(
      ui, "Compact action", 14, 0.0F, count_activation, &activations);
  auto* wide_action = plainroot_ui_button_create_v1(
      ui, "Wide action", 11, 0.0F, count_activation, &activations);
  if (!require(responsive && compact && wide && compact_action && wide_action,
               "creates responsive interaction branches") ||
      !add(compact, compact_action) || !add(wide, wide_action) ||
      !add(responsive, compact) || !add(responsive, wide))
    return false;
  plainroot_ui_responsive_rule_v1 compact_rule{};
  compact_rule.struct_size = sizeof(compact_rule);
  compact_rule.width_class = PLAINROOT_UI_WINDOW_WIDTH_CLASS_COMPACT;
  if (!require(plainroot_ui_responsive_view_add_rule_v1(
                   responsive, compact, &compact_rule) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_responsive_view_set_default_v1(
                       responsive, wide) == PLAINROOT_UI_RESULT_OK,
               "selects compact branch with a wide fallback") ||
      plainroot_ui_context_set_root_v1(ui, responsive) !=
          PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 390.0F, 640.0F))
    return false;

  const auto compact_bounds = bounds(compact_action);
  if (!send(ui, PLAINROOT_UI_EVENT_POINTER_DOWN,
            compact_bounds.x + compact_bounds.width * 0.5F,
            compact_bounds.y + compact_bounds.height * 0.5F) ||
      !layout(ui, 0.0F, 0.0F, 768.0F, 640.0F) ||
      !send(ui, PLAINROOT_UI_EVENT_POINTER_UP,
            compact_bounds.x + compact_bounds.width * 0.5F,
            compact_bounds.y + compact_bounds.height * 0.5F) ||
      !require(activations.count == 0,
               "resizing away from a pressed branch cancels pointer capture"))
    return false;

  auto* menu = plainroot_ui_menu_create_v1(ui, compact_action, 0.0F);
  auto* item = plainroot_ui_menu_item_create_v1(
      ui, "Compact menu item", 17, 0.0F, nullptr, nullptr);
  if (!require(menu != nullptr && item != nullptr,
               "creates a popup anchored to the compact branch") ||
      !add(menu, item) || !layout(ui, 0.0F, 0.0F, 390.0F, 640.0F) ||
      !require(plainroot_ui_menu_set_open_v1(menu, 1) ==
                   PLAINROOT_UI_RESULT_OK,
               "opens the compact branch menu") ||
      !layout(ui, 0.0F, 0.0F, 390.0F, 640.0F))
    return false;
  uint32_t is_open = 0;
  if (!require(plainroot_ui_menu_get_open_v1(menu, &is_open) ==
                   PLAINROOT_UI_RESULT_OK && is_open == 1,
               "anchored menu is open before changing branches") ||
      !layout(ui, 0.0F, 0.0F, 768.0F, 640.0F) ||
      !require(plainroot_ui_menu_get_open_v1(menu, &is_open) ==
                   PLAINROOT_UI_RESULT_OK && is_open == 0,
               "resizing away from an anchor closes its popup"))
    return false;
  return true;
}

bool responsive_nested_focus(plainroot_ui_context* ui) {
  auto* outer = plainroot_ui_responsive_view_create_v1(ui, 1.0F);
  auto* inner = plainroot_ui_responsive_view_create_v1(ui, 1.0F);
  auto* compact = plainroot_ui_button_create_v1(
      ui, "Compact action", 14, 0.0F, nullptr, nullptr);
  auto* medium = plainroot_ui_button_create_v1(
      ui, "Medium action", 13, 0.0F, nullptr, nullptr);
  auto* expanded = plainroot_ui_button_create_v1(
      ui, "Expanded action", 15, 0.0F, nullptr, nullptr);
  plainroot_ui_responsive_rule_v1 compact_rule{};
  compact_rule.struct_size = sizeof(compact_rule);
  compact_rule.width_class = PLAINROOT_UI_WINDOW_WIDTH_CLASS_COMPACT;
  auto medium_rule = compact_rule;
  medium_rule.width_class = PLAINROOT_UI_WINDOW_WIDTH_CLASS_MEDIUM;
  if (!require(outer && inner && compact && medium && expanded,
               "creates nested responsive focus controls") ||
      !add(outer, compact) || !add(outer, inner) ||
      !add(inner, medium) || !add(inner, expanded) ||
      plainroot_ui_responsive_view_add_rule_v1(outer, compact, &compact_rule) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_responsive_view_set_default_v1(outer, inner) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_responsive_view_add_rule_v1(inner, medium, &medium_rule) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_responsive_view_set_default_v1(inner, expanded) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_set_root_v1(ui, outer) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 390, 640) ||
      !send(ui, PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_TAB) ||
      !send(ui, PLAINROOT_UI_EVENT_KEY_UP, 0, 0, PLAINROOT_UI_KEY_TAB))
    return false;

  const auto focused = [](plainroot_ui_widget* widget) {
    plainroot_ui_accessibility_info_v1 info{};
    info.struct_size = sizeof(info);
    return plainroot_ui_widget_accessibility_v1(widget, &info) ==
               PLAINROOT_UI_RESULT_OK &&
           (info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) != 0;
  };
  if (!require(focused(compact), "focus starts in the compact branch") ||
      !layout(ui, 0, 0, 768, 850))
    return false;
  const bool transferred = require(
      focused(medium), "focus enters a newly resolved nested responsive branch");
  if (plainroot_ui_widget_accessibility_perform_action_v1(
          medium, PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS) !=
          PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 390, 640) ||
      !require(focused(compact), "the compact branch keeps its saved focus") ||
      !layout(ui, 0, 0, 1366, 768))
    return false;
  const bool replaced = require(
      focused(expanded) && !focused(medium),
      "focus skips a saved target in an inactive nested branch");
  return transferred && replaced;
}

bool responsive_branch_cancels_rubber_band(plainroot_ui_context* ui) {
  auto* view = plainroot_ui_responsive_view_create_v1(ui, 1.0F);
  auto* compact = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
  auto* wide = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
  plainroot_ui_responsive_rule_v1 rule{};
  rule.struct_size = sizeof(rule);
  rule.width_class = PLAINROOT_UI_WINDOW_WIDTH_CLASS_COMPACT;
  std::vector<uint32_t> phases;
  const auto on_drag = [](void* data, plainroot_ui_widget*, uint32_t phase,
                         const plainroot_ui_rect_v1*, uint32_t) {
    static_cast<std::vector<uint32_t>*>(data)->push_back(phase);
  };
  if (!require(view && compact && wide, "creates responsive drag surfaces") ||
      !add(view, compact) || !add(view, wide) ||
      plainroot_ui_responsive_view_add_rule_v1(view, compact, &rule) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_responsive_view_set_default_v1(view, wide) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_widget_set_rubber_band_handler_v2(compact, on_drag, &phases) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_set_root_v1(ui, view) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 390, 640) ||
      !send(ui, PLAINROOT_UI_EVENT_POINTER_DOWN, 20, 20) ||
      !send(ui, PLAINROOT_UI_EVENT_POINTER_MOVE, 60, 60) ||
      !require(phases == std::vector<uint32_t>{PLAINROOT_UI_RUBBER_BAND_UPDATE},
               "starts a rubber-band selection in the compact branch") ||
      !layout(ui, 0, 0, 590, 640) ||
      !require(phases.size() == 1, "resizing within the branch keeps the drag") ||
      !layout(ui, 0, 0, 768, 850))
    return false;
  const bool cancelled_on_hide = require(
      phases == std::vector<uint32_t>{PLAINROOT_UI_RUBBER_BAND_UPDATE,
                                      PLAINROOT_UI_RUBBER_BAND_CANCEL},
      "hiding the branch immediately cancels the selection");
  auto* commands = plainroot_render_command_list_v2_create();
  const bool rendered = require(
      commands && plainroot_ui_context_emit_v1(ui, commands) ==
                      PLAINROOT_UI_RESULT_OK,
      "the replacement branch can render immediately after cancellation");
  plainroot_render_command_list_v2_destroy(commands);
  if (!layout(ui, 0, 0, 390, 640) ||
      !send(ui, PLAINROOT_UI_EVENT_POINTER_UP, 80, 80))
    return false;
  const bool stayed_cancelled = require(
      phases == std::vector<uint32_t>{PLAINROOT_UI_RUBBER_BAND_UPDATE,
                                      PLAINROOT_UI_RUBBER_BAND_CANCEL},
      "returning to the branch cannot commit the cancelled selection");
  return cancelled_on_hide && rendered && stayed_cancelled;
}

bool responsive_view_without_match(plainroot_ui_context* ui) {
  auto* responsive = plainroot_ui_responsive_view_create_v1(ui, 1.0F);
  auto* branch = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
  plainroot_ui_responsive_rule_v1 rule{};
  rule.struct_size = sizeof(rule);
  rule.constraint_flags = PLAINROOT_UI_RESPONSIVE_MAX_WIDTH;
  rule.max_width = 400.0F;
  if (!require(responsive && branch && add(responsive, branch),
               "creates a target-only responsive view") ||
      !require(plainroot_ui_responsive_view_add_rule_v1(
                   responsive, branch, &rule) == PLAINROOT_UI_RESULT_OK,
               "adds a bounded responsive rule") ||
      plainroot_ui_context_set_root_v1(ui, responsive) !=
          PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 500.0F, 700.0F))
    return false;
  const plainroot_ui_widget* active = branch;
  size_t accessible_children = 1;
  if (!require(plainroot_ui_responsive_view_get_active_v1(
                     responsive, &active) == PLAINROOT_UI_RESULT_OK &&
                     active == nullptr &&
                     plainroot_ui_widget_accessibility_child_count_v1(
                         responsive, &accessible_children) ==
                         PLAINROOT_UI_RESULT_OK &&
                     accessible_children == 0 && bounds(branch).width == 0.0F,
                 "no-match layouts hide the optional branch") ||
      !layout(ui, 0.0F, 0.0F, 300.0F, 700.0F))
    return false;
  if (!require(plainroot_ui_widget_set_visible_v1(branch, 0) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_widget_accessibility_child_count_v1(
                       responsive, &accessible_children) ==
                       PLAINROOT_UI_RESULT_OK && accessible_children == 0,
               "a hidden active branch is omitted from accessibility") ||
      !require(plainroot_ui_widget_destroy_subtree_v1(branch) ==
                   PLAINROOT_UI_RESULT_OK,
               "can safely remove a configured responsive branch") ||
      !layout(ui, 0.0F, 0.0F, 300.0F, 700.0F))
    return false;
  active = branch;
  accessible_children = 1;
  return require(plainroot_ui_responsive_view_get_active_v1(
                     responsive, &active) == PLAINROOT_UI_RESULT_OK &&
                     active == nullptr &&
                     plainroot_ui_widget_accessibility_child_count_v1(
                         responsive, &accessible_children) ==
                         PLAINROOT_UI_RESULT_OK && accessible_children == 0,
                 "removing a rule branch leaves a safe empty view");
}

bool responsive_height_classes_and_ranges(plainroot_ui_context* ui) {
  auto* responsive = plainroot_ui_responsive_view_create_v1(ui, 1.0F);
  const std::array<uint32_t, 3> classes = {
      PLAINROOT_UI_WINDOW_HEIGHT_CLASS_COMPACT,
      PLAINROOT_UI_WINDOW_HEIGHT_CLASS_MEDIUM,
      PLAINROOT_UI_WINDOW_HEIGHT_CLASS_EXPANDED};
  std::array<plainroot_ui_widget*, 3> branches{};
  if (!require(responsive != nullptr, "creates a height-responsive view"))
    return false;
  for (size_t index = 0; index < branches.size(); ++index) {
    branches[index] = plainroot_ui_box_create_v1(
        ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
    if (!require(branches[index] != nullptr && add(responsive, branches[index]),
                 "adds a height-responsive branch"))
      return false;
    plainroot_ui_responsive_rule_v1 rule{};
    rule.struct_size = sizeof(rule);
    rule.height_class = classes[index];
    if (!require(plainroot_ui_responsive_view_add_rule_v1(
                     responsive, branches[index], &rule) ==
                     PLAINROOT_UI_RESULT_OK,
                 "adds a height-class rule"))
      return false;
  }
  if (plainroot_ui_context_set_root_v1(ui, responsive) !=
      PLAINROOT_UI_RESULT_OK)
    return false;
  const std::array<std::pair<float, size_t>, 4> cases = {{{479.0F, 0},
      {480.0F, 1}, {899.0F, 1}, {900.0F, 2}}};
  for (const auto& [height, expected] : cases) {
    if (!layout(ui, 0.0F, 0.0F, 768.0F, height)) return false;
    const plainroot_ui_widget* active = nullptr;
    if (!require(plainroot_ui_responsive_view_get_active_v1(
                     responsive, &active) == PLAINROOT_UI_RESULT_OK &&
                     active == branches[expected],
                 "selects the matching height class at its boundary"))
      return false;
  }

  auto* constrained = plainroot_ui_responsive_view_create_v1(ui, 1.0F);
  auto* range_branch = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
  if (!require(constrained != nullptr && range_branch != nullptr &&
                   add(constrained, range_branch),
               "creates a bounded responsive branch"))
    return false;
  plainroot_ui_responsive_rule_v1 range{};
  range.struct_size = sizeof(range);
  range.constraint_flags = PLAINROOT_UI_RESPONSIVE_MIN_WIDTH |
                           PLAINROOT_UI_RESPONSIVE_MAX_WIDTH;
  range.min_width = 600.0F;
  range.max_width = 840.0F;
  if (!require(plainroot_ui_responsive_view_add_rule_v1(
                   constrained, range_branch, &range) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_set_root_v1(ui, constrained) ==
                       PLAINROOT_UI_RESULT_OK,
               "accepts explicit min-inclusive and max-exclusive bounds"))
    return false;
  const std::array<std::pair<float, bool>, 4> range_cases = {{{599.0F, false},
      {600.0F, true}, {839.0F, true}, {840.0F, false}}};
  for (const auto& [width, matches] : range_cases) {
    if (!layout(ui, 0.0F, 0.0F, width, 700.0F)) return false;
    const plainroot_ui_widget* active = nullptr;
    if (!require(plainroot_ui_responsive_view_get_active_v1(
                     constrained, &active) == PLAINROOT_UI_RESULT_OK &&
                     (active == range_branch) == matches,
                 "applies explicit responsive size bounds"))
      return false;
  }

  auto* combined = plainroot_ui_responsive_view_create_v1(ui, 1.0F);
  auto* short_phone = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
  auto* tall_phone = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
  if (!require(combined != nullptr && short_phone != nullptr &&
                   tall_phone != nullptr && add(combined, short_phone) &&
                   add(combined, tall_phone),
               "creates ordered combined responsive rules"))
    return false;
  plainroot_ui_responsive_rule_v1 short_phone_rule{};
  short_phone_rule.struct_size = sizeof(short_phone_rule);
  short_phone_rule.width_class = PLAINROOT_UI_WINDOW_WIDTH_CLASS_COMPACT;
  short_phone_rule.height_class = PLAINROOT_UI_WINDOW_HEIGHT_CLASS_COMPACT;
  plainroot_ui_responsive_rule_v1 tall_phone_rule{};
  tall_phone_rule.struct_size = sizeof(tall_phone_rule);
  tall_phone_rule.width_class = PLAINROOT_UI_WINDOW_WIDTH_CLASS_COMPACT;
  if (!require(plainroot_ui_responsive_view_add_rule_v1(
                   combined, short_phone, &short_phone_rule) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_responsive_view_add_rule_v1(
                       combined, tall_phone, &tall_phone_rule) ==
                       PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_set_root_v1(ui, combined) ==
                       PLAINROOT_UI_RESULT_OK,
               "accepts multiple AND-combined ordered rules"))
    return false;
  for (const auto& [height, expected] :
       std::array<std::pair<float, plainroot_ui_widget*>, 2>{{
           {479.0F, short_phone}, {480.0F, tall_phone}}}) {
    if (!layout(ui, 0.0F, 0.0F, 390.0F, height)) return false;
    const plainroot_ui_widget* active = nullptr;
    if (!require(plainroot_ui_responsive_view_get_active_v1(
                     combined, &active) == PLAINROOT_UI_RESULT_OK &&
                     active == expected,
                 "combines rule conditions and honors insertion order"))
      return false;
  }
  return true;
}

bool fixed_scroll_content(plainroot_ui_context* ui) {
  auto* area = plainroot_ui_scroll_area_create_v1(ui, 0, 0, 1);
  auto* view = plainroot_ui_responsive_view_create_v1(ui, 1);
  auto* portrait = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  auto* landscape = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_HORIZONTAL, 0, 1);
  plainroot_ui_responsive_rule_v1 narrow{};
  narrow.struct_size = sizeof(narrow);
  narrow.width_class = PLAINROOT_UI_WINDOW_WIDTH_CLASS_COMPACT;
  if (!require(area && view && portrait && landscape, "creates fixed-size preview widgets") ||
      !add(area, view) || !add(view, portrait) || !add(view, landscape) ||
      plainroot_ui_responsive_view_add_rule_v1(view, portrait, &narrow) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_responsive_view_set_default_v1(view, landscape) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_set_root_v1(ui, area) != PLAINROOT_UI_RESULT_OK)
    return false;

  const auto matches = [&](float width, float height, const plainroot_ui_widget* expected) {
    const plainroot_ui_widget* branch = nullptr;
    return require(near(bounds(view).width, width) && near(bounds(view).height, height) &&
        plainroot_ui_responsive_view_get_active_v1(view, &branch) == PLAINROOT_UI_RESULT_OK &&
        branch == expected, "scroll content keeps exact bounds and its own responsive rules");
  };

  return plainroot_ui_scroll_area_set_content_size_v1(area, 390, 844) == PLAINROOT_UI_RESULT_OK &&
      layout(ui, 0, 0, 1366, 768) && matches(390, 844, portrait) &&
      require(near(bounds(view).x, (1366 - 10 - 390) / 2.0F), "small canvas is centered") &&
      plainroot_ui_scroll_area_set_content_size_v1(area, 844, 390) == PLAINROOT_UI_RESULT_OK &&
      layout(ui, 0, 0, 500, 650) && matches(844, 390, landscape) &&
      plainroot_ui_scroll_area_set_offset_v1(area, 50, 0) == PLAINROOT_UI_RESULT_OK &&
      layout(ui, 0, 0, 500, 650) && require(near(bounds(view).x, -50), "large canvas scrolls") &&
      plainroot_ui_scroll_area_set_content_size_v1(area, 0, 0) == PLAINROOT_UI_RESULT_OK &&
      layout(ui, 0, 0, 500, 650) && require(near(bounds(view).width, 500), "clears fixed size");
}

bool horizontal_scroll_trailing_edge(plainroot_ui_text_direction_v1 direction) {
  Context context(direction, direction == PLAINROOT_UI_TEXT_RTL ? "ar" : "en");
  auto* ui = context.get();
  if (!ui) return false;
  auto* area = plainroot_ui_horizontal_scroll_area_create_v1(ui, 0, 0);
  auto* row = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_HORIZONTAL, 0, 0);
  auto* ancestors = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_HORIZONTAL, 0, 0);
  auto* current = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_HORIZONTAL, 0, 0);
  if (!require(area && row && ancestors && current &&
                   plainroot_ui_widget_set_minimum_size_v1(ancestors, 500, 30) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_widget_set_minimum_size_v1(current, 100, 30) == PLAINROOT_UI_RESULT_OK &&
                   add(area, row) && add(row, ancestors) && add(row, current) &&
                   plainroot_ui_context_set_root_v1(ui, area) == PLAINROOT_UI_RESULT_OK,
               "creates a horizontal strip with a logical last item"))
    return false;

  const auto at_trailing_edge = [&](float width) {
    const auto last = bounds(current);
    return direction == PLAINROOT_UI_TEXT_RTL ? near(last.x, 0)
                                            : near(last.x + last.width, width);
  };
  float x = 0, y = 0;
  return plainroot_ui_scroll_area_set_offset_v1(area, std::numeric_limits<float>::max(), 0) == PLAINROOT_UI_RESULT_OK &&
      layout(ui, 0, 0, 1366, 48) &&
      layout(ui, 0, 0, 768, 48) &&
      layout(ui, 0, 0, 390, 48) &&
      require(at_trailing_edge(390), "resizing keeps the logical last item visible") &&
      plainroot_ui_context_handle_scroll_v1(ui, 20, 10, -40, 0) == PLAINROOT_UI_RESULT_OK &&
      layout(ui, 0, 0, 350, 48) &&
      require(!at_trailing_edge(350), "manual horizontal scroll survives resize") &&
      plainroot_ui_scroll_area_get_offset_v1(area, &x, &y) == PLAINROOT_UI_RESULT_OK &&
      require(near(x, 170), "manual scroll preserves its absolute offset");
}

}  // namespace

int main() {
  Context context;
  if (!require(static_cast<bool>(context), "UI context creation")) return 1;
  if (!generic_switcher(context.get())) return 1;
  Context carousel_context;
  if (!carousel_context || !carousel_navigation(carousel_context.get())) return 1;

  Context tabs_context;
  if (!require(static_cast<bool>(tabs_context), "second UI context creation") ||
      !tabs_container(tabs_context.get()))
    return 1;
  Context nested_context;
  if (!require(static_cast<bool>(nested_context), "third UI context creation") ||
      !nested_tabs_layout(nested_context.get()))
    return 1;

  Context rtl_context(PLAINROOT_UI_TEXT_RTL, "ar");
  if (!require(static_cast<bool>(rtl_context), "RTL UI context creation") ||
      !rtl_visual_order(rtl_context.get()))
    return 1;
  Context rtl_pagination_context(PLAINROOT_UI_TEXT_RTL, "ar");
  if (!require(static_cast<bool>(rtl_pagination_context),
               "RTL pagination context creation") ||
      !rtl_pagination_order(rtl_pagination_context.get()))
    return 1;

  Context responsive_context;
  if (!require(static_cast<bool>(responsive_context),
               "responsive UI context creation") ||
      !responsive_width_classes(responsive_context.get()))
    return 1;
  Context responsive_focus_context;
  if (!require(static_cast<bool>(responsive_focus_context),
               "responsive focus UI context creation") ||
      !responsive_branch_state_and_focus(responsive_focus_context.get()))
    return 1;
  Context responsive_lifecycle_context;
  if (!require(static_cast<bool>(responsive_lifecycle_context),
               "responsive lifecycle UI context creation") ||
      !responsive_branch_cancels_transient_interaction(
          responsive_lifecycle_context.get()))
    return 1;
  Context responsive_target_context;
  if (!require(static_cast<bool>(responsive_target_context),
               "responsive target-only UI context creation") ||
      !responsive_view_without_match(responsive_target_context.get()))
    return 1;
  Context responsive_nested_context;
  Context responsive_rubber_band_context;
  const bool nested_focus = responsive_nested_context &&
      responsive_nested_focus(responsive_nested_context.get());
  const bool rubber_band = responsive_rubber_band_context &&
      responsive_branch_cancels_rubber_band(responsive_rubber_band_context.get());
  if (!nested_focus || !rubber_band) return 1;
  Context responsive_height_context;
  if (!require(static_cast<bool>(responsive_height_context),
               "responsive height UI context creation") ||
      !responsive_height_classes_and_ranges(responsive_height_context.get()))
    return 1;
  Context fixed_content;
  if (!fixed_content || !fixed_scroll_content(fixed_content.get())) return 1;
  if (!horizontal_scroll_trailing_edge(PLAINROOT_UI_TEXT_LTR) ||
      !horizontal_scroll_trailing_edge(PLAINROOT_UI_TEXT_RTL)) return 1;
  return 0;
}
