#include "test_support.hpp"
#include <plainroot/ui/accessibility.h>
#include <plainroot/ui/content.h>
#include <plainroot/ui/style.h>
#include <plainroot/i18n/i18n.h>
#include <algorithm>
#include <cstring>

using namespace ui_test;

namespace {
bool custom_chart_role() {
  Context context;
  auto *canvas = plainroot_ui_box_create_v1(
      context.get(), PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  plainroot_ui_accessibility_info_v1 info{};
  info.struct_size = sizeof(info);
  return require(canvas &&
      !plainroot_ui_widget_set_accessible_name_v1(canvas, "Plot", 4) &&
      !plainroot_ui_widget_set_accessibility_role_v1(canvas, PLAINROOT_UI_WIDGET_CHART) &&
      plainroot_ui_widget_set_accessibility_role_v1(canvas, PLAINROOT_UI_WIDGET_CHART + 1) ==
          PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
      !plainroot_ui_widget_accessibility_v1(canvas, &info) &&
      info.role == PLAINROOT_UI_WIDGET_CHART &&
      std::string_view(info.name_utf8, info.name_length) == "Plot" &&
      !plainroot_ui_widget_set_accessibility_role_v1(canvas, 0) &&
      !plainroot_ui_widget_accessibility_v1(canvas, &info) &&
      info.role == PLAINROOT_UI_WIDGET_CONTAINER,
      "chart overrides expose the semantic role and can restore the default");
}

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
  plainroot_ui_accessible_text_span_v1 spans[] = {
      {0, 1, {sizeof(plainroot_ui_rect_v1), 10, 20, 8, 15}},
      {1, 3, {sizeof(plainroot_ui_rect_v1), 18, 20, 8, 15}},
  };
  if (plainroot_ui_widget_set_accessible_text_geometry_v1(canvas, "aβ\nc", 5, 3, spans, 2))
    return false;
  const auto geometry_revision = plainroot_ui_context_accessibility_revision_v1(ui);
  const plainroot_ui_accessible_text_span_v1 *snapshot = nullptr;
  size_t count = 0;
  spans[1].start_byte = 2;
  if (!require(plainroot_ui_widget_set_accessible_text_geometry_v1(canvas, "aβ\nc", 5, 3, spans, 2) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
               plainroot_ui_context_accessibility_revision_v1(ui) == geometry_revision &&
               !plainroot_ui_widget_accessible_text_geometry_v1(canvas, &snapshot, &count) &&
               count == 2 && snapshot && snapshot[1].start_byte == 1 && snapshot[1].bounds.x == 18,
               "a span inside a multibyte character leaves text and geometry intact")) return false;
  spans[1].start_byte = 1;
  spans[1].bounds.y = 35;
  if (!require(!plainroot_ui_widget_set_accessible_text_geometry_v1(canvas, "aβ\nc", 5, 3, spans, 2) &&
               plainroot_ui_context_accessibility_revision_v1(ui) > geometry_revision &&
               !plainroot_ui_widget_accessible_text_geometry_v1(canvas, &snapshot, &count) &&
               count == 2 && snapshot && snapshot[1].bounds.y == 35,
               "a geometry-only update publishes the changed viewport")) return false;
  if (!require(!plainroot_ui_widget_set_accessible_text_v1(canvas, "aβ\nc", 5, 3) &&
               !plainroot_ui_widget_accessible_text_geometry_v1(canvas, &snapshot, &count) &&
               count == 0 && !snapshot,
               "published text without geometry withdraws the old coordinates")) return false;
  return require(!plainroot_ui_widget_set_accessible_text_v1(canvas, nullptr, 0, 0) &&
                 !plainroot_ui_widget_accessible_details_v1(canvas, &details) && !details.has_text,
                 "removing the snapshot withdraws the text interface");
}

bool rich_text_geometry() {
  Context context;
  auto *ui = context.get();
  auto *scroll = plainroot_ui_scroll_area_create_v1(ui, 0, 0, 1);
  auto *text = plainroot_ui_rich_text_create_v1(ui, 0, 0);
  constexpr std::string_view content = "áb אבג";
  if (!add(scroll, text) || plainroot_ui_context_set_root_v1(ui, scroll) ||
      plainroot_ui_rich_text_set_plain_text_v1(text, content.data(), content.size()) ||
      plainroot_ui_scroll_area_set_content_size_v1(scroll, 250, 150) ||
      plainroot_ui_scroll_area_set_content_scale_v1(scroll, 1.25F) ||
      !layout(ui, 10, 20, 150, 66))
    return false;

  const plainroot_ui_accessible_text_span_v1 *spans = nullptr;
  size_t count = 0;
  auto geometry = [&] {
    return plainroot_ui_widget_accessible_text_geometry_v1(text, &spans, &count) ==
            PLAINROOT_UI_RESULT_OK;
  };
  if (!require(geometry() && count == 6 && spans[0].start_byte == 0 &&
               spans[0].end_byte == 3 && spans[5].end_byte == content.size() &&
               spans[3].bounds.x > spans[4].bounds.x &&
               spans[4].bounds.x > spans[5].bounds.x,
               "rich text spans share combining marks and retain UTF-8 order across RTL text"))
    return false;
  for (size_t i = 0; i < count; ++i) {
    const auto &span = spans[i];
    if (!require((i == 0 || spans[i - 1].end_byte <= span.start_byte) &&
                 span.bounds.x >= 10 && span.bounds.x + span.bounds.width <= 160 &&
                 span.bounds.y >= 20 && span.bounds.y + span.bounds.height <= 86 &&
                 span.bounds.width > 0 && span.bounds.height > 0,
                 "rich text has ordered, nonoverlapping UTF-8 ranges clipped to the viewport"))
      return false;
  }

  if (plainroot_ui_scroll_area_set_offset_v1(scroll, 0, 1000) ||
      !layout(ui, 10, 20, 150, 66))
    return false;
  if (!require(geometry() && count == 0 && !spans, "offscreen rich text exposes empty geometry"))
    return false;
  if (plainroot_ui_scroll_area_set_offset_v1(scroll, 0, 0) ||
      !layout(ui, 70, 20, 150, 66))
    return false;
  return require(geometry() && count == 6 && spans[0].bounds.x >= 70,
                 "rich text geometry follows the latest scaled layout after scrolling");
}

bool editable_text_geometry() {
  Context context;
  auto* ui = context.get();
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 4, 1);
  const std::string value = "áβ abc " + std::string(96, 'q') + "z";
  const std::string document = "\ta " + value + "\nline 2\nline 3\nlast";
  auto* field = plainroot_ui_text_field_create_v1(
      ui, value.c_str(), value.size(), nullptr, 0, 4096, 0, nullptr, nullptr);
  auto* area = plainroot_ui_text_area_create_v1(
      ui, document.c_str(), document.size(), nullptr, 0, 4096, 3, 0, nullptr, nullptr);
  auto* password = plainroot_ui_password_field_create_v1(
      ui, "secret", 6, nullptr, 0, 4096, 0, nullptr, nullptr);
  if (!add(root, field) || !add(root, area) || !add(root, password) ||
      plainroot_ui_text_area_set_line_numbers_v1(area, 1) ||
      plainroot_ui_text_area_set_wrap_column_v1(area, 10) ||
      plainroot_ui_context_set_root_v1(ui, root) || !layout(ui, 20, 30, 165, 212))
    return false;

