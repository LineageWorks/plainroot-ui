#include "test_support.hpp"

#include "widgets_internal.hpp"

#include <string>
#include <string_view>

using namespace ui_test;

int main() {
  Context context;
  if (!require(static_cast<bool>(context), "UI context creation")) return 1;

  std::string long_line(64 * 1024, 'x');
  auto *area = plainroot_ui_text_area_create_v1(
      context.get(), long_line.data(), static_cast<uint32_t>(long_line.size()),
      "", 0, static_cast<uint32_t>(long_line.size() + 1), 4, 0.0F, nullptr,
      nullptr);
  auto *root = plainroot_ui_box_create_v1(
      context.get(), PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 0.0F);
  if (!require(area != nullptr && root != nullptr,
               "creates a text area for a 64 KiB line") ||
      !add(root, area) ||
      !require(plainroot_ui_context_set_root_v1(context.get(), root) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets the text area root"))
    return 1;

  const auto *internal = reinterpret_cast<const plainroot_ui_widget *>(area);
  if (!require(internal->text_lines.size() == 1,
               "lays out the long line") ||
      !require(internal->text_lines.front().display_text.empty() &&
                   internal->text_lines.front().source_to_display.empty() &&
                   internal->text_lines.front().display_to_source.empty() &&
                   internal->text_lines.front().display_source_boundary.empty(),
               "keeps identity-mapped UTF-8 lines free of per-byte maps and copies"))
    return 1;
  uint32_t rendered_length = 0;
  const char *rendered_text = plainroot_render_text_layout_utf8(
      internal->text_lines.front().layout, &rendered_length);
  if (!require(rendered_text != nullptr && rendered_length == long_line.size() &&
                   std::string_view(rendered_text, rendered_length) == long_line,
               "passes the unchanged long line to the renderer"))
    return 1;

  constexpr char tabbed[] = "\tX";
  if (!require(plainroot_ui_widget_set_text_v1(area, tabbed,
                                               sizeof(tabbed) - 1) ==
                   PLAINROOT_UI_RESULT_OK,
               "updates the text area with a tab") ||
      !require(internal->text_lines.size() == 1 &&
                   internal->text_lines.front().display_text == "    X" &&
                   internal->text_lines.front().source_to_display.size() == 3 &&
                   !internal->text_lines.front().display_to_source.empty() &&
                   !internal->text_lines.front().display_source_boundary.empty(),
               "retains explicit mappings for tab-expanded text"))
    return 1;
  rendered_text = plainroot_render_text_layout_utf8(
      internal->text_lines.front().layout, &rendered_length);
  if (!require(rendered_text != nullptr &&
                   std::string_view(rendered_text, rendered_length) == "    X",
               "renders the tab-expanded text"))
    return 1;

  return 0;
}
