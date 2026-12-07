#include "test_support.hpp"

#include <plainroot/ui/content.h>
#include <plainroot/ui/motion.h>
#include <plainroot/ui/style.h>

#include <array>
#include <chrono>
#include <string_view>
#include <thread>

using namespace ui_test;

namespace {

constexpr float kPopupInset = 8.0F;

bool inside_viewport(const plainroot_ui_rect_v1& rect, float width,
                     float height, float inset = 0.0F) {
  return rect.width >= 0.0F && rect.height >= 0.0F &&
      rect.x >= inset - 0.01F && rect.y >= inset - 0.01F &&
      rect.x + rect.width <= width - inset + 0.01F &&
      rect.y + rect.height <= height - inset + 0.01F;
}

bool overlaps(const plainroot_ui_rect_v1& a, const plainroot_ui_rect_v1& b) {
  return a.x < b.x + b.width && b.x < a.x + a.width &&
         a.y < b.y + b.height && b.y < a.y + a.height;
}

bool disable_motion(plainroot_ui_context* context) {
  plainroot_ui_theme_v1 theme{};
  theme.struct_size = sizeof(theme);
  if (plainroot_ui_theme_default_v1(PLAINROOT_UI_THEME_LIGHT, &theme) !=
      PLAINROOT_UI_RESULT_OK)
    return false;
  theme.motion_scale = 0.0F;
  theme.reduced_motion = 1U;
  return plainroot_ui_context_set_theme_v1(context, &theme) ==
         PLAINROOT_UI_RESULT_OK;
}

bool check_menu_toggle(uint32_t direction) {
  Context context(direction);
  if (!context || !disable_motion(context.get())) return false;
  auto* ui = context.get();
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* menu = plainroot_ui_menu_create_v1(ui, nullptr, 0);
  unsigned calls = 0;
  auto* item = plainroot_ui_menu_check_item_create_v1(ui, "Enabled", 7, 1, 0,
      [](void* data, plainroot_ui_widget*) { ++*static_cast<unsigned*>(data); }, &calls);
  auto* other = plainroot_ui_menu_check_item_create_v1(
      ui, "Also enabled", 12, 1, 0, nullptr, nullptr);
  if (!add(menu, item) || !add(menu, other) ||
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_menu_set_open_v1(menu, 1) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 390, 844))
    return false;
  const auto checked = [](plainroot_ui_widget* widget) {
    plainroot_ui_accessibility_info_v1 info{};
    info.struct_size = sizeof(info);
    return plainroot_ui_widget_accessibility_v1(widget, &info) == PLAINROOT_UI_RESULT_OK &&
           (info.state & PLAINROOT_UI_WIDGET_STATE_CHECKED) != 0;
  };
  auto* commands = plainroot_render_command_list_v2_create();
  if (commands == nullptr) return false;
  const bool emitted = plainroot_ui_context_emit_v1(ui, commands) == PLAINROOT_UI_RESULT_OK;
  unsigned marks = 0;
  for (size_t i = 0; emitted && i < plainroot_render_command_list_v2_count(commands); ++i) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, i, &command) &&
        command.base.type == PLAINROOT_RENDER_COMMAND_POLYLINE)
      ++marks;
  }
  plainroot_render_command_list_v2_destroy(commands);
  if (!require(emitted && marks == 2 && checked(item) && checked(other),
               "checked menu items draw marks and expose checked state"))
    return false;
  const auto press = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_ENTER);
  const auto release = event(PLAINROOT_UI_EVENT_KEY_UP, 0, 0, PLAINROOT_UI_KEY_ENTER);
  uint32_t open = 1;
  return require(plainroot_ui_context_handle_event_v1(ui, &press) == PLAINROOT_UI_RESULT_OK &&
                     plainroot_ui_context_handle_event_v1(ui, &release) == PLAINROOT_UI_RESULT_OK &&
                     plainroot_ui_menu_get_open_v1(menu, &open) == PLAINROOT_UI_RESULT_OK &&
                     open == 0 && calls == 1 && !checked(item) && checked(other),
                 "Enter independently toggles the focused check item and dismisses its menu");
}

bool press_key(plainroot_ui_context* ui, uint32_t key) {
  const auto press = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, key);
  uint8_t handled = 0;
  return plainroot_ui_context_handle_event_v2(ui, &press, &handled) == PLAINROOT_UI_RESULT_OK &&
         handled == PLAINROOT_UI_EVENT_HANDLED;
}