  const plainroot_ui_accessible_text_span_v1* spans = nullptr;
  size_t count = 0;
  const auto geometry = [&](plainroot_ui_widget* widget) {
    return !plainroot_ui_widget_accessible_text_geometry_v1(widget, &spans, &count);
  };
  const auto contains = [&](size_t offset) {
    return count != 0 && std::any_of(spans, spans + count, [&](const auto& span) {
      return span.start_byte <= offset && offset < span.end_byte;
    });
  };
  const auto follow = [&](plainroot_ui_widget* widget, size_t byte) {
    return !plainroot_ui_widget_accessible_select_text_v1(widget, byte, byte) &&
           layout(ui, 20, 30, 165, 212) && geometry(widget);
  };
  const auto end_key = [&](plainroot_ui_widget* widget) {
    const auto revision = plainroot_ui_context_accessibility_revision_v1(ui);
    plainroot_ui_event_v1 event{};
    event.struct_size = sizeof(event);
    event.type = PLAINROOT_UI_EVENT_KEY_DOWN;
    event.key = PLAINROOT_UI_KEY_END;
    event.modifiers = PLAINROOT_UI_MODIFIER_CONTROL;
    return !plainroot_ui_context_handle_event_v1(ui, &event) &&
           plainroot_ui_context_accessibility_revision_v1(ui) > revision &&
           layout(ui, 20, 30, 165, 212) && geometry(widget);
  };
  const auto clipped = [&](plainroot_ui_widget* widget) {
    const auto outer = bounds(widget);
    for (size_t i = 0; i < count; ++i) {
      const auto& box = spans[i].bounds;
      if ((i && spans[i - 1].end_byte > spans[i].start_byte) ||
          box.x <= outer.x || box.x + box.width >= outer.x + outer.width ||
          box.y < outer.y || box.y + box.height > outer.y + outer.height)
        return false;
    }
    return count != 0;
  };

