#include "test_support.hpp"

using namespace ui_test;

namespace {

void ignore_button_activation(void*, plainroot_ui_widget*) {}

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
      plainroot_ui_context_set_root_v1(ui, alignment) != PLAINROOT_UI_RESULT_OK ||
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
      plainroot_ui_context_set_root_v1(rtl_context.get(), rtl_alignment) !=
          PLAINROOT_UI_RESULT_OK ||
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
      plainroot_ui_context_set_root_v1(rtl_context.get(), rtl_end_alignment) !=
          PLAINROOT_UI_RESULT_OK ||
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
  if (plainroot_ui_context_set_root_v1(ui, grid) != PLAINROOT_UI_RESULT_OK ||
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
      plainroot_ui_context_set_root_v1(ui, overlay) != PLAINROOT_UI_RESULT_OK ||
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
      plainroot_ui_context_set_root_v1(ui, wrap) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 145, 160)) return 1;
  auto wa = bounds(wrap_a);
  auto wb = bounds(wrap_b);
  if (!require(wb.y > wa.y, "wrap moves a non-fitting child to a new row"))
    return 1;

  auto* adaptive = plainroot_ui_adaptive_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, PLAINROOT_UI_AXIS_HORIZONTAL, 600, 12,
      1);
  auto* adaptive_first = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  auto* adaptive_second = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  if (!add(adaptive, adaptive_first) || !add(adaptive, adaptive_second) ||
      plainroot_ui_context_set_root_v1(ui, adaptive) != PLAINROOT_UI_RESULT_OK)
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
      plainroot_ui_context_set_root_v1(ui, list_host) !=
          PLAINROOT_UI_RESULT_OK)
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

  auto* split = plainroot_ui_split_pane_create_v1(
      ui, PLAINROOT_UI_AXIS_HORIZONTAL, 0.25F, 40, 60, 10, 0);
  auto* split_a = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* split_b = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  if (!add(split, split_a) || !add(split, split_b) ||
      plainroot_ui_context_set_root_v1(ui, split) != PLAINROOT_UI_RESULT_OK ||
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

  plainroot_render_command_list_v2* commands =
      plainroot_render_command_list_v2_create();
  if (!require(commands != nullptr, "render command list creation") ||
      plainroot_ui_context_emit_v1(ui, commands) != PLAINROOT_UI_RESULT_OK ||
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
