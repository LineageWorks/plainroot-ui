#include "test_support.hpp"
#include <plainroot/ui/accessibility.h>
#include <plainroot/ui/content.h>
#include <plainroot/i18n/i18n.h>
#include <cstring>

using namespace ui_test;

namespace {
bool custom_read_only_text() {
  Context context;
  auto *ui = context.get();
  auto *canvas = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  const auto paint = [](void *, const plainroot_ui_rect_v1 *, const plainroot_ui_theme_v1 *,
                        plainroot_render_command_list_v2 *) { return 1; };
  if (plainroot_ui_widget_set_render_callback_v1(canvas, paint, nullptr) ||
      plainroot_ui_widget_set_accessibility_role_v1(canvas, PLAINROOT_UI_WIDGET_TERMINAL) ||
      plainroot_ui_widget_set_accessible_text_v1(canvas, "", 0, 0)) return false;
  plainroot_ui_accessible_details_v1 details{};
  details.struct_size = sizeof(details);
  if (!require(!plainroot_ui_widget_accessible_details_v1(canvas, &details) &&
               details.has_text && !details.editable && details.text_length == 0,
               "an empty custom viewport exposes an empty read-only text interface")) return false;
  if (plainroot_ui_widget_set_accessible_text_v1(canvas, "aβ\nc", 5, 3)) return false;
  const auto revision = plainroot_ui_context_accessibility_revision_v1(ui);
  if (!require(plainroot_ui_widget_set_accessible_text_v1(canvas, "aβ\nc", 5, 2) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
               plainroot_ui_widget_set_accessible_text_v1(canvas, "a\xff", 2, 0) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
               !plainroot_ui_widget_set_accessible_text_v1(canvas, "aβ\nc", 5, 3) &&
               plainroot_ui_context_accessibility_revision_v1(ui) == revision &&
               plainroot_ui_widget_accessible_select_text_v1(canvas, 0, 0) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "invalid, unchanged, and attempted editing calls do not publish changes")) return false;
  if (!require(!plainroot_ui_widget_accessible_details_v1(canvas, &details) &&
               std::string_view(details.text_utf8, details.text_length) == "aβ\nc" &&
               details.caret_byte == 3 && details.anchor_byte == 3,
               "custom viewport exposes its owned UTF-8 text and caret")) return false;
  return require(!plainroot_ui_widget_set_accessible_text_v1(canvas, nullptr, 0, 0) &&
                 !plainroot_ui_widget_accessible_details_v1(canvas, &details) && !details.has_text,
                 "removing the snapshot withdraws the text interface");
}

bool showing(const plainroot_ui_widget *widget) {
  plainroot_ui_accessibility_info_v1 info{};
  info.struct_size = sizeof(info);
  return plainroot_ui_widget_accessibility_v1(widget, &info) == PLAINROOT_UI_RESULT_OK &&
         (info.state & PLAINROOT_UI_WIDGET_STATE_SHOWING);
}

struct Part {
  plainroot_ui_rect_v1 bounds;
  bool showing;
};

std::vector<Part> parts(const plainroot_ui_widget *widget) {
  std::vector<Part> result;
  plainroot_ui_widget_visit_accessible_parts_v1(widget,
      [](void *data, const plainroot_ui_accessible_part_v1 *part) {
        static_cast<std::vector<Part>*>(data)->push_back(
            {part->bounds, (part->state & PLAINROOT_UI_WIDGET_STATE_SHOWING) != 0});
      }, &result);
  return result;
}

bool clipped_widgets() {
  Context context;
  auto *ui = context.get();
  auto *scroll = plainroot_ui_vertical_scroll_area_create_v1(ui, 0, 0, 0);
  auto *box = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto *first = plainroot_ui_button_create_v1(ui, "First", 5, 0, nullptr, nullptr);
  if (!add(scroll, box) || !add(box, first)) return false;
  for (size_t i = 0; i < 5; ++i)
    if (!add(box, plainroot_ui_button_create_v1(ui, "Next", 4, 0, nullptr, nullptr))) return false;
  if (plainroot_ui_context_set_root_v1(ui, scroll) || !layout(ui, 10, 20, 180, 80)) return false;
  const auto height = bounds(first).height;
  if (plainroot_ui_scroll_area_set_offset_v1(scroll, 0, height - 1) ||
      !layout(ui, 10, 20, 180, 80) || !require(showing(first), "a one-pixel intersection is showing"))
    return false;
  if (plainroot_ui_scroll_area_set_offset_v1(scroll, 0, height) || !layout(ui, 10, 20, 180, 80))
    return false;
  plainroot_ui_rect_v1 extent{};
  extent.struct_size = sizeof(extent);
  return require(!showing(first) && !plainroot_ui_widget_accessible_bounds_v1(first, &extent) &&
                 near(extent.y + extent.height, 20) && near(extent.height, height),
                 "touching the viewport edge is offscreen with intact component extents");
}

bool clipped_table() {
  Context context;
  auto *ui = context.get();
  auto *outer = plainroot_ui_scroll_area_create_v1(ui, 0, 0, 0);
  auto *inner = plainroot_ui_vertical_scroll_area_create_v1(ui, 0, 0, 0);
  const plainroot_ui_table_column_v1 columns[] = {
    {sizeof(*columns), "A", 1, 1}, {sizeof(*columns), "B", 1, 1}};
  std::vector<plainroot_ui_table_cell_v1> cells(24, {sizeof(plainroot_ui_table_cell_v1), "x", 1});
  auto *table = plainroot_ui_table_create_v1(ui, columns, 2, "Table", 5, 0);
  auto relayout = [&] { return layout(ui, 20, 30, 140, 80); };
  if (!add(outer, inner) || !add(inner, table) ||
      plainroot_ui_table_set_rows_v1(table, cells.data(), 12, 2) ||
      plainroot_ui_context_set_root_v1(ui, outer) ||
      plainroot_ui_scroll_area_set_content_size_v1(outer, 360, 185) ||
      plainroot_ui_scroll_area_set_content_scale_v1(outer, 1.25F) || !relayout())
    return false;
  const auto initial = parts(table);
  if (!require(initial.size() == 26 && showing(table) && initial[0].showing &&
               !initial[1].showing && !initial.back().showing,
               "visible table exposes only cells inside both scaled scroll viewports")) return false;
  if (plainroot_ui_scroll_area_set_offset_v1(inner, 0, 10000) || !relayout()) return false;
  const auto scrolled = parts(table);
  if (!require(!scrolled[0].showing && !scrolled[24].showing,
               "outer viewport still clips a row revealed in the inner scroll area")) return false;
  if (plainroot_ui_scroll_area_set_offset_v1(outer, 10000, 10000) || !relayout()) return false;
  const auto bottom = parts(table);
  return require(bottom.back().showing && !bottom[24].showing && !bottom[0].showing,
                 "scrolling both axes reveals the last cell and clips its neighbors");
}

bool clipped_links() {
  Context context;
  auto *ui = context.get();
  auto *scroll = plainroot_ui_vertical_scroll_area_create_v1(ui, 0, 0, 0);
  auto *text = plainroot_ui_rich_text_create_v1(ui, 0, 0);
  auto noop = [](void *, const char *, uint32_t) {};
  const plainroot_ui_rich_text_span_v1 spans[] = {
    {sizeof(*spans), "First", 5, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0, "first", 5, noop, nullptr},
    {sizeof(*spans), "\n1\n2\n3\n4\n5\n", 11, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0, nullptr, 0, nullptr, nullptr},
    {sizeof(*spans), "Last", 4, PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0, "last", 4, noop, nullptr}};
  if (!add(scroll, text) || plainroot_ui_context_set_root_v1(ui, scroll) ||
      plainroot_ui_rich_text_append_spans_v1(text, spans, 3) || !layout(ui, 0, 0, 180, 45)) return false;
  auto links = parts(text);
  if (!require(links.size() == 2 && links[0].bounds.width > 0 && links[1].bounds.height > 0 &&
               links[0].showing && !links[1].showing,
               "links expose their own rendered fragment bounds and visibility")) return false;
  if (plainroot_ui_scroll_area_set_offset_v1(scroll, 0, 1000) || !layout(ui, 0, 0, 180, 45)) return false;
  links = parts(text);
  return require(!links[0].showing && links[1].showing, "link visibility changes while text stays visible");
}

bool popup_clipping() {
  Context context;
  auto *ui = context.get();
  auto *root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto *scroll = plainroot_ui_vertical_scroll_area_create_v1(ui, 0, 52, 0);
  auto *drop = plainroot_ui_dropdown_create_v1(ui, "Choose", 6, 0, nullptr, nullptr);
  std::vector<plainroot_ui_widget*> rows;
  for (uint32_t i = 0; i < 10; ++i) {
    auto *row = plainroot_ui_list_box_option_create_v1(ui, "Option", 6, i + 1, 0);
    if (!add(drop, row)) return false;
    rows.push_back(row);
  }
  if (!add(root, scroll) || !add(scroll, drop) || plainroot_ui_context_set_root_v1(ui, root) ||
      !layout(ui, 20, 30, 200, 180) || plainroot_ui_dropdown_set_open_v1(drop, 1) ||
      !layout(ui, 20, 30, 200, 180)) return false;
  const auto viewport = bounds(scroll);
  return require(bounds(rows[1]).y >= viewport.y + viewport.height && showing(rows[1]) &&
                 !showing(rows.back()), "popup rows escape the trigger scroll area and respect the popup clip");
}
}