bool check_modal_tooltip_focus(float width, float height, uint32_t direction) {
  Context context(direction);
  if (!context || !disable_motion(context.get())) return false;
  auto* ui = context.get();
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* trigger = plainroot_ui_button_create_v1(ui, "Preview", 7, 0, nullptr, nullptr);
  auto* sheet = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* close = plainroot_ui_button_create_v1(ui, "Close", 5, 0, nullptr, nullptr);
  if (!add(root, trigger) || !add(sheet, close) ||
      plainroot_ui_widget_set_tooltip_v1(trigger, "Open preview", 12) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_widget_set_tooltip_v1(close, "Close preview", 13) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, width, height) ||
      plainroot_ui_widget_accessibility_perform_action_v1(
          trigger, PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS) != PLAINROOT_UI_RESULT_OK)
    return false;

  uint32_t redraw = 0;
  uint32_t active = 0;
  const auto advance = [&] {
    return plainroot_ui_context_advance_animations_v1(ui, 0, &redraw, &active) ==
           PLAINROOT_UI_RESULT_OK;
  };
  const auto show_tooltip = [&] {
    if (!advance() || !active) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds(520));
    return advance() && redraw;
  };
  if (!require(show_tooltip(), "the focused background button shows a tooltip")) return false;

  const plainroot_ui_modal_options_v1 options{sizeof(options), 1, 1, 0, 0};
  const auto show_sheet = [&] {
    return plainroot_ui_context_show_sheet_v1(ui, sheet, PLAINROOT_UI_SHEET_BOTTOM,
                                             &options, nullptr, nullptr) == PLAINROOT_UI_RESULT_OK &&
           layout(ui, 0, 0, width, height);
  };
  const auto close_sheet = [&] {
    uint8_t modal = 1;
    plainroot_ui_accessibility_info_v1 info{};
    info.struct_size = sizeof(info);
    return press_key(ui, PLAINROOT_UI_KEY_ESCAPE) &&
           plainroot_ui_context_has_modal_v1(ui, &modal) == PLAINROOT_UI_RESULT_OK && modal == 0 &&
           plainroot_ui_widget_accessibility_v1(trigger, &info) == PLAINROOT_UI_RESULT_OK &&
           (info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED);
  };
  if (!require(show_sheet() && close_sheet(),
               "one Escape dismisses the sheet and restores focus after a background tooltip"))
    return false;
  return require(show_sheet() && show_tooltip() && close_sheet(),
                 "the sheet's own tooltip appears and Escape still dismisses the sheet");
}

bool row_inside(const plainroot_ui_rect_v1& row, const plainroot_ui_rect_v1& viewport) {
  return row.height > 0 && row.y >= viewport.y - 0.01F &&
         row.y + row.height <= viewport.y + viewport.height + 0.01F;
}

bool check_drawer_focus_scrolls() {
  Context context;
  auto* ui = context.get();
  auto* scroll = plainroot_ui_scroll_area_create_v1(ui, 240, 120, 0);
  auto* drawer = plainroot_ui_navigation_drawer_create_v1(ui, 0, nullptr, nullptr);
  std::array<plainroot_ui_widget*, 12> rows{};
  for (size_t i = 0; i < rows.size(); ++i) {
    rows[i] = plainroot_ui_navigation_drawer_item_create_v1(
        ui, "Destination", 11, static_cast<int32_t>(i), 0);
    if (!add(drawer, rows[i])) return false;
  }
  if (!add(scroll, drawer) || plainroot_ui_context_set_root_v1(ui, scroll) !=
          PLAINROOT_UI_RESULT_OK || !layout(ui, 0, 0, 240, 120) ||
      plainroot_ui_widget_accessibility_perform_action_v1(
          rows.front(), PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS) != PLAINROOT_UI_RESULT_OK)
    return false;
  for (size_t i = 1; i < rows.size(); ++i) {
    if (!press_key(ui, PLAINROOT_UI_KEY_DOWN) || !layout(ui, 0, 0, 240, 120) ||
        !require(row_inside(bounds(rows[i]), bounds(scroll)),
                 "arrow navigation reveals each drawer destination"))
      return false;
  }
  return press_key(ui, PLAINROOT_UI_KEY_HOME) && layout(ui, 0, 0, 240, 120) &&
      require(row_inside(bounds(rows.front()), bounds(scroll)),
              "jumping to the first destination scrolls the drawer back");
}

