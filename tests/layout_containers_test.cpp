#include "test_support.hpp"

#include <plainroot/render/text.h>
#include <plainroot/ui/tree.h>

#include <array>
#include <memory>
#include <string_view>

using namespace ui_test;

namespace {

void ignore_button_activation(void*, plainroot_ui_widget*) {}

bool check_tree_viewport_width(plainroot_ui_context* context, bool rtl) {
  auto* area = plainroot_ui_scroll_area_create_v1(context, 0, 0, 0);
  auto* tree = plainroot_ui_tree_create_v1(context, "Files", 5, 1, nullptr, nullptr);
  const std::string long_label(150, 'W');
  plainroot_ui_tree_node_v1 node{};
  node.struct_size = sizeof(node);
  node.id = 1;
  node.label_utf8 = long_label.c_str();
  node.label_length = static_cast<uint32_t>(long_label.size());
  node.enabled = node.visible = node.selectable = 1;
  node.children_state = PLAINROOT_UI_TREE_CHILDREN_LOADED;
  if (!tree || !add(area, tree) ||
      plainroot_ui_context_set_root_v1(context, area) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_tree_apply_nodes_v1(tree, &node, 1) != PLAINROOT_UI_RESULT_OK ||
      !layout(context, 0, 0, 390, 844))
    return false;
  if (!require(near(bounds(tree).width, 390),
               "a long tree label does not widen the scrolling viewport")) return false;

  std::array<plainroot_ui_tree_node_v1, 5> more_nodes;
  for (std::size_t index = 0; index < more_nodes.size(); ++index) {
    auto& additional = more_nodes[index];
    additional = node;
    additional.id = index + 2;
    additional.sibling_order = index + 1;
  }
  more_nodes[3].parent_id = 6;
  more_nodes[4].can_have_children = 1;
  if (plainroot_ui_tree_apply_nodes_v1(tree, more_nodes.data(), more_nodes.size()) != PLAINROOT_UI_RESULT_OK ||
      !layout(context, 0, 0, 390, 80) ||
      plainroot_ui_scroll_area_set_offset_v1(area, 0, 1000) != PLAINROOT_UI_RESULT_OK ||
      !layout(context, 0, 0, 390, 80)) return false;
  auto* last = plainroot_ui_tree_get_item_v1(tree, 6);
  plainroot_ui_rect_v1 row{};
  row.struct_size = sizeof(row);
  if (plainroot_ui_widget_visual_bounds_v1(last, &row) != PLAINROOT_UI_RESULT_OK) return false;
  const auto down = event(PLAINROOT_UI_EVENT_POINTER_DOWN, row.x + row.width / 2, row.y + row.height / 2);
  const auto up = event(PLAINROOT_UI_EVENT_POINTER_UP, down.x, down.y);
  uint64_t selected = 0;
  if (plainroot_ui_context_handle_event_v1(context, &down) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_handle_event_v1(context, &up) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_tree_get_selected_v1(tree, &selected) != PLAINROOT_UI_RESULT_OK ||
      !require(selected == 6, "tree pointer selection follows the scrolled row")) return false;
  std::array<unsigned, 2> gestures{};
  const auto capture = [](void* data, plainroot_ui_widget*, const plainroot_ui_event_v1* input,
                          std::uint8_t* handled) {
    auto& events = *static_cast<std::array<unsigned, 2>*>(data);
    if (input->type == PLAINROOT_UI_EVENT_POINTER_DOWN) ++events[0];
    if (input->type == PLAINROOT_UI_EVENT_POINTER_UP) ++events[1];
    *handled = PLAINROOT_UI_EVENT_HANDLED;
    return PLAINROOT_UI_RESULT_OK;
  };
  const auto release = event(PLAINROOT_UI_EVENT_POINTER_UP, down.x, 120);
  const float expander_x = rtl ? row.x + row.width - 18 : row.x + 18;
  const auto expand_down = event(PLAINROOT_UI_EVENT_POINTER_DOWN, expander_x, down.y);
  const auto expand_up = event(PLAINROOT_UI_EVENT_POINTER_UP, expander_x, down.y);
  plainroot_ui_tree_node_info_v1 info{};
  info.struct_size = sizeof(info);
  return plainroot_ui_widget_set_input_callbacks_v1(last, capture, nullptr, nullptr, &gestures) ==
             PLAINROOT_UI_RESULT_OK &&
         plainroot_ui_context_handle_event_v1(context, &down) == PLAINROOT_UI_RESULT_OK &&
         plainroot_ui_context_handle_event_v1(context, &release) == PLAINROOT_UI_RESULT_OK &&
         require(gestures[0] == 1 && gestures[1] == 1, "tree item input captures release outside the row") &&
         plainroot_ui_context_handle_event_v1(context, &expand_down) == PLAINROOT_UI_RESULT_OK &&
         plainroot_ui_context_handle_event_v1(context, &expand_up) == PLAINROOT_UI_RESULT_OK &&
         plainroot_ui_tree_get_node_info_v1(tree, 6, &info) == PLAINROOT_UI_RESULT_OK &&
         require(info.expanded && gestures[0] == 1 && gestures[1] == 1,
                 "the native expander still owns its pointer gesture") &&
         plainroot_ui_widget_set_input_callbacks_v1(last, nullptr, nullptr, nullptr, nullptr) ==
             PLAINROOT_UI_RESULT_OK;
}

bool check_fixed_scroll_scale(plainroot_ui_context* context) {
  auto* outer = plainroot_ui_scroll_area_create_v1(context, 0, 0, 0);
  auto* page = plainroot_ui_vertical_scroll_area_create_v1(context, 0, 0, 0);
  int activations = 0;
  auto* button = plainroot_ui_button_create_v1(context, "Select", 6, 0,
      [](void* data, plainroot_ui_widget*) { ++*static_cast<int*>(data); }, &activations);
  if (!add(outer, page) || !add(page, button) ||
      plainroot_ui_context_set_root_v1(context, outer) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_scroll_area_set_content_size_v1(outer, 600, 400) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_scroll_area_set_content_scale_v1(outer, 0.5F) !=
          PLAINROOT_UI_RESULT_OK || !layout(context, 20, 10, 360, 260))
    return false;
  plainroot_ui_rect_v1 visual{};
  visual.struct_size = sizeof(visual);
  if (!require(plainroot_ui_widget_visual_bounds_v1(page, &visual) ==
                       PLAINROOT_UI_RESULT_OK &&
                   near(bounds(page).width, 600) && near(visual.width, 300) &&
                   near(visual.height, 200) && near(visual.x, 50),
               "fixed scroll zoom preserves layout while centering scaled content"))
    return false;
  const auto down = event(PLAINROOT_UI_EVENT_POINTER_DOWN, 60, 15);
  const auto up = event(PLAINROOT_UI_EVENT_POINTER_UP, 60, 15);
  const auto outside = event(PLAINROOT_UI_EVENT_POINTER_DOWN, 365, 15);
  const auto outside_up = event(PLAINROOT_UI_EVENT_POINTER_UP, 365, 15);
  if (!require(plainroot_ui_context_handle_event_v1(context, &down) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_handle_event_v1(context, &up) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_handle_event_v1(context, &outside) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_handle_event_v1(context, &outside_up) == PLAINROOT_UI_RESULT_OK &&
                   activations == 1,
               "only the projected button is clickable"))
    return false;

  float scroll_x = 0.0F;
  float scroll_y = 0.0F;
  if (plainroot_ui_scroll_area_set_content_scale_v1(outer, 2.0F) != PLAINROOT_UI_RESULT_OK ||
      !layout(context, 20, 10, 360, 260) ||
      plainroot_ui_context_handle_scroll_v1(context, 60, 40, 0, 48) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_scroll_area_get_offset_v1(outer, &scroll_x, &scroll_y) !=
          PLAINROOT_UI_RESULT_OK ||
      !require(near(scroll_y, 48), "wheel scrolling reaches the enlarged preview"))
    return false;

  if (plainroot_ui_scroll_area_set_content_scale_v1(outer, 0) != PLAINROOT_UI_RESULT_OK ||
      !layout(context, 40, 30, 240, 200) ||
      plainroot_ui_widget_visual_bounds_v1(page, &visual) != PLAINROOT_UI_RESULT_OK ||
      !require(near(visual.width, 240) && near(visual.height, 160),
               "fit scale follows the available viewport"))
    return false;

  const std::unique_ptr<plainroot_render_command_list_v2,
      decltype(&plainroot_render_command_list_v2_destroy)> commands(
      plainroot_render_command_list_v2_create(),
      plainroot_render_command_list_v2_destroy);
  if (!commands || plainroot_ui_context_emit_v1(context, commands.get()) != PLAINROOT_UI_RESULT_OK ||
      !plainroot_render_command_list_v2_validate(commands.get()))
    return false;
  bool scaled = false;
  for (size_t index = 0; index < plainroot_render_command_list_v2_count(commands.get()); ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (!plainroot_render_command_list_v2_get(commands.get(), index, &command))
      return false;
    if (command.base.type == PLAINROOT_RENDER_COMMAND_PUSH_TRANSFORM)
      scaled = near(command.uv[0], 0.4F) && near(command.uv[3], 0.4F);
  }
  return require(scaled, "the fixed page paints through a scale transform");
}

bool check_keyboard_scroll(plainroot_ui_context* context) {
  auto* area = plainroot_ui_scroll_area_create_v1(context, 200, 150, 0);
  auto* label = plainroot_ui_label_create_v1(
      context, "Static content", 14, PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0);
  const auto focus = [&] {
    return plainroot_ui_widget_accessibility_perform_action_v1(
        area, PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS);
  };
  if (!add(area, label) ||
      plainroot_ui_context_set_root_v1(context, area) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_scroll_area_set_content_size_v1(area, 600, 400) != PLAINROOT_UI_RESULT_OK ||
      !layout(context, 0, 0, 200, 150) ||
      !require(focus() == PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "legacy scrolling areas keep their focus order") ||
      plainroot_ui_scroll_area_set_keyboard_navigation_v1(area, 1) != PLAINROOT_UI_RESULT_OK ||
      focus() != PLAINROOT_UI_RESULT_OK)
    return false;

  auto page = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_PAGE_DOWN);
  float x = 0, y = 0;
  if (plainroot_ui_context_handle_event_v1(context, &page) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_scroll_area_get_offset_v1(area, &x, &y) != PLAINROOT_UI_RESULT_OK ||
      !require(x == 0 && y > 0, "Page Down scrolls a focused area vertically"))
    return false;
  const auto thumb_top = [&]() {
    if (!layout(context, 0, 0, 200, 150)) return -1.0F;
    const std::unique_ptr<plainroot_render_command_list_v2,
        decltype(&plainroot_render_command_list_v2_destroy)>
        commands(plainroot_render_command_list_v2_create(), plainroot_render_command_list_v2_destroy);
    if (!commands || plainroot_ui_context_emit_v1(context, commands.get()) != PLAINROOT_UI_RESULT_OK)
      return -1.0F;
    for (size_t index = 0; index < plainroot_render_command_list_v2_count(commands.get()); ++index) {
      plainroot_render_command_v2 command{};
      command.struct_size = sizeof(command);
      if (plainroot_render_command_list_v2_get(commands.get(), index, &command) &&
          command.base.type == PLAINROOT_RENDER_COMMAND_RECTANGLE &&
          command.base.x > 180 && near(command.base.width, 8) &&
          command.base.height > 20 && command.base.height < 100)
        return command.base.y;
    }
    return -1.0F;
  };
  const float previous_thumb_top = thumb_top();
  auto down = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_DOWN);
  uint8_t handling = PLAINROOT_UI_EVENT_UNHANDLED;
  if (plainroot_ui_context_handle_event_v2(context, &down, &handling) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_scroll_area_get_offset_v1(area, &x, &y) != PLAINROOT_UI_RESULT_OK ||
      !require(handling != PLAINROOT_UI_EVENT_UNHANDLED && previous_thumb_top >= 0 &&
               thumb_top() > previous_thumb_top, "Down moves the rendered scrollbar thumb"))
    return false;

  page.modifiers = PLAINROOT_UI_MODIFIER_SHIFT;
  const float previous_y = y;
  const auto home = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_HOME);
  return plainroot_ui_context_handle_event_v1(context, &page) == PLAINROOT_UI_RESULT_OK &&
      plainroot_ui_scroll_area_get_offset_v1(area, &x, &y) == PLAINROOT_UI_RESULT_OK &&
      require(x > 0 && y == previous_y, "Shift+Page Down scrolls across a two-axis area") &&
      plainroot_ui_context_handle_event_v1(context, &home) == PLAINROOT_UI_RESULT_OK &&
      plainroot_ui_scroll_area_get_offset_v1(area, &x, &y) == PLAINROOT_UI_RESULT_OK &&
      require(x > 0 && y == 0, "Home resets the vertical thumb in a two-axis area") &&
      plainroot_ui_scroll_area_set_keyboard_navigation_v1(area, 0) == PLAINROOT_UI_RESULT_OK &&
      require(focus() == PLAINROOT_UI_RESULT_INVALID_ARGUMENT, "removes the explicit focus stop") &&
      layout(context, 0, 0, 200, 150);
}

