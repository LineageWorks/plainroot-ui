#include "test_support.hpp"

#include <plainroot/ui/accessibility.h>
#include <algorithm>
#include <array>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <tuple>

namespace {

using Color = std::array<float, 4>;
using Geometry = std::tuple<uint32_t, uint32_t, float, float, float>;

struct Paint {
  std::vector<Geometry> glyphs;
  std::vector<Color> colors;
  std::vector<float> baselines;
  bool all_text_clipped = true;
};

void check(bool condition, const char* message) {
  if (!condition) throw std::runtime_error(message);
}

Paint emit(plainroot_ui_context* context) {
  const std::unique_ptr<plainroot_render_command_list_v2,
      decltype(&plainroot_render_command_list_v2_destroy)>
      commands(plainroot_render_command_list_v2_create(), plainroot_render_command_list_v2_destroy);
  check(commands && plainroot_ui_context_emit_v1(context, commands.get()) == PLAINROOT_UI_RESULT_OK,
        "emit the text area");
  Paint paint;
  for (size_t index = 0; index < plainroot_render_command_list_v2_count(commands.get()); ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    command.base.struct_size = sizeof(command.base);
    check(plainroot_render_command_list_v2_get(commands.get(), index, &command), "read paint command");
    const auto& color = command.base.color;
    if (command.layout != nullptr) {
      paint.baselines.push_back(command.base.y);
      paint.all_text_clipped &= command.base.clip_width > 0.0F;
    }
    for (size_t i = 0; i < plainroot_render_text_layout_glyph_count(command.layout); ++i) {
      plainroot_render_text_glyph_v1 glyph{};
      glyph.struct_size = sizeof(glyph);
      check(plainroot_render_text_layout_glyph_v1(command.layout, i, &glyph), "read painted glyph");
      paint.glyphs.emplace_back(glyph.glyph_id, glyph.cluster, command.base.x + glyph.x,
                               command.base.y + glyph.y, glyph.advance_x);
      paint.colors.push_back({color[0], color[1], color[2], color[3]});
    }
  }
  return paint;
}

void exercise_wrap(plainroot_ui_context* context, float width, float height) {
  const std::string input =
      "alpha beta gamma delta epsilon zeta eta theta iota kappa lambda mu "
      "abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwxyzabcdefghijklmn"
      "\nعربي עברית é and another line";
  unsigned changes = 0;
  auto* area = plainroot_ui_text_area_create_v1(context, input.data(), input.size(),
      nullptr, 0, 4096, 40, 1.0F,
      [](void* data, plainroot_ui_widget*) { ++*static_cast<unsigned*>(data); }, &changes);
  auto* root = plainroot_ui_box_create_v1(context, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  check(ui_test::add(root, area) && plainroot_ui_context_set_root_v1(context, root) == PLAINROOT_UI_RESULT_OK &&
        plainroot_ui_text_area_set_selection_v1(area, 0, 0) == PLAINROOT_UI_RESULT_OK &&
        ui_test::layout(context, 0, 0, width, height), "lay out unmodified text");
  const auto normal = emit(context);
  if (width == 390) check(normal.baselines.size() > 2, "resize wraps without a custom column");
  check(plainroot_ui_text_area_set_wrap_column_v1(area, 12) == PLAINROOT_UI_RESULT_OK &&
        ui_test::layout(context, 0, 0, width, height), "apply a narrower soft-wrap margin");
  const auto narrow = emit(context);
  check(normal.all_text_clipped && narrow.all_text_clipped, "text drawing is clipped to the editor");
  check(narrow.baselines.size() > normal.baselines.size(), "margin makes additional visual rows");
  const char* data = nullptr;
  uint32_t bytes = 0;
  check(plainroot_ui_text_field_get_text_v1(area, &data, &bytes) == PLAINROOT_UI_RESULT_OK &&
        std::string_view(data, bytes) == input && changes == 0, "reflow preserves bytes and edit notifications");
  check(plainroot_ui_text_area_set_line_numbers_v1(area, 1) == PLAINROOT_UI_RESULT_OK &&
        ui_test::layout(context, 0, 0, width, height), "line numbers work with wrapped continuations");
  const auto numbered = emit(context);
  check(numbered.glyphs.size() == narrow.glyphs.size() + 2,
        "line numbers count original newlines and skip wrapped continuations");
  check(plainroot_ui_widget_accessibility_perform_action_v1(
            area, PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS) == PLAINROOT_UI_RESULT_OK,
        "focus the wrapped text");
  struct Selection {
    unsigned calls = 0;
    size_t anchor = 0;
    size_t cursor = 0;
    plainroot_ui_result_v1 result = PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  } selection;
  check(plainroot_ui_text_area_set_selection_callback_v1(
            area, [](void* data, plainroot_ui_widget* widget) {
              auto& observed = *static_cast<Selection*>(data);
              ++observed.calls;
              observed.result = plainroot_ui_text_area_get_selection_v1(
                  widget, &observed.anchor, &observed.cursor);
            }, &selection) == PLAINROOT_UI_RESULT_OK,
        "observe the selection separately from text edits");
  const auto press = [&](uint32_t key) {
    auto down = ui_test::event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, key);
    auto up = ui_test::event(PLAINROOT_UI_EVENT_KEY_UP, 0, 0, key);
    check(plainroot_ui_context_handle_event_v1(context, &down) == PLAINROOT_UI_RESULT_OK &&
          plainroot_ui_context_handle_event_v1(context, &up) == PLAINROOT_UI_RESULT_OK, "deliver key");
  };
  size_t page_anchor = 0;
  size_t page_cursor = 0;
  const auto before_page_down = plainroot_ui_context_accessibility_revision_v1(context);
  press(PLAINROOT_UI_KEY_PAGE_DOWN);
  check(plainroot_ui_context_accessibility_revision_v1(context) > before_page_down,
        "Page Down publishes the new accessibility caret position");
  check(plainroot_ui_text_area_get_selection_v1(area, &page_anchor, &page_cursor) == PLAINROOT_UI_RESULT_OK &&
        page_cursor > 0 && page_anchor == page_cursor, "Page Down advances the caret into the new page");
  press(PLAINROOT_UI_KEY_PAGE_UP);
  check(plainroot_ui_text_area_get_selection_v1(area, &page_anchor, &page_cursor) == PLAINROOT_UI_RESULT_OK &&
        page_cursor == 0, "Page Up returns the caret to the first page");
  check(selection.calls == 2 && selection.result == PLAINROOT_UI_RESULT_OK &&
        selection.anchor == 0 && selection.cursor == 0 && changes == 0,
        "keyboard navigation publishes the settled caret without a text edit");
  check(plainroot_ui_widget_accessible_select_text_v1(area, 2, 5) == PLAINROOT_UI_RESULT_OK &&
        selection.calls == 3 && selection.anchor == 2 && selection.cursor == 5,
        "accessibility publishes both settled selection endpoints");
  check(plainroot_ui_text_area_set_selection_v1(area, 2, 5) == PLAINROOT_UI_RESULT_OK &&
        selection.calls == 3 && changes == 0, "an unchanged selection publishes no callback");
  check(plainroot_ui_text_area_set_selection_callback_v1(area, nullptr, nullptr) == PLAINROOT_UI_RESULT_OK &&
        plainroot_ui_text_area_set_selection_v1(area, 0, 0) == PLAINROOT_UI_RESULT_OK &&
        selection.calls == 3, "unregister the observer before later selection changes");
  press(PLAINROOT_UI_KEY_END);
  size_t anchor = 0;
  size_t at_wrap = 0;
  check(plainroot_ui_text_area_get_selection_v1(area, &anchor, &at_wrap) == PLAINROOT_UI_RESULT_OK &&
        at_wrap > 0 && at_wrap < input.find('\n') && input[at_wrap - 1] == ' ',
        "End stops at a word boundary on the visual row");
  press(PLAINROOT_UI_KEY_DELETE);
  auto expected = input;
  expected.erase(at_wrap, 1);
  check(plainroot_ui_text_field_get_text_v1(area, &data, &bytes) == PLAINROOT_UI_RESULT_OK &&
        std::string_view(data, bytes) == expected, "Delete crosses a soft wrap without a synthetic newline");
  press(PLAINROOT_UI_KEY_ENTER);
  expected.insert(at_wrap, 1, '\n');
  check(plainroot_ui_text_field_get_text_v1(area, &data, &bytes) == PLAINROOT_UI_RESULT_OK &&
        std::string_view(data, bytes) == expected, "Enter is an explicit newline edit");
}

Color color(plainroot_ui_context* context, uint32_t role) {
  Color result{};
  check(plainroot_ui_context_theme_color_v3(context, role, result.data()) == PLAINROOT_UI_RESULT_OK,
        "read semantic theme color");
  return result;
}

void exercise(plainroot_ui_context* context, float width, float height) {
  plainroot_ui_theme_v3 theme{};
  theme.struct_size = sizeof(theme);
  check(plainroot_ui_theme_default_v3(PLAINROOT_UI_THEME_DARK, &theme) == PLAINROOT_UI_RESULT_OK &&
        plainroot_ui_context_set_theme_v3(context, &theme) == PLAINROOT_UI_RESULT_OK, "apply the dark theme");
  constexpr std::string_view input = "é\tconstexpr int width = 42;\n";
  auto* area = plainroot_ui_text_area_create_v1(context, input.data(), input.size(), "",
                                               0, 4096, 8, 1.0F, nullptr, nullptr);
  auto* root = plainroot_ui_box_create_v1(context, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  check(ui_test::add(root, area) && plainroot_ui_context_set_root_v1(context, root) == PLAINROOT_UI_RESULT_OK &&
        ui_test::layout(context, 0, 0, width, height), "mount and lay out the text area");
  const auto plain = emit(context);
  plainroot_ui_text_color_range_v1 range{sizeof(range), PLAINROOT_UI_COLOR_TERTIARY_V3, 3, 12};
  check(plainroot_ui_text_area_set_color_ranges_v1(area, &range, 1) == PLAINROOT_UI_RESULT_OK,
        "set a UTF-8 range after an expanded tab");
  range.begin_utf8_byte = 1;
  check(plainroot_ui_text_area_set_color_ranges_v1(area, &range, 1) == PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
        "reject a range starting inside a multibyte character");
  const auto painted = emit(context);
  const auto before_theme = color(context, PLAINROOT_UI_COLOR_TERTIARY_V3);
  check(!plain.glyphs.empty() && plain.glyphs == painted.glyphs, "color preserves the shaped glyph positions");
  check(std::count(painted.colors.begin(), painted.colors.end(), before_theme) == 9,
        "only the nine glyphs in constexpr use the requested color");

  check(plainroot_ui_theme_default_v3(PLAINROOT_UI_THEME_LIGHT, &theme) == PLAINROOT_UI_RESULT_OK &&
        plainroot_ui_context_set_theme_v3(context, &theme) == PLAINROOT_UI_RESULT_OK &&
        ui_test::layout(context, 0, 0, width, height), "change the theme with ranges installed");
  const auto themed = emit(context);
  const auto after_theme = color(context, PLAINROOT_UI_COLOR_TERTIARY_V3);
  check(after_theme != before_theme && std::count(themed.colors.begin(), themed.colors.end(), after_theme) == 9,
        "a new theme recolors the existing range");

  check(plainroot_ui_text_area_set_selection_v1(area, 3, 12) == PLAINROOT_UI_RESULT_OK &&
        ui_test::layout(context, 0, 0, width, height), "select the highlighted keyword");
  const auto selected = emit(context);
  const auto on_primary = color(context, PLAINROOT_UI_COLOR_ON_PRIMARY_V3);
  check(std::ranges::find(selected.colors, on_primary) != selected.colors.end(),
        "selected glyphs retain the selection foreground");

  check(plainroot_ui_widget_set_text_v1(area, "int count;", 10) == PLAINROOT_UI_RESULT_OK &&
        plainroot_ui_text_area_set_selection_v1(area, 0, 0) == PLAINROOT_UI_RESULT_OK &&
        ui_test::layout(context, 0, 0, width, height), "edit the source");
  const auto edited = emit(context);
  check(std::ranges::find(edited.colors, after_theme) == edited.colors.end(),
        "editing invalidates the previous color ranges");
}

}  // namespace

int main() {
  try {
    constexpr std::array<std::pair<float, float>, 3> sizes{{{390, 844}, {768, 1024}, {1366, 768}}};
    for (const auto& [width, height] : sizes) {
      ui_test::Context context;
      check(static_cast<bool>(context), "initialize the test UI");
      exercise(context.get(), width, height);
      exercise_wrap(context.get(), width, height);
      ui_test::Context rtl(PLAINROOT_UI_TEXT_RTL);
      check(static_cast<bool>(rtl), "initialize the RTL test UI");
      exercise_wrap(rtl.get(), width, height);
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