bool check_dropdown_position(float width, float height, uint32_t direction) {
  Context context(direction, direction == PLAINROOT_UI_TEXT_RTL ? "ar" : "en");
  auto* ui = context.get();
  auto* root = plainroot_ui_alignment_create_v1(ui, PLAINROOT_UI_ALIGN_END,
                                                  PLAINROOT_UI_ALIGN_END, 0);
  auto* dropdown = plainroot_ui_dropdown_create_v1(ui, "Choose", 6, 0, nullptr, nullptr);
  std::array<plainroot_ui_widget*, 32> options{};
  for (size_t i = 0; i < options.size(); ++i) {
    const std::string label = "An option with a longer label " + std::to_string(i);
    options[i] = plainroot_ui_list_box_option_create_v1(
        ui, label.data(), static_cast<uint32_t>(label.size()), static_cast<int32_t>(i), 0);
    if (!add(dropdown, options[i])) return false;
  }
  constexpr float x = 13;
  constexpr float y = 21;
  if (!add(root, dropdown) || plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, x, y, width, height))
    return false;
  const auto closed_anchor = bounds(dropdown);
  if (plainroot_ui_widget_accessibility_perform_action_v1(
          dropdown, PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS) != PLAINROOT_UI_RESULT_OK ||
      !press_key(ui, PLAINROOT_UI_KEY_UP) || !layout(ui, x, y, width, height))
    return false;
  const auto anchor = bounds(dropdown);
  const auto last = bounds(options.back());
  if (!require(near(anchor.x, closed_anchor.x) && near(anchor.width, closed_anchor.width) &&
                   near(last.y + last.height, anchor.y) &&
                   last.x >= x && last.x + last.width <= x + width + 0.01F,
               "Up opens at the last option directly above a bottom-edge trigger"))
    return false;

  // The wheel can browse away from keyboard focus until the next arrow press.
  if (plainroot_ui_context_handle_scroll_v1(ui, last.x + 10, last.y + 10, 0, -90) !=
          PLAINROOT_UI_RESULT_OK || !layout(ui, x, y, width, height) ||
      !require(bounds(options.back()).y > last.y, "wheel scrolls the open dropdown"))
    return false;
  const plainroot_ui_rect_v1 available{sizeof(available), x, y, width, anchor.y - y};
  for (auto* option : options) {
    if (!press_key(ui, PLAINROOT_UI_KEY_DOWN) || !layout(ui, x, y, width, height) ||
        !require(row_inside(bounds(option), available), "every keyboard-focused option stays visible"))
      return false;
  }
  if (!press_key(ui, PLAINROOT_UI_KEY_ENTER)) return false;
  int32_t selected = -1;
  uint32_t has_value = 0;
  return require(plainroot_ui_dropdown_get_value_v1(dropdown, &selected, &has_value) ==
                     PLAINROOT_UI_RESULT_OK && has_value && selected == 31,
                 "Enter selects the visible last option");
}