bool check_resize_scroll_focus(plainroot_ui_context* context) {
  auto* area = plainroot_ui_vertical_scroll_area_create_v1(context, 0, 0, 1);
  auto* grid = plainroot_ui_adaptive_grid_create_v1(context, 80, 6, 6, 0, 1);
  std::array<plainroot_ui_widget*, 40> buttons{};
  for (auto& button : buttons) {
    button = plainroot_ui_button_create_v1(
        context, "File", 4, 1, ignore_button_activation, nullptr);
    if (!add(grid, button)) return false;
  }
  auto* target = buttons[15];
  const auto focus_state = [&] {
    plainroot_ui_accessibility_info_v1 info{};
    info.struct_size = sizeof(info);
    return plainroot_ui_widget_accessibility_v1(target, &info) ==
        PLAINROOT_UI_RESULT_OK ? info.state : 0U;
  };
  constexpr auto showing_focus =
      PLAINROOT_UI_WIDGET_STATE_FOCUSED | PLAINROOT_UI_WIDGET_STATE_SHOWING;
  if (!add(area, grid) ||
      plainroot_ui_context_set_root_v1(context, area) != PLAINROOT_UI_RESULT_OK ||
      !layout(context, 0, 0, 180, 96) ||
      plainroot_ui_widget_accessibility_perform_action_v1(
          target, PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS) != PLAINROOT_UI_RESULT_OK ||
      !layout(context, 0, 0, 180, 96) ||
      !require((focus_state() & showing_focus) == showing_focus,
               "focusing a distant grid item scrolls its row into view") ||
      !layout(context, 0, 0, 360, 96) ||
      !require((focus_state() & showing_focus) == showing_focus,
               "a resize keeps the focused grid item in view after reflow"))
    return false;

  float x = 0, previous_offset = 0, next_offset = 0;
  return plainroot_ui_scroll_area_set_offset_v1(area, 0, 4000) == PLAINROOT_UI_RESULT_OK &&
      layout(context, 0, 0, 360, 96) &&
      require((focus_state() & showing_focus) == PLAINROOT_UI_WIDGET_STATE_FOCUSED,
              "explicit scrolling can leave the focused grid item offscreen") &&
      plainroot_ui_scroll_area_get_offset_v1(area, &x, &previous_offset) == PLAINROOT_UI_RESULT_OK &&
      layout(context, 0, 0, 368, 96) &&
      plainroot_ui_scroll_area_get_offset_v1(area, &x, &next_offset) == PLAINROOT_UI_RESULT_OK &&
      require(near(next_offset, previous_offset) &&
              (focus_state() & showing_focus) == PLAINROOT_UI_WIDGET_STATE_FOCUSED,
              "a resize preserves deliberate scrolling away from the focused item");
}