  if (!require(follow(field, 0) && clipped(field) &&
                   spans[0].start_byte == 0 && spans[0].end_byte == 3 &&
                   !contains(value.size() - 1),
               "a field exposes visible UTF-8 clusters inside its padded viewport") ||
      !require(end_key(field) && clipped(field) &&
                   !contains(0) && contains(value.size() - 1),
               "field geometry follows horizontal caret scrolling") ||
      !require(follow(area, 0) && clipped(area) &&
                   spans[0].start_byte == 0 && spans[0].end_byte == 1 &&
                   contains(document.find(value) + 14) && !contains(document.size() - 1),
               "a text area maps tab expansion and soft-wrapped rows to original bytes") ||
      !require(end_key(area) && clipped(area) &&
                   !contains(0) && contains(document.size() - 1),
               "text area geometry follows vertical caret scrolling"))
    return false;
  return require(geometry(password) && !spans && count == 0,
                 "masked fields expose empty character geometry");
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
  bool focused;
};

std::vector<Part> parts(const plainroot_ui_widget *widget) {
  std::vector<Part> result;
  plainroot_ui_widget_visit_accessible_parts_v1(widget,
      [](void *data, const plainroot_ui_accessible_part_v1 *part) {
        static_cast<std::vector<Part>*>(data)->push_back(
            {part->bounds, (part->state & PLAINROOT_UI_WIDGET_STATE_SHOWING) != 0,
             (part->state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) != 0});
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
  if (!require(std::ranges::none_of(initial, &Part::focused),
               "read-only table parts expose no virtual keyboard focus")) return false;
  if (plainroot_ui_scroll_area_set_offset_v1(inner, 0, 10000) || !relayout()) return false;
  const auto scrolled = parts(table);
  if (!require(!scrolled[0].showing && !scrolled[24].showing,
               "outer viewport still clips a row revealed in the inner scroll area")) return false;
  if (plainroot_ui_scroll_area_set_offset_v1(outer, 10000, 10000) || !relayout()) return false;
  const auto bottom = parts(table);
  return require(bottom.back().showing && !bottom[24].showing && !bottom[0].showing,
                 "scrolling both axes reveals the last cell and clips its neighbors");
}

bool focused_table_header_follows_scroll(uint32_t direction) {
  Context context(direction);
  auto* ui = context.get();
  auto* scroll = plainroot_ui_scroll_area_create_v1(ui, 0, 0, 0);
  const plainroot_ui_table_column_v1 columns[] = {
      {sizeof(*columns), "Column A", 8, 1}, {sizeof(*columns), "Column B", 8, 1},
      {sizeof(*columns), "Column C", 8, 1}, {sizeof(*columns), "Column D", 8, 1}};
  auto* table = plainroot_ui_table_create_v1(ui, columns, 4, "Table", 5, 0);
  const std::vector<plainroot_ui_table_cell_v1> cells(
      48, {sizeof(plainroot_ui_table_cell_v1), "x", 1});
  uint32_t sorted_column = 0;
  const auto sort = [](void* data, plainroot_ui_widget*, uint32_t column, uint32_t) {
    *static_cast<uint32_t*>(data) = column;
  };
  const auto relayout = [&] { return layout(ui, 20, 30, 165, 95); };
  const auto focus = [&] {
    return plainroot_ui_widget_accessibility_perform_action_v1(
        table, PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS) == PLAINROOT_UI_RESULT_OK;
  };
  if (!add(scroll, table) ||
      plainroot_ui_table_set_sort_callback_v1(table, sort, &sorted_column) ||
      plainroot_ui_table_set_rows_v1(table, cells.data(), 12, 4) ||
      plainroot_ui_context_set_root_v1(ui, scroll) || !relayout() || !focus() ||
      plainroot_ui_scroll_area_set_offset_v1(scroll, 0, 0) || !relayout())
    return false;

  const bool rtl = direction == PLAINROOT_UI_TEXT_RTL;
  const uint32_t forward = rtl ? PLAINROOT_UI_KEY_LEFT : PLAINROOT_UI_KEY_RIGHT;
  const uint32_t backward = rtl ? PLAINROOT_UI_KEY_RIGHT : PLAINROOT_UI_KEY_LEFT;
  const auto only_header_focused = [&](uint32_t column) {
    const auto table_parts = parts(table);
    return table_parts.size() > column && table_parts[column].focused &&
           std::ranges::count_if(table_parts, &Part::focused) == 1;
  };
  const auto press = [&](uint32_t key) {
    auto key_event = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, key);
    if (plainroot_ui_context_handle_event_v1(ui, &key_event)) return false;
    key_event.type = PLAINROOT_UI_EVENT_KEY_UP;
    return plainroot_ui_context_handle_event_v1(ui, &key_event) == PLAINROOT_UI_RESULT_OK;
  };
  const auto fully_visible = [&](uint32_t column) {
    const auto headers = parts(table);
    if (headers.size() < 4 || !headers[column].showing) return false;
    const auto& header = headers[column].bounds;
    const auto area = bounds(scroll);
    const float gutter = 10.0F;
    const float left = area.x + (rtl ? gutter : 0.0F);
    const float right = area.x + area.width - (rtl ? 0.0F : gutter);
    return header.x >= left - 0.01F && header.x + header.width <= right + 0.01F &&
           near(header.y, area.y);
  };

  if (!require(fully_visible(0) && !parts(table)[3].showing,
               "the first header starts visible with the last outside the viewport") ||
      !require(only_header_focused(0), "table focus identifies its active header") ||
      !press(forward) || !relayout() ||
      !require(fully_visible(1) && only_header_focused(1),
               "a physical arrow reveals and focuses the next header") ||
      !press(forward) || !press(forward) || !press(backward) || !relayout() ||
      !require(fully_visible(2), "queued arrows reveal the final focused header") ||
      !press(forward) || !relayout() || !press(PLAINROOT_UI_KEY_SPACE) ||
      !require(fully_visible(3) && sorted_column == 3,
               "the last header stays visible and activates its own sort"))
    return false;

  const auto blur = event(PLAINROOT_UI_EVENT_FOCUS_LOST);
  return plainroot_ui_scroll_area_set_offset_v1(scroll, 0, 10000) == PLAINROOT_UI_RESULT_OK &&
         relayout() && focus() && relayout() &&
         require(fully_visible(3), "focusing the table returns to its active header") &&
         plainroot_ui_scroll_area_set_offset_v1(scroll, 10000, 10000) == PLAINROOT_UI_RESULT_OK &&
         relayout() &&
         plainroot_ui_widget_activate_accessible_part_v1(table, 1) == PLAINROOT_UI_RESULT_OK &&
         relayout() &&
         require(fully_visible(0) && sorted_column == 0 && only_header_focused(0),
                 "an accessibility action reveals, focuses, and sorts by the requested header") &&
         plainroot_ui_context_handle_event_v1(ui, &blur) == PLAINROOT_UI_RESULT_OK &&
         require(std::ranges::none_of(parts(table), &Part::focused),
                 "a table that loses focus clears its virtual focus");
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

bool explicit_actions() {
  using enum plainroot_ui_accessibility_action_v1;
  Context context;
  auto *ui = context.get();
  if (!ui) return false;
  auto *root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  auto *disclosure = plainroot_ui_disclosure_create_v1(ui, "More", 4, 0, 0, nullptr, nullptr);
  auto *child = plainroot_ui_button_create_v1(ui, "Details", 7, 0, nullptr, nullptr);
  auto *dropdown = plainroot_ui_dropdown_create_v1(ui, "Choose", 6, 0, nullptr, nullptr);
  auto *option = plainroot_ui_list_box_option_create_v1(ui, "Option", 6, 1, 0);
  unsigned activations = 0;
  auto *button = plainroot_ui_button_create_v1(ui, "Run", 3, 0,
      [](void *data, plainroot_ui_widget *) { ++*static_cast<unsigned *>(data); }, &activations);
  if (!add(disclosure, child) || !add(dropdown, option) ||
      !add(root, disclosure) || !add(root, dropdown) || !add(root, button) ||
      plainroot_ui_context_set_root_v1(ui, root) || !layout(ui, 0, 0, 400, 400))
    return false;

  const auto act = plainroot_ui_widget_accessibility_perform_action_v1;
  const auto invalid = PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  uint32_t expanded = 0;
  if (!require(!act(disclosure, PLAINROOT_UI_ACCESSIBILITY_ACTION_COLLAPSE) &&
               !plainroot_ui_disclosure_get_expanded_v1(disclosure, &expanded) && !expanded,
               "collapsing an already collapsed disclosure keeps it collapsed")) return false;
  if (!require(!act(disclosure, PLAINROOT_UI_ACCESSIBILITY_ACTION_EXPAND) &&
               !act(disclosure, PLAINROOT_UI_ACCESSIBILITY_ACTION_EXPAND) &&
               !plainroot_ui_disclosure_get_expanded_v1(disclosure, &expanded) && expanded &&
               !act(disclosure, PLAINROOT_UI_ACCESSIBILITY_ACTION_DEFAULT) &&
               !plainroot_ui_disclosure_get_expanded_v1(disclosure, &expanded) && !expanded,
               "disclosure expand is idempotent and default still toggles")) return false;
  if (!require(!act(dropdown, PLAINROOT_UI_ACCESSIBILITY_ACTION_EXPAND) &&
               !act(dropdown, PLAINROOT_UI_ACCESSIBILITY_ACTION_EXPAND) &&
               !plainroot_ui_dropdown_get_open_v1(dropdown, &expanded) && expanded &&
               !act(dropdown, PLAINROOT_UI_ACCESSIBILITY_ACTION_COLLAPSE) &&
               !act(dropdown, PLAINROOT_UI_ACCESSIBILITY_ACTION_COLLAPSE) &&
               !plainroot_ui_dropdown_get_open_v1(dropdown, &expanded) && !expanded,
               "explicit dropdown open and close are each idempotent")) return false;
  if (!require(act(button, PLAINROOT_UI_ACCESSIBILITY_ACTION_EXPAND) == invalid &&
               act(button, PLAINROOT_UI_ACCESSIBILITY_ACTION_COLLAPSE) == invalid &&
               act(button, PLAINROOT_UI_ACCESSIBILITY_ACTION_SELECT) == invalid &&
               activations == 0 && !act(button, PLAINROOT_UI_ACCESSIBILITY_ACTION_DEFAULT) &&
               activations == 1, "unsupported actions cannot activate a normal button")) return false;
  if (!require(!plainroot_ui_widget_set_enabled_v1(dropdown, 0) &&
               act(dropdown, PLAINROOT_UI_ACCESSIBILITY_ACTION_EXPAND) == invalid &&
               !plainroot_ui_widget_set_enabled_v1(dropdown, 1),
               "disabled controls reject explicit expansion")) return false;
  auto *modal = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  plainroot_ui_modal_options_v1 modal_options{};
  modal_options.struct_size = sizeof(modal_options);
  return require(!plainroot_ui_context_show_modal_v1(ui, modal, &modal_options, nullptr, nullptr) &&
                 act(disclosure, PLAINROOT_UI_ACCESSIBILITY_ACTION_EXPAND) == invalid,
                 "background controls reject explicit expansion while a modal is open");
}
}

int main(int argc, char **argv) {
  plainroot_i18n_options_v1 options{sizeof(options), nullptr, "en"};
  if (plainroot_i18n_initialize_v1(&options, nullptr, 0)) return 1;
  if (!custom_chart_role()) return 1;
  Context context;
  auto *ui = context.get();
  if (!ui) return 1;
  auto *root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  auto *password = plainroot_ui_password_field_create_v1(ui, "private", 7, nullptr, 0, 40, 0, nullptr, nullptr);
  unsigned changes = 0;
  auto *field = plainroot_ui_text_field_create_v1(ui, "aβc", 4, nullptr, 0, 40, 0,
      [](void *data, plainroot_ui_widget *) { ++*static_cast<unsigned *>(data); }, &changes);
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
  const auto invalid = PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (!require(plainroot_ui_widget_supports_accessible_text_edit_v1(field) &&
          !plainroot_ui_widget_supports_accessible_text_edit_v1(password) &&
          plainroot_ui_widget_accessible_replace_text_v1(password, 0, 0, "x", 1) == invalid &&
          plainroot_ui_widget_accessible_replace_text_v1(field, 2, 3, "", 0) == invalid &&
          plainroot_ui_widget_accessible_replace_text_v1(field, 1, 3, "\xff", 1) == invalid &&
          changes == 0, "direct editing rejects protected and malformed ranges before mutation")) return 1;
  if (!require(!plainroot_ui_widget_accessibility_perform_action_v1(password, PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS) &&
          !plainroot_ui_widget_accessible_replace_text_v1(field, 1, 3, "ש", 2) &&
          !plainroot_ui_widget_accessible_details_v1(field, &details) &&
          std::strcmp(details.text_utf8, "aשc") == 0 && details.anchor_byte == 3 && details.caret_byte == 3 &&
          !plainroot_ui_widget_accessibility_v1(password, &info) &&
          (info.state & PLAINROOT_UI_WIDGET_STATE_FOCUSED) && changes == 1,
          "replacing a character moves the caret and invokes the normal callback without moving focus")) return 1;
  if (!require(!plainroot_ui_widget_accessible_replace_text_v1(field, 1, 3, "ש", 2) &&
          !plainroot_ui_widget_set_enabled_v1(field, 0) &&
          plainroot_ui_widget_accessible_replace_text_v1(field, 1, 3, "", 0) == invalid && changes == 1 &&
          !plainroot_ui_widget_set_enabled_v1(field, 1),
          "unchanged text and disabled controls do not publish edits")) return 1;
  const plainroot_ui_widget *surface = nullptr;
  if (!require(!plainroot_ui_context_accessible_surface_v1(ui,0,&surface) && surface == root,
               "the ordinary root is the first accessible surface")) return 1;
  auto *modal = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  plainroot_ui_modal_options_v1 modal_options{};
  modal_options.struct_size = sizeof(modal_options);
  if (!require(!plainroot_ui_context_show_modal_v1(ui, modal, &modal_options, nullptr, nullptr) &&
      !plainroot_ui_context_accessible_surface_v1(ui,0,&surface) && surface == modal &&
      plainroot_ui_widget_accessible_select_text_v1(field,0,1) == invalid &&
      plainroot_ui_widget_accessible_replace_text_v1(field, 0, 1, "", 0) == invalid && changes == 1,
      "modal replaces the accessible surface and blocks background editing")) return 1;
  return custom_read_only_text() && rich_text_geometry() && editable_text_geometry() && clipped_widgets() && clipped_table() &&
         focused_table_header_follows_scroll(PLAINROOT_UI_TEXT_LTR) &&
         focused_table_header_follows_scroll(PLAINROOT_UI_TEXT_RTL) &&
         clipped_links() && popup_clipping() && explicit_actions() ? 0 : 1;
}