bool check_popup_interaction(uint32_t direction, bool dropdown) {
  Context context(direction);
  auto* ui = context.get();
  if (!ui || !disable_motion(ui)) return false;
  auto* root = plainroot_ui_alignment_create_v1(ui, PLAINROOT_UI_ALIGN_START,
                                                PLAINROOT_UI_ALIGN_START, 0);
  auto* popup = dropdown ? plainroot_ui_dropdown_create_v1(ui, "Choose", 6, 0, nullptr, nullptr)
                         : plainroot_ui_menu_create_v1(ui, nullptr, 0);
  if (dropdown && !add(root, popup)) return false;
  std::array<plainroot_ui_widget*, 24> rows{};
  for (size_t i = 0; i < rows.size(); ++i) {
    std::string label = i == 4 ? "Éclair" : i == 7 ? "École" : i == 22 ? "Écran"
                                                                          : "Option";
    rows[i] = dropdown ? plainroot_ui_list_box_option_create_v1(ui, label.data(), label.size(), i, 0)
                       : plainroot_ui_menu_item_create_v1(ui, label.data(), label.size(), 0, nullptr, nullptr);
    if (!add(popup, rows[i])) return false;
  }
  if (plainroot_ui_widget_set_enabled_v1(rows[7], 0) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 360, 240)) return false;
  const auto open = dropdown ? plainroot_ui_dropdown_set_open_v1(popup, 1)
                             : plainroot_ui_menu_set_open_v1(popup, 1);
  if (open != PLAINROOT_UI_RESULT_OK || !layout(ui, 0, 0, 360, 240)) return false;
  auto row = bounds(rows.front());
  const auto panel = dropdown ? row : bounds(popup);
  const float gutter = direction == PLAINROOT_UI_TEXT_RTL ? panel.x + 2 : panel.x + panel.width - 2;
  auto send_pointer = [&](uint32_t type, float x, float y) {
    const auto e = event(type, x, y);
    uint8_t handled = 0;
    return plainroot_ui_context_handle_event_v2(ui, &e, &handled) == PLAINROOT_UI_RESULT_OK &&
           handled && layout(ui, 0, 0, 360, 240);
  };
  if (!require(send_pointer(PLAINROOT_UI_EVENT_POINTER_DOWN, gutter, row.y + 7) &&
               send_pointer(PLAINROOT_UI_EVENT_POINTER_MOVE, -10, 260) &&
               send_pointer(PLAINROOT_UI_EVENT_POINTER_UP, -10, 260) &&
               bounds(rows.front()).y < row.y && bounds(rows.back()).y < 240,
               "dragging the popup thumb outside its track reveals the final row")) return false;
  if (!require(send_pointer(PLAINROOT_UI_EVENT_POINTER_DOWN, gutter, row.y + 7) &&
               near(bounds(rows.front()).y, row.y), "clicking the track pages back to the first row"))
    return false;
  // Closing and reopening while the pointer is held ends the old drag.
  const auto toggle = [&](bool open) {
    return (dropdown ? plainroot_ui_dropdown_set_open_v1(popup, open)
                     : plainroot_ui_menu_set_open_v1(popup, open)) == PLAINROOT_UI_RESULT_OK;
  };
  const auto move = event(PLAINROOT_UI_EVENT_POINTER_MOVE, -10, 260);
  if (!require(toggle(false) && toggle(true) && layout(ui, 0, 0, 360, 240) &&
               plainroot_ui_context_handle_event_v1(ui, &move) == PLAINROOT_UI_RESULT_OK &&
               layout(ui, 0, 0, 360, 240) && near(bounds(rows.front()).y, row.y),
               "a reopened popup does not inherit the previous pointer drag")) return false;
  auto focus_after = [&](std::string_view prefix, size_t index) {
    plainroot_ui_accessibility_info_v1 info{};
    info.struct_size = sizeof(info);
    return plainroot_ui_context_insert_text_v1(ui, prefix.data(), prefix.size()) == PLAINROOT_UI_RESULT_OK &&
           layout(ui, 0, 0, 360, 240) &&
           plainroot_ui_widget_accessibility_v1(rows[index], &info) == PLAINROOT_UI_RESULT_OK &&
           (info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) && bounds(rows[index]).y >= 0 &&
           bounds(rows[index]).y + bounds(rows[index]).height <= 240;
  };
  return require(focus_after("é", 4) && focus_after("é", 22) && focus_after("cr", 22),
                 "prefix search folds Unicode, skips disabled rows, cycles, and scrolls into view");
}