bool check_rtl_scroll_focus(plainroot_ui_context* context) {
  auto* area = plainroot_ui_scroll_area_create_v1(context, 180, 90, 0);
  auto* row = plainroot_ui_box_create_v1(context, PLAINROOT_UI_AXIS_HORIZONTAL, 12, 0);
  auto* first = plainroot_ui_button_create_v1(context, "First", 5, 1, ignore_button_activation, nullptr);
  auto* second = plainroot_ui_button_create_v1(context, "Second", 6, 1, ignore_button_activation, nullptr);
  if (!add(row, first) || !add(row, second) || !add(area, row) ||
      plainroot_ui_scroll_area_set_content_size_v1(area, 380, 75) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_set_root_v1(context, area) != PLAINROOT_UI_RESULT_OK ||
      !layout(context, 0, 0, 200, 90) ||
      plainroot_ui_widget_accessibility_perform_action_v1(first, PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS)
          != PLAINROOT_UI_RESULT_OK)
    return false;
  const auto down = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_TAB);
  const auto up = event(PLAINROOT_UI_EVENT_KEY_UP, 0, 0, PLAINROOT_UI_KEY_TAB);
  float x = 0.0F;
  float y = 0.0F;
  return plainroot_ui_context_handle_event_v1(context, &down) == PLAINROOT_UI_RESULT_OK &&
      plainroot_ui_context_handle_event_v1(context, &up) == PLAINROOT_UI_RESULT_OK &&
      plainroot_ui_scroll_area_get_offset_v1(area, &x, &y) == PLAINROOT_UI_RESULT_OK &&
      layout(context, 0, 0, 200, 90) &&
      require(x > 0 && bounds(second).x >= 0 && bounds(second).x + bounds(second).width <= 200,
              "Tab reveals the next button to the left in RTL scroll areas");
}

