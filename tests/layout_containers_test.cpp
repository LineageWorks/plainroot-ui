#include "test_support.hpp"

using namespace ui_test;

int main() {
  Context context;
  if (!require(static_cast<bool>(context), "UI context creation")) return 1;
  auto* ui = context.get();

  auto* padding = lattice_ui_padding_create_v1(ui, 7, 9, 11, 13, 0);
  auto* padded_label = lattice_ui_label_create_v1(
      ui, "Padding", 7, LATTICE_UI_COLOR_TEXT_PRIMARY, 0);
  if (!add(padding, padded_label) ||
      !require(lattice_ui_context_set_root_v1(ui, padding) ==
                   LATTICE_UI_RESULT_OK,
               "padding can be the root") ||
      !layout(ui, 10, 20, 200, 120)) return 1;
  auto padded = bounds(padded_label);
  if (!require(near(padded.x, 17) && near(padded.y, 29) &&
                   near(padded.width, 182) && near(padded.height, 98),
               "padding applies all four insets")) return 1;

  auto* alignment = lattice_ui_alignment_create_v1(
      ui, LATTICE_UI_ALIGN_CENTER, LATTICE_UI_ALIGN_CENTER, 0);
  auto* aligned_label = lattice_ui_label_create_v1(
      ui, "Center", 6, LATTICE_UI_COLOR_TEXT_PRIMARY, 0);
  if (!add(alignment, aligned_label) ||
      lattice_ui_context_set_root_v1(ui, alignment) != LATTICE_UI_RESULT_OK ||
      !layout(ui, 0, 0, 300, 160)) return 1;
  auto aligned = bounds(aligned_label);
  if (!require(near(aligned.x + aligned.width / 2, 150) &&
                   near(aligned.y + aligned.height / 2, 80),
               "alignment centers a natural-size child")) return 1;

  auto* grid = lattice_ui_grid_create_v1(ui, 2, 12, 8, 0);
  lattice_ui_widget* cells[4]{};
  for (int i = 0; i < 4; ++i) {
    const char* labels[] = {"One", "Two", "Three", "Four"};
    cells[i] = lattice_ui_label_create_v1(
        ui, labels[i], static_cast<uint32_t>(std::char_traits<char>::length(labels[i])),
        LATTICE_UI_COLOR_TEXT_PRIMARY, 0);
    if (!add(grid, cells[i])) return 1;
  }
  if (lattice_ui_context_set_root_v1(ui, grid) != LATTICE_UI_RESULT_OK ||
      !layout(ui, 5, 6, 320, 180)) return 1;
  auto c0 = bounds(cells[0]);
  auto c1 = bounds(cells[1]);
  auto c2 = bounds(cells[2]);
  if (!require(c1.x > c0.x && near(c0.width, c1.width) && c2.y > c0.y,
               "grid positions equal columns and advances rows")) return 1;

  auto* overlay = lattice_ui_overlay_create_v1(ui, 0);
  auto* overlay_a = lattice_ui_box_create_v1(ui, LATTICE_UI_AXIS_VERTICAL, 0, 0);
  auto* overlay_b = lattice_ui_box_create_v1(ui, LATTICE_UI_AXIS_VERTICAL, 0, 0);
  if (!add(overlay, overlay_a) || !add(overlay, overlay_b) ||
      lattice_ui_context_set_root_v1(ui, overlay) != LATTICE_UI_RESULT_OK ||
      !layout(ui, 1, 2, 250, 90)) return 1;
  auto oa = bounds(overlay_a);
  auto ob = bounds(overlay_b);
  if (!require(near(oa.x, ob.x) && near(oa.y, ob.y) &&
                   near(oa.width, ob.width) && near(oa.height, ob.height),
               "overlay gives every child the same bounds")) return 1;

  auto* wrap = lattice_ui_wrap_create_v1(ui, 8, 6, 0);
  auto* wrap_a = lattice_ui_label_create_v1(
      ui, "First wrap item", 15, LATTICE_UI_COLOR_TEXT_PRIMARY, 0);
  auto* wrap_b = lattice_ui_label_create_v1(
      ui, "Second wrap item", 16, LATTICE_UI_COLOR_TEXT_PRIMARY, 0);
  if (!add(wrap, wrap_a) || !add(wrap, wrap_b) ||
      lattice_ui_context_set_root_v1(ui, wrap) != LATTICE_UI_RESULT_OK ||
      !layout(ui, 0, 0, 145, 160)) return 1;
  auto wa = bounds(wrap_a);
  auto wb = bounds(wrap_b);
  if (!require(wb.y > wa.y, "wrap moves a non-fitting child to a new row"))
    return 1;

  auto* split = lattice_ui_split_pane_create_v1(
      ui, LATTICE_UI_AXIS_HORIZONTAL, 0.25F, 40, 60, 10, 0);
  auto* split_a = lattice_ui_box_create_v1(ui, LATTICE_UI_AXIS_VERTICAL, 0, 0);
  auto* split_b = lattice_ui_box_create_v1(ui, LATTICE_UI_AXIS_VERTICAL, 0, 0);
  if (!add(split, split_a) || !add(split, split_b) ||
      lattice_ui_context_set_root_v1(ui, split) != LATTICE_UI_RESULT_OK ||
      !layout(ui, 0, 0, 300, 100)) return 1;
  auto sa = bounds(split_a);
  auto sb = bounds(split_b);
  float ratio = 0;
  if (!require(sa.width >= 40 && sb.width >= 60 &&
                   near(sa.width + sb.width, 290) && sb.x > sa.x + sa.width &&
                   lattice_ui_split_pane_get_ratio_v1(split, &ratio) ==
                       LATTICE_UI_RESULT_OK && near(ratio, 0.25F, 0.001F),
               "split pane respects divider and minimum sizes") ||
      lattice_ui_split_pane_set_ratio_v1(split, 0.6F) !=
          LATTICE_UI_RESULT_OK ||
      !layout(ui, 0, 0, 300, 100)) return 1;
  if (!require(bounds(split_a).width > sa.width,
               "split pane ratio setter changes layout")) return 1;

  lattice_render_command_list_v2* commands =
      lattice_render_command_list_v2_create();
  if (!require(commands != nullptr, "render command list creation") ||
      lattice_ui_context_emit_v1(ui, commands) != LATTICE_UI_RESULT_OK ||
      !require(lattice_render_command_list_v2_count(commands) > 0,
               "layout tree emits render commands")) {
    lattice_render_command_list_v2_destroy(commands);
    return 1;
  }
  lattice_render_command_list_v2_destroy(commands);

  if (!require(lattice_ui_widget_add_child_v1(alignment, padded_label) ==
                   LATTICE_UI_RESULT_INVALID_ARGUMENT,
               "a widget cannot be attached to multiple parents") ||
      !require(lattice_ui_widget_add_child_v1(split, wrap) ==
                   LATTICE_UI_RESULT_INVALID_ARGUMENT,
               "split pane rejects a third child")) return 1;
  std::cout << "UI layout container tests passed\n";
  return 0;
}