bool check_menu_size(float width, float height, uint32_t direction) {
  Context context(direction, direction == PLAINROOT_UI_TEXT_RTL ? "ar" : "en");
  if (!require(static_cast<bool>(context) && disable_motion(context.get()),
               "menu test context creation"))
    return false;
  auto* ui = context.get();
  auto* root = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
  auto* trigger = plainroot_ui_button_create_v1(
      ui, "Actions", 7, 0.0F, nullptr, nullptr);
  auto* menu = plainroot_ui_menu_create_v1(ui, nullptr, 0.0F);
  auto* parent_item = plainroot_ui_menu_item_create_v1(
      ui, "Open recently used project workspaces", 37, 0.0F, nullptr, nullptr);
  auto* submenu = plainroot_ui_menu_create_v1(ui, nullptr, 0.0F);
  auto* child_item = plainroot_ui_menu_item_create_v1(
      ui, "Open recently used project workspaces", 37, 0.0F, nullptr, nullptr);
  const bool tree_ready = root != nullptr && trigger != nullptr &&
      menu != nullptr && parent_item != nullptr && submenu != nullptr &&
      child_item != nullptr && add(root, trigger) && add(menu, parent_item) &&
      add(submenu, child_item) &&
      plainroot_ui_menu_item_set_submenu_v1(parent_item, submenu) ==
          PLAINROOT_UI_RESULT_OK &&
      plainroot_ui_context_set_root_v1(ui, root) == PLAINROOT_UI_RESULT_OK &&
      plainroot_ui_menu_set_position_v1(
          menu, width - 80.0F, height * 0.35F) == PLAINROOT_UI_RESULT_OK &&
      plainroot_ui_menu_set_open_v1(menu, 1) == PLAINROOT_UI_RESULT_OK;
  if (!require(tree_ready, "creates and opens a nested action menu") ||
      !layout(ui, 0.0F, 0.0F, width, height))
    return false;

  const auto parent_bounds = bounds(menu);
  if (!require(inside_viewport(parent_bounds, width, height, kPopupInset),
               "root menu stays inside the popup viewport"))
    return false;
  const bool panels_need_vertical_fallback =
      parent_bounds.width * 2.0F > width - 2.0F * kPopupInset;

  if (!require(plainroot_ui_menu_set_open_v1(submenu, 1) ==
                   PLAINROOT_UI_RESULT_OK,
               "opens the nested menu") ||
      !layout(ui, 0.0F, 0.0F, width, height))
    return false;

  const auto child_bounds = bounds(submenu);
  if (!require(inside_viewport(child_bounds, width, height, kPopupInset),
               "nested menu stays inside the popup viewport") ||
      !require(!overlaps(parent_bounds, child_bounds),
               "nested menu does not cover its parent"))
    return false;

  const bool horizontally_separated =
      parent_bounds.x + parent_bounds.width <= child_bounds.x + 0.01F ||
      child_bounds.x + child_bounds.width <= parent_bounds.x + 0.01F;
  const bool vertically_separated =
      parent_bounds.y + parent_bounds.height <= child_bounds.y + 0.01F ||
      child_bounds.y + child_bounds.height <= parent_bounds.y + 0.01F;
  if (panels_need_vertical_fallback) {
    if (!require(vertically_separated,
                 "menus stack when two panels cannot fit side by side"))
      return false;
  }
  if (!panels_need_vertical_fallback &&
      !require(horizontally_separated,
               "submenus cascade beside their parent when space allows"))
    return false;

  const auto parent_item_bounds = bounds(parent_item);
  auto down = event(PLAINROOT_UI_EVENT_POINTER_DOWN,
                    parent_item_bounds.x + parent_item_bounds.width * 0.5F,
                    parent_item_bounds.y + parent_item_bounds.height * 0.5F);
  auto up = event(PLAINROOT_UI_EVENT_POINTER_UP, down.x, down.y);
  if (!require(plainroot_ui_context_handle_event_v1(ui, &down) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_handle_event_v1(ui, &up) ==
                   PLAINROOT_UI_RESULT_OK,
               "parent item can be activated while its submenu is open"))
    return false;
  uint32_t child_open = 1;
  uint32_t parent_open = 0;
  return require(plainroot_ui_menu_get_open_v1(submenu, &child_open) ==
                     PLAINROOT_UI_RESULT_OK && child_open == 0 &&
                     plainroot_ui_menu_get_open_v1(menu, &parent_open) ==
                     PLAINROOT_UI_RESULT_OK && parent_open == 1,
                 "activating the parent item closes only the nested menu");
}