bool check_toolbar(plainroot_ui_context* context, bool rtl) {
  constexpr std::string_view name = "Viewport actions";
  auto* toolbar = plainroot_ui_toolbar_create_v1(
      context, name.data(), name.size(), 0);
  constexpr std::array icons{PLAINROOT_UI_ICON_DEVICES,
                             PLAINROOT_UI_ICON_SCREEN_ROTATION,
                             PLAINROOT_UI_ICON_END_PANEL};
  std::array<plainroot_ui_widget*, icons.size()> buttons{};
  for (size_t index = 0; index < buttons.size(); ++index) {
    buttons[index] = plainroot_ui_icon_button_create_v1(
        context, icons[index], "Action", 6, 0, ignore_button_activation, nullptr);
    if (!add(toolbar, buttons[index])) return false;
  }
  plainroot_ui_accessibility_info_v1 info{};
  info.struct_size = sizeof(info);
  if (!require(plainroot_ui_context_set_root_v1(context, toolbar) ==
                       PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_widget_accessibility_v1(toolbar, &info) ==
                       PLAINROOT_UI_RESULT_OK &&
                   info.role == PLAINROOT_UI_WIDGET_TOOLBAR && info.name_utf8 &&
                   std::string_view(info.name_utf8, info.name_length) == name,
               "toolbar exposes its role and accessible group name") ||
      !layout(context, 0, 0, 260, 116))
    return false;
  const auto first = bounds(buttons.front());
  const auto last = bounds(buttons.back());
  if (!require(near(first.y, last.y) && (rtl ? first.x > last.x : first.x < last.x),
               "toolbar displays actions in one row in logical order") ||
      !layout(context, 0, 0, 108, 116))
    return false;
  if (!require(bounds(buttons.back()).y > bounds(buttons.front()).y,
               "toolbar wraps actions when available width shrinks"))
    return false;
  if (plainroot_ui_toolbar_set_end_slot_v1(toolbar, 1) != PLAINROOT_UI_RESULT_OK ||
      !layout(context, 0, 0, 108, 116))
    return false;
  const auto aligned_last = bounds(buttons.back());
  if (!require(aligned_last.y > bounds(buttons.front()).y &&
                   (rtl ? near(aligned_last.x, 8)
                        : near(aligned_last.x + aligned_last.width, 100)),
               "toolbar keeps its end slot at the logical end even when it wraps"))
    return false;

  plainroot_ui_theme_v1 theme{};
  theme.struct_size = sizeof(theme);
  const std::unique_ptr<plainroot_render_command_list_v2,
      decltype(&plainroot_render_command_list_v2_destroy)> commands(
      plainroot_render_command_list_v2_create(),
      plainroot_render_command_list_v2_destroy);
  if (!commands ||
      plainroot_ui_theme_default_v1(PLAINROOT_UI_THEME_LIGHT, &theme) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_set_theme_v1(context, &theme) != PLAINROOT_UI_RESULT_OK ||
      !layout(context, 0, 0, 260, 116) ||
      plainroot_ui_context_emit_v1(context, commands.get()) != PLAINROOT_UI_RESULT_OK)
    return false;
  uint64_t icon_font = 0;
  size_t icon_count = 0;
  for (size_t index = 0; index < plainroot_render_command_list_v2_count(commands.get()); ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (!plainroot_render_command_list_v2_get(commands.get(), index, &command))
      return false;
    if (command.base.type != PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT) continue;
    plainroot_render_text_glyph_v1 glyph{};
    glyph.struct_size = sizeof(glyph);
    plainroot_render_text_font_v2 font{};
    font.struct_size = sizeof(font);
    plainroot_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    if (!require(plainroot_render_text_layout_glyph_v1(command.layout, 0, &glyph) &&
                     glyph.glyph_id != 0 &&
                     plainroot_render_text_layout_glyph_font_v2(command.layout, 0, &font) &&
                     (icon_font == 0 || font.font_id == icon_font) &&
                     plainroot_render_text_layout_metrics_v1(command.layout, &metrics) &&
                     near(metrics.font_size, 24),
                 "toolbar icons keep their symbol face and size after a theme change"))
      return false;
    icon_font = font.font_id;
    ++icon_count;
  }
  return require(icon_count == buttons.size(), "toolbar renders every icon");
}

