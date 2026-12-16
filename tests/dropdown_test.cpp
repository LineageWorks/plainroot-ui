#include "test_support.hpp"

#include <plainroot/render/text.h>

#include <cmath>
#include <string_view>

using namespace ui_test;

namespace {

struct Changes {
  int count = 0;
};

struct PointerCapture {
  int count = 0;
};

void changed(void* data, plainroot_ui_widget*) {
  ++static_cast<Changes*>(data)->count;
}

plainroot_ui_result_v1 consume_pointer(
    void* data, plainroot_ui_widget*, const plainroot_ui_event_v1* event,
    uint8_t* handled) {
  if (event != nullptr &&
      (event->type == PLAINROOT_UI_EVENT_POINTER_DOWN ||
       event->type == PLAINROOT_UI_EVENT_POINTER_UP))
    ++static_cast<PointerCapture*>(data)->count;
  if (handled != nullptr)
    *handled = PLAINROOT_UI_EVENT_HANDLED;
  return PLAINROOT_UI_RESULT_OK;
}

bool click(plainroot_ui_context* context, plainroot_ui_widget* widget) {
  const auto rect = bounds(widget);
  if (!require(rect.width > 0 && rect.height > 0,
               "dropdown and option bounds are available")) return false;
  auto down = event(PLAINROOT_UI_EVENT_POINTER_DOWN,
                    rect.x + rect.width / 2, rect.y + rect.height / 2);
  auto up = event(PLAINROOT_UI_EVENT_POINTER_UP, down.x, down.y);
  return require(plainroot_ui_context_handle_event_v1(context, &down) ==
                     PLAINROOT_UI_RESULT_OK &&
                     plainroot_ui_context_handle_event_v1(context, &up) ==
                     PLAINROOT_UI_RESULT_OK,
                 "dropdown pointer activation succeeds");
}

bool is_open(plainroot_ui_widget* dropdown, uint32_t expected) {
  uint32_t value = 99;
  const auto result = plainroot_ui_dropdown_get_open_v1(dropdown, &value);
  if (result != PLAINROOT_UI_RESULT_OK || value != expected)
    std::cerr << "Dropdown state result=" << result << " actual=" << value
              << " expected=" << expected << '\n';
  return require(result == PLAINROOT_UI_RESULT_OK && value == expected,
                 "dropdown reports popup state");
}

bool has_value(plainroot_ui_widget* dropdown, int32_t expected) {
  int32_t value = 0;
  uint32_t has = 0;
  return require(plainroot_ui_dropdown_get_value_v1(dropdown, &value, &has) ==
                     PLAINROOT_UI_RESULT_OK && has == 1 && value == expected,
                 "dropdown reports its selected option");
}

bool distinct_popup_indicators(plainroot_ui_context* ui,
                               plainroot_ui_widget* selected,
                               plainroot_ui_widget* focused) {
  const auto selection = bounds(selected);
  const auto focus = bounds(focused);
  auto* commands = plainroot_render_command_list_v2_create();
  if (!commands) return false;
  bool selected_fill = false;
  bool focused_fill = false;
  bool focus_edge = false;
  if (plainroot_ui_context_emit_v1(ui, commands) == PLAINROOT_UI_RESULT_OK) {
    for (size_t index = 0; index < plainroot_render_command_list_v2_count(commands); ++index) {
      plainroot_render_command_v2 command{};
      command.struct_size = sizeof(command);
      if (plainroot_render_command_list_v2_get(commands, index, &command) != 1 ||
          command.base.type != PLAINROOT_RENDER_COMMAND_RECTANGLE)
        continue;
      const auto fills = [&](const plainroot_ui_rect_v1& row) {
        return near(command.base.x, row.x) && near(command.base.y, row.y) &&
               near(command.base.width, row.width) && near(command.base.height, row.height);
      };
      selected_fill |= fills(selection);
      focused_fill |= fills(focus);
      focus_edge |= near(command.base.y, focus.y) && command.base.width >= focus.width * 0.5F &&
                    command.base.width <= focus.width && near(command.base.height, 1.0F);
    }
  }
  plainroot_render_command_list_v2_destroy(commands);
  return require(selected_fill && !focused_fill && focus_edge,
                 "arrow navigation outlines the focused row while retaining the selected fill");
}

bool long_selected_label_fits(uint32_t direction) {
  Context context(direction);
  if (!require(static_cast<bool>(context),
               "creates long-label dropdown context"))
    return false;
  auto* ui = context.get();
  auto* root = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 0.0F);
  constexpr char source_name[] =
      "Output monitor — 400 Series Chipset Audio Controller Speaker";
  auto* dropdown = plainroot_ui_dropdown_create_v1(
      ui, "Choose source", 13, 0.0F, nullptr, nullptr);
  auto* option = plainroot_ui_list_box_option_create_v1(
      ui, source_name, sizeof(source_name) - 1, 1, 0.0F);
  if (!require(root != nullptr && dropdown != nullptr && option != nullptr,
               "creates long-label dropdown widgets") ||
      !add(dropdown, option) || !add(root, dropdown) ||
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_dropdown_set_value_v1(dropdown, 1) !=
          PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 180.0F, 64.0F))
    return false;

  const auto rect = bounds(dropdown);
  constexpr float padding = 16.0F;
  constexpr float indicator_reserve = 28.0F;
  const bool rtl = direction == PLAINROOT_UI_TEXT_RTL;
  const float text_left = rect.x + padding + (rtl ? indicator_reserve : 0.0F);
  const float text_right = rect.x + rect.width - padding -
                           (rtl ? 0.0F : indicator_reserve);
  auto* commands = plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr, "creates long-label render list"))
    return false;
  const auto emitted = plainroot_ui_context_emit_v1(ui, commands);
  bool found_text = false;
  bool fits = emitted == PLAINROOT_UI_RESULT_OK;
  for (size_t index = 0;
       fits && index < plainroot_render_command_list_v2_count(commands);
       ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, index, &command) != 1 ||
        command.base.type != PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT)
      continue;
    plainroot_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    if (command.layout == nullptr ||
        !plainroot_render_text_layout_metrics_v1(command.layout, &metrics)) {
      fits = false;
      break;
    }
    found_text = true;
    fits = command.base.has_clip == 1 &&
        command.base.clip_x >= text_left - 0.01F &&
        command.base.clip_x + command.base.clip_width <= text_right + 0.01F &&
        command.base.x >= text_left - 0.01F &&
        command.base.x + std::abs(metrics.advance_x) <= text_right + 0.01F;
  }
  plainroot_render_command_list_v2_destroy(commands);
  return require(fits && found_text,
                 rtl ? "RTL dropdown label stays clear of the leading arrow"
                     : "LTR dropdown label stays clear of the trailing arrow");
}