bool check_menu_tracks_scrolled_anchor(float width, float height,
                                       uint32_t direction) {
  Context context(direction, direction == PLAINROOT_UI_TEXT_RTL ? "ar" : "en");
  if (!require(static_cast<bool>(context) && disable_motion(context.get()),
               "anchored menu test context creation"))
    return false;
  auto* ui = context.get();
  auto* scroll = plainroot_ui_vertical_scroll_area_create_v1(
      ui, width, height, 0.0F);
  auto* content = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 8.0F, 0.0F);
  auto* trigger = plainroot_ui_button_create_v1(
      ui, "Open actions", 12, 0.0F, nullptr, nullptr);
  auto* menu = plainroot_ui_menu_create_v1(ui, nullptr, 0.0F);
  if (!require(scroll != nullptr && content != nullptr &&
                   trigger != nullptr && menu != nullptr,
               "creates scroll view, trigger, and menu") ||
      !add(scroll, content))
    return false;
  for (size_t index = 0; index < 5; ++index) {
    auto* spacer = plainroot_ui_label_create_v1(
        ui, "Scrollable content above the menu trigger", 40,
        PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0.0F);
    if (!add(content, spacer)) return false;
  }
  if (!add(content, trigger)) return false;
  for (size_t index = 0; index < 48; ++index) {
    auto* spacer = plainroot_ui_label_create_v1(
        ui, "Scrollable content below the menu trigger", 40,
        PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0.0F);
    if (!add(content, spacer)) return false;
  }
  plainroot_ui_widget* last_item = nullptr;
  for (size_t index = 0; index < 7; ++index) {
    auto* item = plainroot_ui_menu_item_create_v1(
        ui, "Long action that makes this popup scrollable", 44,
        0.0F, nullptr, nullptr);
    if (!add(menu, item)) return false;
    last_item = item;
  }
  if (!require(plainroot_ui_menu_set_anchor_v1(menu, trigger) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_set_root_v1(ui, scroll) ==
                       PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_scroll_area_set_offset_v1(
                       scroll, 0.0F, 0.0F) == PLAINROOT_UI_RESULT_OK,
               "configures an anchored menu in a scroll view") ||
      !layout(ui, 0.0F, 0.0F, width, height))
    return false;

  const auto anchor_initial = bounds(trigger);
  if (!require(anchor_initial.y > 80.0F && anchor_initial.y < height * 0.5F,
               "menu trigger begins inside the scroll viewport") ||
      !require(plainroot_ui_menu_set_open_v1(menu, 1) ==
                   PLAINROOT_UI_RESULT_OK,
               "opens the anchored menu") ||
      !layout(ui, 0.0F, 0.0F, width, height))
    return false;

  // A resize can shorten the open popup after keyboard focus has moved.
  if (!press_key(ui, PLAINROOT_UI_KEY_UP) ||
      plainroot_ui_menu_set_max_height_v1(menu, 92) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, width, height) ||
      !require(row_inside(bounds(last_item), bounds(menu)),
               "a constrained menu keeps its keyboard-focused last item visible"))
    return false;

  auto anchor = bounds(trigger);
  auto popup = bounds(menu);
  const auto touches_anchor = [](const plainroot_ui_rect_v1& menu_bounds,
                                 const plainroot_ui_rect_v1& anchor_bounds) {
    return near(menu_bounds.y, anchor_bounds.y + anchor_bounds.height, 0.5F) ||
           near(menu_bounds.y + menu_bounds.height, anchor_bounds.y, 0.5F);
  };
  if (!require(touches_anchor(popup, anchor),
               "oversized anchored menu uses available space without detaching"))
    return false;

  if (!require(plainroot_ui_context_handle_scroll_v1(
                   ui, width - 2.0F, height - 20.0F, 0.0F, 24.0F) ==
                   PLAINROOT_UI_RESULT_OK,
               "scrolls the page while the pointer is outside the popup") ||
      !layout(ui, 0.0F, 0.0F, width, height))
    return false;
  anchor = bounds(trigger);
  popup = bounds(menu);
  if (!require(anchor.y < anchor_initial.y,
               "page scrolling moves the menu trigger") ||
      !require(touches_anchor(popup, anchor),
               "open popup follows its trigger while the page scrolls"))
    return false;

  if (!require(plainroot_ui_context_handle_scroll_v1(
                   ui, width - 2.0F, height - 20.0F, 0.0F, 1000.0F) ==
                   PLAINROOT_UI_RESULT_OK,
               "scrolls the trigger completely out of view") ||
      !layout(ui, 0.0F, 0.0F, width, height))
    return false;
  uint32_t is_open = 1;
  return require(plainroot_ui_menu_get_open_v1(menu, &is_open) ==
                     PLAINROOT_UI_RESULT_OK && is_open == 0,
                 "popup closes when its trigger scrolls out of view");
}

bool check_anchored_menu_flips_at_logical_edge(uint32_t direction) {
  constexpr float width = 390.0F;
  constexpr float height = 844.0F;
  Context context(direction, direction == PLAINROOT_UI_TEXT_RTL ? "ar" : "en");
  if (!require(static_cast<bool>(context) && disable_motion(context.get()),
               "edge-anchored menu context creation"))
    return false;
  auto* ui = context.get();
  auto* root = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_HORIZONTAL, 0.0F, 1.0F);
  auto* spacer = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 0.0F);
  auto* trigger_alignment = plainroot_ui_alignment_create_v1(
      ui, PLAINROOT_UI_ALIGN_STRETCH, PLAINROOT_UI_ALIGN_START, 0.0F);
  auto* trigger = plainroot_ui_button_create_v1(
      ui, "More", 4, 0.0F, nullptr, nullptr);
  auto* menu = plainroot_ui_menu_create_v1(ui, nullptr, 0.0F);
  auto* item = plainroot_ui_menu_item_create_v1(
      ui, "Open", 4, 0.0F, nullptr, nullptr);
  if (!require(root != nullptr && spacer != nullptr && trigger != nullptr &&
                   trigger_alignment != nullptr && menu != nullptr &&
                   item != nullptr &&
                   plainroot_ui_widget_set_flex_v1(spacer, 1.0F) ==
                       PLAINROOT_UI_RESULT_OK &&
                   add(root, spacer) && add(root, trigger_alignment) &&
                   add(trigger_alignment, trigger) && add(menu, item) &&
                   plainroot_ui_menu_set_anchor_v1(menu, trigger) ==
                       PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_set_root_v1(ui, root) ==
                       PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_menu_set_open_v1(menu, 1) ==
                       PLAINROOT_UI_RESULT_OK,
               "creates an anchored popup at the logical trailing edge") ||
      !layout(ui, 0.0F, 0.0F, width, height))
    return false;

  const auto anchor = bounds(trigger);
  const auto popup = bounds(menu);
  const float safe_left = kPopupInset;
  const float safe_right = width - kPopupInset;
  const bool preferred_fits = direction == PLAINROOT_UI_TEXT_RTL
      ? anchor.x + anchor.width - popup.width >= safe_left
      : anchor.x + popup.width <= safe_right;
  const bool preferred_alignment = direction == PLAINROOT_UI_TEXT_RTL
      ? near(popup.x + popup.width, anchor.x + anchor.width, 0.5F)
      : near(popup.x, anchor.x, 0.5F);
  const bool flipped_alignment = direction == PLAINROOT_UI_TEXT_RTL
      ? near(popup.x, anchor.x + anchor.width, 0.5F)
      : near(popup.x + popup.width, anchor.x, 0.5F);
  return require(inside_viewport(popup, width, height, kPopupInset),
                 "edge-anchored menu remains inside the viewport") &&
      require(!overlaps(popup, anchor),
              "edge-anchored menu does not cover its trigger") &&
      require(preferred_fits ? preferred_alignment : flipped_alignment,
              "edge-anchored menu flips sides instead of detaching");
}