bool check_centered_row(plainroot_ui_context* context, bool rtl) {
  auto* row = plainroot_ui_centered_row_create_v1(context, 8.0F, 0.0F);
  std::array<plainroot_ui_widget*, 3> regions{};
  constexpr std::array<float, 3> widths{48.0F, 120.0F, 144.0F};
  for (size_t index = 0; index < regions.size(); ++index) {
    regions[index] = plainroot_ui_box_create_v1(
        context, PLAINROOT_UI_AXIS_HORIZONTAL, 0, 0);
    if (!add(row, regions[index]) ||
        plainroot_ui_widget_set_minimum_size_v1(
            regions[index], widths[index], 20) != PLAINROOT_UI_RESULT_OK)
      return false;
  }
  if (plainroot_ui_context_set_root_v1(context, row) != PLAINROOT_UI_RESULT_OK ||
      !layout(context, 0, 0, 768, 36))
    return false;
  const auto center = bounds(regions[1]);
  if (!require(near(center.x + center.width * 0.5F, 384),
               "centered row uses the whole row's midpoint"))
    return false;

  if (!layout(context, 0, 0, 390, 36)) return false;
  const auto start = bounds(regions[0]);
  const auto title = bounds(regions[1]);
  const auto end = bounds(regions[2]);
  if (!require(rtl ? near(start.x + start.width, 390) && near(end.x, 0)
                   : near(start.x, 0) && near(end.x + end.width, 390),
               "side slots follow logical direction") ||
      !require(rtl ? near(title.x, end.x + end.width + 8)
                   : near(title.x + title.width, end.x - 8),
               "the center shifts enough to clear the wider side"))
    return false;

  if (!layout(context, 0, 0, 100, 36)) return false;
  return require(near(bounds(regions[1]).width, 0),
                 "side regions retain the available room under pressure");
}

bool check_independent_split_scroll(plainroot_ui_context* context,
                                    uint32_t direction) {
  auto* split = plainroot_ui_split_pane_create_v1(
      context, PLAINROOT_UI_AXIS_HORIZONTAL, 0.5F, 180.0F, 180.0F, 8.0F,
      0.0F);
  std::array<plainroot_ui_widget*, 2> panes{};
  for (size_t pane_index = 0; pane_index < panes.size(); ++pane_index) {
    panes[pane_index] = plainroot_ui_vertical_scroll_area_create_v1(
        context, 0.0F, 0.0F, 1.0F);
    auto* content = plainroot_ui_box_create_v1(
        context, PLAINROOT_UI_AXIS_VERTICAL, 4.0F, 0.0F);
    if (!require(panes[pane_index] != nullptr && content != nullptr &&
                     add(panes[pane_index], content),
                 "creates an independently scrollable split pane"))
      return false;
    for (size_t row = 0; row < 24; ++row) {
      auto* text = plainroot_ui_label_create_v1(
          context, "Scrollable pane content", 22,
          PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0.0F);
      if (!add(content, text)) return false;
    }
    if (!add(split, panes[pane_index])) return false;
  }
  if (!require(split != nullptr &&
                   plainroot_ui_context_set_root_v1(context, split) ==
                       PLAINROOT_UI_RESULT_OK &&
                   layout(context, 0.0F, 0.0F, 768.0F, 320.0F),
               "lays out the independent split panes"))
    return false;
  const auto first = bounds(panes[0]);
  const auto second = bounds(panes[1]);
  const bool correct_order = direction == PLAINROOT_UI_TEXT_RTL
      ? first.x > second.x : first.x < second.x;
  if (!require(correct_order && first.width > 180.0F &&
                   second.width > 180.0F,
               "split pane order follows logical direction"))
    return false;

  const float divider_center = direction == PLAINROOT_UI_TEXT_RTL
      ? first.x - 4.0F
      : first.x + first.width + 4.0F;
  const float divider_y = first.y + first.height * 0.5F;
  auto pointer_down = event(PLAINROOT_UI_EVENT_POINTER_DOWN,
                            divider_center, divider_y);
  auto pointer_move = event(PLAINROOT_UI_EVENT_POINTER_MOVE,
                            divider_center + 24.0F, divider_y);
  auto pointer_up = event(PLAINROOT_UI_EVENT_POINTER_UP,
                          divider_center + 24.0F, divider_y);
  if (!require(plainroot_ui_context_handle_event_v1(context, &pointer_down) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_handle_event_v1(context, &pointer_move) ==
                       PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_handle_event_v1(context, &pointer_up) ==
                       PLAINROOT_UI_RESULT_OK,
               "pointer can drag the split divider"))
    return false;
  float ratio = 0.0F;
  if (!require(plainroot_ui_split_pane_get_ratio_v1(split, &ratio) ==
                   PLAINROOT_UI_RESULT_OK &&
                   (direction == PLAINROOT_UI_TEXT_RTL ? ratio < 0.5F
                                                       : ratio > 0.5F),
               "pointer resizing follows physical direction in both layouts"))
    return false;

  if (!require(plainroot_ui_split_pane_set_ratio_v1(split, 0.5F) ==
                   PLAINROOT_UI_RESULT_OK &&
                   layout(context, 0.0F, 0.0F, 768.0F, 320.0F),
               "resets the split divider before keyboard input"))
    return false;
  auto arrow_right = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0.0F, 0.0F,
                           PLAINROOT_UI_KEY_RIGHT);
  if (!require(plainroot_ui_context_handle_event_v1(context, &arrow_right) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_split_pane_get_ratio_v1(split, &ratio) ==
                       PLAINROOT_UI_RESULT_OK &&
                   (direction == PLAINROOT_UI_TEXT_RTL ? ratio < 0.5F
                                                       : ratio > 0.5F),
               "Right moves the split divider right in both layouts"))
    return false;
  if (!layout(context, 0.0F, 0.0F, 768.0F, 320.0F))
    return false;

  float first_x = 0.0F;
  float first_y = 0.0F;
  float second_x = 0.0F;
  float second_y = 0.0F;
  if (!require(plainroot_ui_scroll_area_set_offset_v1(
                   panes[0], 0.0F, 100.0F) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_scroll_area_get_offset_v1(
                       panes[0], &first_x, &first_y) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_scroll_area_get_offset_v1(
                       panes[1], &second_x, &second_y) == PLAINROOT_UI_RESULT_OK &&
                   first_y > 50.0F && near(second_y, 0.0F),
               "scrolling one pane leaves the other at its own position"))
    return false;
  if (!require(plainroot_ui_scroll_area_set_offset_v1(
                   panes[1], 0.0F, 150.0F) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_scroll_area_get_offset_v1(
                       panes[0], &first_x, &first_y) == PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_scroll_area_get_offset_v1(
                       panes[1], &second_x, &second_y) == PLAINROOT_UI_RESULT_OK &&
                   first_y > 50.0F && second_y > 100.0F,
               "each content pane retains an independent scroll offset"))
    return false;
  return layout(context, 0.0F, 0.0F, 768.0F, 320.0F);
}

} // namespace