bool natural_width_fits_selected_label_with_focus(uint32_t direction) {
  Context context(direction);
  if (!context) return false;
  auto* ui = context.get();
  auto* root = plainroot_ui_wrap_create_v1(ui, 8.0F, 8.0F, 0.0F);
  auto* dropdown = plainroot_ui_dropdown_create_v1(
      ui, "Sort by date", 12, 0.0F, nullptr, nullptr);
  constexpr char label[] = "WWWWWWWWWWWWWWWWWW";
  auto* option = plainroot_ui_list_box_option_create_v1(
      ui, label, sizeof(label) - 1, 0, 0.0F);
  if (!add(dropdown, option) || !add(root, dropdown) ||
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_dropdown_set_value_v1(dropdown, 0) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 768, 132) ||
      !click(ui, dropdown) || !is_open(dropdown, 1) ||
      !click(ui, dropdown) || !is_open(dropdown, 0) ||
      !layout(ui, 0, 0, 768, 132))
    return false;

  auto* commands = plainroot_render_command_list_v2_create();
  if (!commands) return false;
  bool full_label = false;
  if (plainroot_ui_context_emit_v1(ui, commands) == PLAINROOT_UI_RESULT_OK) {
    for (size_t index = 0;
         index < plainroot_render_command_list_v2_count(commands); ++index) {
      plainroot_render_command_v2 command{};
      command.struct_size = sizeof(command);
      if (plainroot_render_command_list_v2_get(commands, index, &command) == 1 &&
          command.base.type == PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT &&
          command.layout != nullptr &&
          plainroot_render_text_layout_glyph_count(command.layout) == sizeof(label) - 1)
        full_label = true;
    }
  }
  plainroot_render_command_list_v2_destroy(commands);
  return require(full_label, "focused dropdown at natural width renders its full label");
}