plainroot_ui_widget* make_overlay_content(plainroot_ui_context* context) {
  auto* root = plainroot_ui_box_create_v1(
      context, PLAINROOT_UI_AXIS_VERTICAL, 12.0F, 0.0F);
  auto* heading = plainroot_ui_label_create_v1(
      context, "Overlay title", 13, PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0.0F);
  auto* description = plainroot_ui_rich_text_create_v1(context, 0.0F, 0.0F);
  auto* action = plainroot_ui_button_create_v1(
      context, "Done", 4, 0.0F, nullptr, nullptr);
  if (root == nullptr || heading == nullptr || description == nullptr ||
      action == nullptr ||
      plainroot_ui_rich_text_append_v1(
          description, "This content adapts to the available window size.",
          49, PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, 0, nullptr, 0,
          nullptr, nullptr) != PLAINROOT_UI_RESULT_OK ||
      !add(root, heading) || !add(root, description) || !add(root, action))
    return nullptr;
  return root;
}

bool check_modal_sizes(float width, float height, uint32_t direction) {
  Context context(direction, direction == PLAINROOT_UI_TEXT_RTL ? "ar" : "en");
  if (!require(static_cast<bool>(context) && disable_motion(context.get()),
               "modal test context creation"))
    return false;
  auto* ui = context.get();
  auto* page = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
  auto* background = plainroot_ui_label_create_v1(
      ui, "Page", 4, PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0.0F);
  if (page == nullptr || background == nullptr || !add(page, background) ||
      plainroot_ui_context_set_root_v1(ui, page) != PLAINROOT_UI_RESULT_OK)
    return require(false, "creates the background for overlay layout tests");

  auto* dialog = make_overlay_content(ui);
  plainroot_ui_modal_options_v1 dialog_options{};
  dialog_options.struct_size = sizeof(dialog_options);
  dialog_options.width = 560.0F;
  if (dialog == nullptr ||
      plainroot_ui_context_show_modal_v1(
          ui, dialog, &dialog_options, nullptr, nullptr) !=
          PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, width, height))
    return require(false, "lays out a dialog at the reference viewport");
  const auto dialog_bounds = bounds(dialog);
  if (!require(inside_viewport(dialog_bounds, width, height),
               "dialog content stays inside the viewport") ||
      !require(near(dialog_bounds.x + dialog_bounds.width * 0.5F,
                    width * 0.5F, 1.0F) &&
                   near(dialog_bounds.y + dialog_bounds.height * 0.5F,
                        height * 0.5F, 1.0F),
               "dialog remains centered at the reference viewport") ||
      plainroot_ui_context_dismiss_modal_immediately_v1(ui) !=
          PLAINROOT_UI_RESULT_OK)
    return false;

  auto* bottom_sheet = make_overlay_content(ui);
  plainroot_ui_modal_options_v1 sheet_options{};
  sheet_options.struct_size = sizeof(sheet_options);
  if (bottom_sheet == nullptr ||
      plainroot_ui_context_show_sheet_v1(
          ui, bottom_sheet, PLAINROOT_UI_SHEET_BOTTOM, &sheet_options,
          nullptr, nullptr) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, width, height))
    return require(false, "lays out a bottom sheet at the reference viewport");
  const auto bottom_bounds = bounds(bottom_sheet);
  if (!inside_viewport(bottom_bounds, width, height)) {
    std::cerr << "bottom sheet content bounds: x=" << bottom_bounds.x
              << " y=" << bottom_bounds.y << " width=" << bottom_bounds.width
              << " height=" << bottom_bounds.height << " viewport=" << width
              << 'x' << height << '\n';
    require(false, "bottom sheet content stays inside the viewport");
    return false;
  }
  if (!require(bottom_bounds.y + bottom_bounds.height > height * 0.5F,
               "bottom sheet content remains anchored to the bottom") ||
      plainroot_ui_context_dismiss_modal_immediately_v1(ui) !=
          PLAINROOT_UI_RESULT_OK)
    return false;

  auto* adaptive = make_overlay_content(ui);
  if (!adaptive || plainroot_ui_context_show_sheet_v1(
          ui, adaptive, PLAINROOT_UI_SHEET_ADAPTIVE, &sheet_options,
          nullptr, nullptr) != PLAINROOT_UI_RESULT_OK)
    return require(false, "opens an adaptive sheet");
  for (float w : {390.0F, 768.0F, 1366.0F, 390.0F}) {
    if (!layout(ui, 0, 0, w, height)) return false;
    const auto rect = bounds(adaptive);
    if (w < 600.0F) {
      if (!require(near(rect.x + rect.width * 0.5F, w * 0.5F, 1.0F) &&
                       rect.y + rect.height > height * 0.8F,
                   "open adaptive sheet moves to the bottom on compact windows"))
        return false;
    } else if (!require(direction == PLAINROOT_UI_TEXT_RTL
                            ? rect.x + rect.width < w * 0.6F : rect.x > w * 0.4F,
                        "open adaptive sheet follows the logical end on resize"))
      return false;
  }
  if (plainroot_ui_context_dismiss_modal_immediately_v1(ui) != PLAINROOT_UI_RESULT_OK)
    return false;

  auto* side_sheet = make_overlay_content(ui);
  if (side_sheet == nullptr ||
      plainroot_ui_context_show_sheet_v1(
          ui, side_sheet, PLAINROOT_UI_SHEET_END, &sheet_options,
          nullptr, nullptr) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, width, height))
    return require(false, "lays out a side sheet at the reference viewport");
  const auto side_bounds = bounds(side_sheet);
  if (!require(inside_viewport(side_bounds, width, height),
               "side sheet content stays inside the viewport"))
    return false;
  if (width >= 600.0F && direction == PLAINROOT_UI_TEXT_LTR)
    return require(side_bounds.x > width * 0.4F,
                   "LTR end sheet enters from the right side");
  if (width >= 600.0F && direction == PLAINROOT_UI_TEXT_RTL)
    return require(side_bounds.x + side_bounds.width < width * 0.6F,
                   "RTL end sheet enters from the left side");
  return true;
}

}  // namespace

