#include "test_support.hpp"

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
    }
  } catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