bool popup_option_takes_pointer_precedence() {
  Context context;
  if (!require(static_cast<bool>(context),
               "creates popup-over-custom-input context"))
    return false;
  auto* ui = context.get();
  Changes changes;
  PointerCapture pointer_capture;
  auto* root = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 0.0F);
  auto* dropdown = plainroot_ui_dropdown_create_v1(
      ui, "Choose an interface", 19, 0.0F, changed, &changes);
  auto* first = plainroot_ui_list_box_option_create_v1(
      ui, "Automatic", 9, 0, 0.0F);
  auto* second = plainroot_ui_list_box_option_create_v1(
      ui, "wlan0", 5, 1, 0.0F);
  auto* underlying_graph = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 0.0F);
  if (!require(root != nullptr && dropdown != nullptr && first != nullptr &&
                   second != nullptr && underlying_graph != nullptr,
               "creates dropdown and interactive graph underlay") ||
      !add(dropdown, first) || !add(dropdown, second) ||
      plainroot_ui_widget_set_minimum_size_v1(underlying_graph, 320.0F,
                                               200.0F) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_widget_set_input_callbacks_v1(
          underlying_graph, consume_pointer, nullptr, nullptr,
          &pointer_capture) != PLAINROOT_UI_RESULT_OK ||
      !add(root, dropdown) || !add(root, underlying_graph) ||
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0.0F, 0.0F, 360.0F, 280.0F) ||
      !click(ui, dropdown) || !is_open(dropdown, 1) ||
      !layout(ui, 0.0F, 0.0F, 360.0F, 280.0F))
    return false;

  const auto option_bounds = bounds(second);
  const auto underlay_bounds = bounds(underlying_graph);
  if (!require(option_bounds.y + option_bounds.height * 0.5F >=
                   underlay_bounds.y &&
                   option_bounds.y + option_bounds.height * 0.5F <
                       underlay_bounds.y + underlay_bounds.height,
               "popup option overlaps the interactive graph underlay"))
    return false;
  auto down = event(PLAINROOT_UI_EVENT_POINTER_DOWN,
                    option_bounds.x + option_bounds.width * 0.5F,
                    option_bounds.y + option_bounds.height * 0.5F);
  auto up = event(PLAINROOT_UI_EVENT_POINTER_UP, down.x, down.y);
  if (!require(plainroot_ui_context_handle_event_v1(ui, &down) ==
                   PLAINROOT_UI_RESULT_OK &&
                   plainroot_ui_context_handle_event_v1(ui, &up) ==
                       PLAINROOT_UI_RESULT_OK,
               "pointer activation over the graph underlay succeeds") ||
      !has_value(dropdown, 1) || !is_open(dropdown, 0) || changes.count != 1 ||
      !require(pointer_capture.count == 0,
               "popup selection prevents the graph underlay consuming input"))
    return false;
  return true;
}

}  // namespace