int main(int argc, char **argv) {
  plainroot_i18n_options_v1 options{sizeof(options), nullptr, "en"};
  if (plainroot_i18n_initialize_v1(&options, nullptr, 0)) return 1;
  Context context;
  auto *ui = context.get();
  if (!ui) return 1;
  auto *root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  auto *password = plainroot_ui_password_field_create_v1(ui, "private", 7, nullptr, 0, 40, 0, nullptr, nullptr);
  auto *field = plainroot_ui_text_field_create_v1(ui, "aβc", 4, nullptr, 0, 40, 0, nullptr, nullptr);
  if (!add(root, password) || !add(root, field) || plainroot_ui_context_set_root_v1(ui, root) ||
      !layout(ui, 0, 0, 350, 160)) return 1;
  plainroot_ui_accessible_details_v1 details{};
  details.struct_size = sizeof(details);
  if (!require(!plainroot_ui_widget_accessible_details_v1(password, &details) && details.protected_text &&
      !details.text_length && !details.caret_byte && !details.anchor_byte && !*details.text_utf8,
      "password length, contents and selection stay private")) return 1;
  plainroot_ui_accessibility_info_v1 info{};
  info.struct_size = sizeof(info);
  if (argc == 2 && !require(!plainroot_ui_widget_accessibility_v1(password, &info) &&
          std::strcmp(info.name_utf8, argv[1]) == 0, "fallback accessible name uses the UI catalog")) return 1;
  if (!require(!plainroot_ui_widget_accessible_select_text_v1(field, 1, 3) &&
          plainroot_ui_widget_accessible_select_text_v1(field, 1, 2) == PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
          !plainroot_ui_widget_accessible_details_v1(field, &details) &&
          details.anchor_byte == 1 && details.caret_byte == 3, "selection validates UTF-8 boundaries")) return 1;
  const plainroot_ui_widget *surface = nullptr;
  if (!require(!plainroot_ui_context_accessible_surface_v1(ui,0,&surface) && surface == root,
               "the ordinary root is the first accessible surface")) return 1;
  auto *modal = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  plainroot_ui_modal_options_v1 modal_options{};
  modal_options.struct_size = sizeof(modal_options);
  if (!require(!plainroot_ui_context_show_modal_v1(ui, modal, &modal_options, nullptr, nullptr) &&
      !plainroot_ui_context_accessible_surface_v1(ui,0,&surface) && surface == modal &&
      plainroot_ui_widget_accessible_select_text_v1(field,0,1) == PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
      "modal replaces the accessible surface and blocks background editing")) return 1;
  return custom_read_only_text() && clipped_widgets() && clipped_table() &&
         clipped_links() && popup_clipping() ? 0 : 1;
}