int main() {
  struct Viewport {
    float width;
    float height;
    const char* name;
  };
  constexpr std::array viewports{
      Viewport{390.0F, 844.0F, "phone portrait"},
      Viewport{844.0F, 390.0F, "phone landscape"},
      Viewport{768.0F, 1024.0F, "tablet portrait"},
      Viewport{1024.0F, 768.0F, "tablet landscape"},
      Viewport{1366.0F, 768.0F, "laptop"},
  };

  if (!check_drawer_focus_scrolls()) return 1;

  for (const auto direction : {PLAINROOT_UI_TEXT_LTR,
                               PLAINROOT_UI_TEXT_RTL}) {
    if (!check_popup_interaction(direction, true) || !check_popup_interaction(direction, false) ||
        !check_menu_toggle(direction) ||
        !check_anchored_menu_flips_at_logical_edge(direction)) return 1;
  }

  for (const auto& viewport :
       {Viewport{390.0F, 844.0F, "phone portrait"},
        Viewport{844.0F, 390.0F, "phone landscape"}}) {
    for (const auto direction : {PLAINROOT_UI_TEXT_LTR,
                                 PLAINROOT_UI_TEXT_RTL}) {
      std::cout << "Checking anchored menu scrolling at " << viewport.name
                << (direction == PLAINROOT_UI_TEXT_RTL ? " RTL\n" : " LTR\n");
      if (!check_menu_tracks_scrolled_anchor(
              viewport.width, viewport.height, direction))
        return 1;
    }
  }

  for (const auto& viewport : viewports) {
    std::cout << "Checking overlays at " << viewport.name << '\n';
    for (const auto direction : {PLAINROOT_UI_TEXT_LTR,
                                 PLAINROOT_UI_TEXT_RTL}) {
      if (!check_modal_tooltip_focus(viewport.width, viewport.height, direction) ||
          !check_dropdown_position(viewport.width, viewport.height, direction) ||
          !check_menu_size(viewport.width, viewport.height, direction) ||
          !check_modal_sizes(viewport.width, viewport.height, direction))
        return 1;
    }
  }
  std::cout << "UI adaptive overlay tests passed\n";
  return 0;
}