int main() {
  Context context;
  if (!require(static_cast<bool>(context), "UI context creation")) return 1;
  auto* ui = context.get();
  Changes changes;
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 8, 0);
  auto* dropdown = plainroot_ui_dropdown_create_v1(
      ui, "Choose a theme", 14, 0, changed, &changes);
  auto* alpha = plainroot_ui_list_box_option_create_v1(ui, "Alpha", 5, 1, 0);
  auto* beta = plainroot_ui_list_box_option_create_v1(ui, "Beta", 4, 2, 0);
  auto* gamma = plainroot_ui_list_box_option_create_v1(ui, "Gamma", 5, 3, 0);
  auto* duplicate = plainroot_ui_list_box_option_create_v1(
      ui, "Duplicate", 9, 2, 0);
  if (!require(root && dropdown && alpha && beta && gamma && duplicate,
               "creates dropdown and options") ||
      !add(dropdown, alpha) || !add(dropdown, beta) || !add(dropdown, gamma) ||
      !add(root, dropdown) ||
      !require(plainroot_ui_widget_add_child_v1(dropdown, beta) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "an option cannot be attached twice") ||
      !require(plainroot_ui_widget_add_child_v1(dropdown, duplicate) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "duplicate option values are rejected") ||
      !require(plainroot_ui_context_set_root_v1(ui, root) ==
                   PLAINROOT_UI_RESULT_OK,
               "root is accepted")) return 1;

  if (!layout(ui, 0, 0, 360, 240)) return 1;
  plainroot_ui_accessibility_info_v1 accessibility{};
  accessibility.struct_size = sizeof(accessibility);
  if (!require(plainroot_ui_widget_accessibility_v1(dropdown, &accessibility) ==
                   PLAINROOT_UI_RESULT_OK &&
                   accessibility.role == PLAINROOT_UI_WIDGET_DROPDOWN &&
                   std::string(accessibility.name_utf8,
                               accessibility.name_length) == "Choose a theme",
               "dropdown exposes role and placeholder") ||
      !is_open(dropdown, 0)) return 1;
  int32_t selected = 0;
  uint32_t has_selection = 1;
  if (!require(plainroot_ui_dropdown_get_value_v1(
                   dropdown, &selected, &has_selection) ==
                   PLAINROOT_UI_RESULT_OK && has_selection == 0,
               "dropdown starts without a selection")) return 1;

  auto* commands = plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr, "render list creation") ||
      plainroot_ui_context_emit_v1(ui, commands) != PLAINROOT_UI_RESULT_OK) {
    plainroot_render_command_list_v2_destroy(commands);
    return 1;
  }
  const size_t closed_command_count =
      plainroot_render_command_list_v2_count(commands);

  if (!click(ui, dropdown) || !is_open(dropdown, 1) ||
      !layout(ui, 0, 0, 360, 240)) {
    plainroot_render_command_list_v2_destroy(commands);
    return 1;
  }
  plainroot_render_command_list_v2_clear(commands);
  if (plainroot_ui_context_emit_v1(ui, commands) != PLAINROOT_UI_RESULT_OK ||
      !require(plainroot_render_command_list_v2_count(commands) >
                   closed_command_count,
               "open dropdown emits its popup options")) {
    plainroot_render_command_list_v2_destroy(commands);
    return 1;
  }
  plainroot_render_command_list_v2_destroy(commands);
  accessibility = {};
  accessibility.struct_size = sizeof(accessibility);
  if (!require(plainroot_ui_widget_accessibility_v1(dropdown, &accessibility) ==
                   PLAINROOT_UI_RESULT_OK &&
                   (accessibility.state & PLAINROOT_UI_WIDGET_STATE_EXPANDED) != 0,
               "expanded state is accessible")) return 1;
  auto alpha_bounds = bounds(alpha);
  auto beta_bounds = bounds(beta);
  auto gamma_bounds = bounds(gamma);
  if (!require(beta_bounds.y > alpha_bounds.y &&
                   gamma_bounds.y > beta_bounds.y &&
                   near(alpha_bounds.width, bounds(dropdown).width),
               "popup options lay out below the control")) return 1;
  if (!click(ui, gamma) || !has_value(dropdown, 3) ||
      !is_open(dropdown, 0) || changes.count != 1 ||
      !layout(ui, 0, 0, 360, 240)) return 1;

  accessibility = {};
  accessibility.struct_size = sizeof(accessibility);
  if (!require(plainroot_ui_widget_accessibility_v1(dropdown, &accessibility) ==
                   PLAINROOT_UI_RESULT_OK &&
                   std::string(accessibility.name_utf8,
                               accessibility.name_length) == "Gamma",
               "selected label becomes the accessible name")) return 1;

  const auto committed = [&](std::string_view expected) {
    plainroot_ui_accessibility_info_v1 info{};
    info.struct_size = sizeof(info);
    return require(plainroot_ui_widget_accessibility_v1(dropdown, &info) ==
                       PLAINROOT_UI_RESULT_OK && info.description_utf8 &&
                   std::string_view(info.name_utf8, info.name_length) == "Theme" &&
                   std::string_view(info.description_utf8, info.description_length) == expected,
                   "named dropdown exposes committed label separately");
  };
  if (plainroot_ui_widget_set_accessible_name_v1(dropdown, "Theme", 5) != PLAINROOT_UI_RESULT_OK ||
      !committed("Gamma")) return 1;

  auto enter = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_ENTER);
  if (plainroot_ui_context_handle_event_v1(ui, &enter) != PLAINROOT_UI_RESULT_OK ||
      !is_open(dropdown, 1) || !layout(ui, 0, 0, 360, 240)) return 1;
  auto down = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_DOWN);
  if (plainroot_ui_context_handle_event_v1(ui, &down) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 360, 240) ||
      !distinct_popup_indicators(ui, gamma, alpha) || !committed("Gamma")) return 1;
  auto select = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_ENTER);
  if (plainroot_ui_context_handle_event_v1(ui, &select) != PLAINROOT_UI_RESULT_OK ||
      !has_value(dropdown, 1) || !committed("Alpha") || !is_open(dropdown, 0) || changes.count != 2 ||
      !layout(ui, 0, 0, 360, 240)) return 1;

  if (plainroot_ui_dropdown_set_value_v1(dropdown, 2) != PLAINROOT_UI_RESULT_OK ||
      !has_value(dropdown, 2) || !committed("Beta") || changes.count != 3 ||
      !require(plainroot_ui_dropdown_set_value_v1(dropdown, 99) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "unknown option values are rejected") ||
      !layout(ui, 0, 0, 360, 240) ||
      plainroot_ui_dropdown_set_open_v1(dropdown, 1) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 360, 240)) return 1;
  auto escape = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_ESCAPE);
  if (plainroot_ui_context_handle_event_v1(ui, &escape) != PLAINROOT_UI_RESULT_OK ||
      !is_open(dropdown, 0) || !layout(ui, 0, 0, 360, 240) ||
      plainroot_ui_dropdown_set_open_v1(dropdown, 1) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 360, 240)) return 1;
  if (!committed("Beta")) return 1;
  auto outside_down = event(PLAINROOT_UI_EVENT_POINTER_DOWN, 350, 230);
  auto outside_up = event(PLAINROOT_UI_EVENT_POINTER_UP, 350, 230);
  if (plainroot_ui_context_handle_event_v1(ui, &outside_down) !=
          PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_context_handle_event_v1(ui, &outside_up) !=
          PLAINROOT_UI_RESULT_OK ||
      !is_open(dropdown, 0) || !layout(ui, 0, 0, 360, 240)) return 1;

  auto* second_dropdown = plainroot_ui_dropdown_create_v1(
      ui, "Another choice", 14, 0, nullptr, nullptr);
  auto* second_option = plainroot_ui_list_box_option_create_v1(
      ui, "Only option", 11, 8, 0);
  if (!require(second_dropdown != nullptr && second_option != nullptr,
               "creates a second dropdown") ||
      !add(second_dropdown, second_option) || !add(root, second_dropdown) ||
      !layout(ui, 0, 0, 360, 240) ||
      plainroot_ui_dropdown_set_open_v1(dropdown, 1) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 360, 240) ||
      plainroot_ui_dropdown_set_open_v1(second_dropdown, 1) !=
          PLAINROOT_UI_RESULT_OK ||
      !is_open(dropdown, 0) || !is_open(second_dropdown, 1) ||
      !layout(ui, 0, 0, 360, 240) ||
      plainroot_ui_dropdown_set_open_v1(second_dropdown, 0) !=
          PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 360, 240)) return 1;

  commands = plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr, "render list creation") ||
      plainroot_ui_context_emit_v1(ui, commands) != PLAINROOT_UI_RESULT_OK ||
      !require(plainroot_render_command_list_v2_count(commands) > 0,
               "dropdown emits render commands")) {
    plainroot_render_command_list_v2_destroy(commands);
    return 1;
  }
  plainroot_render_command_list_v2_destroy(commands);
  if (!long_selected_label_fits(PLAINROOT_UI_TEXT_LTR) ||
      !long_selected_label_fits(PLAINROOT_UI_TEXT_RTL) ||
      !natural_width_fits_selected_label_with_focus(PLAINROOT_UI_TEXT_LTR) ||
      !natural_width_fits_selected_label_with_focus(PLAINROOT_UI_TEXT_RTL) ||
      !popup_option_takes_pointer_precedence())
    return 1;
  std::cout << "UI dropdown menu tests passed\n";
  return 0;
}