int main() {
  Context context;
  if (!require(static_cast<bool>(context), "UI context creation")) return 1;
  auto* ui = context.get();

  auto* padding = plainroot_ui_padding_create_v1(ui, 7, 9, 11, 13, 0);
  auto* padded_label = plainroot_ui_label_create_v1(
      ui, "Padding", 7, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0);
  if (!add(padding, padded_label) ||
      !require(plainroot_ui_context_set_root_v1(ui, padding) ==
                   PLAINROOT_UI_RESULT_OK,
               "padding can be the root") ||
      !layout(ui, 10, 20, 200, 120)) return 1;
  auto padded = bounds(padded_label);
  if (!require(near(padded.x, 17) && near(padded.y, 29) &&
                   near(padded.width, 182) && near(padded.height, 98),
               "padding applies all four insets")) return 1;

  auto* alignment = plainroot_ui_alignment_create_v1(
      ui, PLAINROOT_UI_ALIGN_CENTER, PLAINROOT_UI_ALIGN_CENTER, 0);
  auto* aligned_label = plainroot_ui_label_create_v1(
      ui, "Center", 6, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0);
  if (!add(alignment, aligned_label) ||
      !require(plainroot_ui_context_set_root_v1(ui, alignment) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets the alignment test root") ||
      !layout(ui, 0, 0, 300, 160)) return 1;
  auto aligned = bounds(aligned_label);
  if (!require(near(aligned.x + aligned.width / 2, 150) &&
                   near(aligned.y + aligned.height / 2, 80),
               "alignment centers a natural-size child")) return 1;

  Context rtl_context(PLAINROOT_UI_TEXT_RTL, "ar");
  if (!require(static_cast<bool>(rtl_context), "RTL UI context creation"))
    return 1;
  auto* rtl_alignment = plainroot_ui_alignment_create_v1(
      rtl_context.get(), PLAINROOT_UI_ALIGN_START, PLAINROOT_UI_ALIGN_CENTER,
      0);
  auto* rtl_label = plainroot_ui_label_create_v1(
      rtl_context.get(), "RTL", 3, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0);
  if (!add(rtl_alignment, rtl_label) ||
      !require(plainroot_ui_context_set_root_v1(rtl_context.get(),
                                               rtl_alignment) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets the RTL alignment test root") ||
      !layout(rtl_context.get(), 10, 10, 240, 80)) return 1;
  const auto rtl_start = bounds(rtl_label);
  if (!require(near(rtl_start.x + rtl_start.width, 250),
               "logical START alignment uses the visual right edge in RTL"))
    return 1;
  auto* rtl_end_alignment = plainroot_ui_alignment_create_v1(
      rtl_context.get(), PLAINROOT_UI_ALIGN_END, PLAINROOT_UI_ALIGN_CENTER, 0);
  auto* rtl_end_label = plainroot_ui_label_create_v1(
      rtl_context.get(), "RTL", 3, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0);
  if (!add(rtl_end_alignment, rtl_end_label) ||
      !require(plainroot_ui_context_set_root_v1(rtl_context.get(),
                                               rtl_end_alignment) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets the RTL end-alignment test root") ||
      !layout(rtl_context.get(), 10, 10, 240, 80)) return 1;
  const auto rtl_end = bounds(rtl_end_label);
  if (!require(near(rtl_end.x, 10),
               "logical END alignment uses the visual left edge in RTL"))
    return 1;

  auto* grid = plainroot_ui_grid_create_v1(ui, 2, 12, 8, 0);
  plainroot_ui_widget* cells[4]{};
  for (int i = 0; i < 4; ++i) {
    const char* labels[] = {"One", "Two", "Three", "Four"};
    cells[i] = plainroot_ui_label_create_v1(
        ui, labels[i], static_cast<uint32_t>(std::char_traits<char>::length(labels[i])),
        PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0);
    if (!add(grid, cells[i])) return 1;
  }
  if (!require(plainroot_ui_context_set_root_v1(ui, grid) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets the grid test root") ||
      !layout(ui, 5, 6, 320, 180)) return 1;
  auto c0 = bounds(cells[0]);
  auto c1 = bounds(cells[1]);
  auto c2 = bounds(cells[2]);
  if (!require(c1.x > c0.x && near(c0.width, c1.width) && c2.y > c0.y,
               "grid positions equal columns and advances rows")) return 1;

  auto* overlay = plainroot_ui_overlay_create_v1(ui, 0);
  auto* overlay_a = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* overlay_b = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  if (!add(overlay, overlay_a) || !add(overlay, overlay_b) ||
      !require(plainroot_ui_context_set_root_v1(ui, overlay) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets the overlay test root") ||
      !layout(ui, 1, 2, 250, 90)) return 1;
  auto oa = bounds(overlay_a);
  auto ob = bounds(overlay_b);
  if (!require(near(oa.x, ob.x) && near(oa.y, ob.y) &&
                   near(oa.width, ob.width) && near(oa.height, ob.height),
               "overlay gives every child the same bounds")) return 1;

  auto* wrap = plainroot_ui_wrap_create_v1(ui, 8, 6, 0);
  auto* wrap_a = plainroot_ui_label_create_v1(
      ui, "First wrap item", 15, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0);
  auto* wrap_b = plainroot_ui_label_create_v1(
      ui, "Second wrap item", 16, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0);
  if (!add(wrap, wrap_a) || !add(wrap, wrap_b) ||
      !require(plainroot_ui_context_set_root_v1(ui, wrap) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets the wrap test root") ||
      !layout(ui, 0, 0, 145, 160)) return 1;
  auto wa = bounds(wrap_a);
  auto wb = bounds(wrap_b);
  if (!require(wb.y > wa.y, "wrap moves a non-fitting child to a new row"))
    return 1;

  auto* exact_wrap = plainroot_ui_wrap_create_v1(ui, 8, 6, 0);
  auto* exact_a = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* exact_b = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  constexpr float first_width = 80.054794F;
  constexpr float second_width = 79.014084F;
  if (!add(exact_wrap, exact_a) || !add(exact_wrap, exact_b) ||
      plainroot_ui_widget_set_minimum_size_v1(exact_a, first_width, 20) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_widget_set_minimum_size_v1(exact_b, second_width, 20) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_set_root_v1(ui, exact_wrap) != PLAINROOT_UI_RESULT_OK)
    return 1;
  for (const auto direction : {PLAINROOT_UI_TEXT_LTR, PLAINROOT_UI_TEXT_RTL}) {
    if (plainroot_ui_widget_set_text_direction_v1(exact_wrap, direction) != PLAINROOT_UI_RESULT_OK ||
        !layout(ui, 700, 10, first_width + 8 + second_width, 20) ||
        !require(near(bounds(exact_a).y, bounds(exact_b).y) && near(bounds(exact_b).height, 20),
                 "wrap keeps exactly fitting children at a translated origin"))
      return 1;
  }

  auto* adaptive = plainroot_ui_adaptive_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, PLAINROOT_UI_AXIS_HORIZONTAL, 600, 12,
      1);
  auto* adaptive_first = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  auto* adaptive_second = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  if (!add(adaptive, adaptive_first) || !add(adaptive, adaptive_second) ||
      !require(plainroot_ui_context_set_root_v1(ui, adaptive) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets the adaptive box test root"))
    return 1;
  const auto check_adaptive_size = [&](float width, float height,
                                       bool compact, const char* message) {
    if (!layout(ui, 0, 0, width, height)) return false;
    const auto first = bounds(adaptive_first);
    const auto second = bounds(adaptive_second);
    if (compact) {
      return require(near(first.x, second.x) && second.y > first.y,
                     message);
    }
    return require(near(first.y, second.y) && second.x > first.x, message);
  };
  if (!check_adaptive_size(390, 844, true,
                           "phone portrait uses the compact single-column layout") ||
      !check_adaptive_size(844, 390, false,
                           "phone landscape reflows at its available width") ||
      !check_adaptive_size(768, 1024, false,
                           "tablet portrait uses the expanded layout") ||
      !check_adaptive_size(1024, 768, false,
                           "tablet landscape keeps the expanded layout") ||
      !check_adaptive_size(1366, 768, false,
                           "laptop uses the expanded layout") ||
      !check_adaptive_size(768, 1366, false,
                           "laptop portrait follows its available window width"))
    return 1;

  auto* list_host = plainroot_ui_list_create_v1(ui, 0);
  auto* adaptive_row = plainroot_ui_list_item_create_v1(ui, 0);
  auto* device_row = plainroot_ui_adaptive_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, PLAINROOT_UI_AXIS_HORIZONTAL, 560, 8, 1);
  auto* device_label = plainroot_ui_label_create_v1(
      ui, "Device · vfat", 14, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 1);
  auto* device_actions = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_HORIZONTAL, 8, 0);
  auto* open_action = plainroot_ui_button_create_v1(
      ui, "Open", 4, 0, ignore_button_activation, nullptr);
  const auto attach = [](plainroot_ui_widget* parent,
                         plainroot_ui_widget* child, const char* message) {
    return require(parent != nullptr && child != nullptr &&
                       plainroot_ui_widget_add_child_v1(parent, child) ==
                           PLAINROOT_UI_RESULT_OK,
                   message);
  };
  if (!require(list_host != nullptr && adaptive_row != nullptr &&
                   device_row != nullptr && device_label != nullptr &&
                   device_actions != nullptr && open_action != nullptr,
               "responsive list row widgets are created") ||
      !attach(list_host, adaptive_row, "attach responsive list item") ||
      !attach(adaptive_row, device_row, "attach adaptive list row") ||
      !attach(device_row, device_label, "attach device label") ||
      !attach(device_row, device_actions, "attach row actions") ||
      !attach(device_actions, open_action, "attach row action button") ||
      !require(plainroot_ui_context_set_root_v1(ui, list_host) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets the responsive list test root"))
    return 1;
  const auto check_storage_row = [&](float width, float height, bool compact,
                                     const char* message) {
    if (!layout(ui, 0, 0, width, height)) return false;
    const auto row = bounds(adaptive_row);
    const auto label = bounds(device_label);
    const auto action = bounds(open_action);
    if (compact)
      return require(row.height > 56.0F &&
                         action.y >= label.y + label.height &&
                         action.y + action.height <= row.y + row.height,
                     message);
    return require(action.x >= label.x + label.width &&
                       action.y + action.height <= row.y + row.height,
                   message);
  };
  if (!check_storage_row(253, 120, true,
                         "narrow list item grows to fit its action") ||
      !check_storage_row(390, 844, true,
                         "phone portrait list item fits compact content") ||
      !check_storage_row(844, 390, false,
                         "phone landscape list item reflows to a row") ||
      !check_storage_row(768, 1024, false,
                         "tablet portrait list item fits expanded content") ||
      !check_storage_row(1024, 768, false,
                         "tablet landscape list item fits expanded content") ||
      !check_storage_row(1366, 768, false,
                         "laptop list item fits expanded content") ||
      !check_storage_row(768, 1366, false,
                         "laptop portrait list item fits expanded content"))
    return 1;

  auto* variant_list = plainroot_ui_list_create_v1(ui, 0.0F);
  std::array<plainroot_ui_widget*, 3> variant_rows{};
  std::array<plainroot_ui_widget*, 3> variant_content{};
  std::array<std::array<plainroot_ui_widget*, 3>, 3> variant_lines{};
  constexpr std::array variants{
      PLAINROOT_UI_LIST_ITEM_ONE_LINE,
      PLAINROOT_UI_LIST_ITEM_TWO_LINE,
      PLAINROOT_UI_LIST_ITEM_THREE_LINE};
  for (size_t index = 0; index < variants.size(); ++index) {
    variant_rows[index] = plainroot_ui_list_item_create_v1(ui, 0.0F);
    variant_content[index] = plainroot_ui_box_create_v1(
        ui, PLAINROOT_UI_AXIS_VERTICAL, 4.0F, 0.0F);
    if (!require(variant_rows[index] != nullptr &&
                     variant_content[index] != nullptr &&
                     plainroot_ui_list_item_set_variant_v1(
                         variant_rows[index], variants[index]) ==
                         PLAINROOT_UI_RESULT_OK &&
                     attach(variant_list, variant_rows[index],
                            "attach Material list row") &&
                     attach(variant_rows[index], variant_content[index],
                            "attach list row text stack"),
                 "creates one-, two-, and three-line list row variants"))
      return 1;
    for (size_t line = 0; line <= index; ++line) {
      const char* text = line == 0 ? "Primary list text"
                                    : "Supporting list text";
      const uint32_t text_length = line == 0 ? 17U : 20U;
      variant_lines[index][line] = plainroot_ui_label_create_v1(
          ui, text, text_length,
          line == 0 ? PLAINROOT_UI_COLOR_ON_SURFACE_V3
                    : PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
          0.0F);
      if (!attach(variant_content[index], variant_lines[index][line],
                  "attach list row text line"))
        return 1;
    }
  }
  if (!require(plainroot_ui_context_set_root_v1(ui, variant_list) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets the list variant test root") ||
      !layout(ui, 0.0F, 0.0F, 390.0F, 400.0F))
    return 1;
  for (size_t index = 0; index < variants.size(); ++index) {
    const auto row = bounds(variant_rows[index]);
    const auto content = bounds(variant_content[index]);
    const float expected_height = index == 0 ? 56.0F : index == 1 ? 72.0F
                                                                  : 88.0F;
    const bool vertical_position = index == 2
        ? near(content.y, row.y + 8.0F)
        : near(content.y + content.height * 0.5F,
               row.y + row.height * 0.5F, 0.5F);
    if (!require(near(row.height, expected_height, 0.5F) &&
                     vertical_position,
                 "list variants use MD3 minimum heights and alignment"))
      return 1;
  }
  if (!require(plainroot_ui_list_item_set_variant_v1(
                   variant_rows[0], 99) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "rejects an unknown list item variant"))
    return 1;

  auto* split = plainroot_ui_split_pane_create_v1(
      ui, PLAINROOT_UI_AXIS_HORIZONTAL, 0.25F, 40, 60, 10, 0);
  auto* split_a = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* split_b = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  if (!add(split, split_a) || !add(split, split_b) ||
      !require(plainroot_ui_context_set_root_v1(ui, split) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets the split pane test root") ||
      !layout(ui, 0, 0, 300, 100)) return 1;
  auto sa = bounds(split_a);
  auto sb = bounds(split_b);
  float ratio = 0;
  if (!require(sa.width >= 40 && sb.width >= 60 &&
                   near(sa.width + sb.width, 290) && sb.x > sa.x + sa.width &&
                   plainroot_ui_split_pane_get_ratio_v1(split, &ratio) ==
                       PLAINROOT_UI_RESULT_OK && near(ratio, 0.25F, 0.001F),
               "split pane respects divider and minimum sizes") ||
      plainroot_ui_split_pane_set_ratio_v1(split, 0.6F) !=
          PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 300, 100)) return 1;
  if (!require(bounds(split_a).width > sa.width,
               "split pane ratio setter changes layout")) return 1;

  if (!check_independent_split_scroll(ui, PLAINROOT_UI_TEXT_LTR) ||
      !check_independent_split_scroll(rtl_context.get(),
                                      PLAINROOT_UI_TEXT_RTL) ||
      !check_centered_row(ui, false) ||
      !check_centered_row(rtl_context.get(), true) ||
      !check_toolbar(ui, false) || !check_toolbar(rtl_context.get(), true) ||
      !check_tree_viewport_width(ui, false) || !check_tree_viewport_width(rtl_context.get(), true) ||
      !check_fixed_scroll_scale(ui) || !check_keyboard_scroll(ui) ||
      !check_resize_scroll_focus(ui) ||
      !check_rtl_scroll_focus(rtl_context.get()))
    return 1;

  plainroot_render_command_list_v2* commands =
      plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr, "render command list creation") ||
      !require(plainroot_ui_context_emit_v1(ui, commands) ==
                   PLAINROOT_UI_RESULT_OK,
               "layout tree emits successfully") ||
      !require(plainroot_render_command_list_v2_count(commands) > 0,
               "layout tree emits render commands")) {
    plainroot_render_command_list_v2_destroy(commands);
    return 1;
  }
  plainroot_render_command_list_v2_destroy(commands);

  if (!require(plainroot_ui_widget_add_child_v1(alignment, padded_label) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "a widget cannot be attached to multiple parents") ||
      !require(plainroot_ui_widget_add_child_v1(split, wrap) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "split pane rejects a third child")) return 1;
  std::cout << "UI layout container tests passed\n";
  return 0;
}
