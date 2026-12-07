#include "test_support.hpp"

#include <plainroot/ui/content.h>

#include <array>
#include <cmath>
#include <cstring>

using namespace ui_test;

namespace {

bool test_code_selection() {
  Context context(PLAINROOT_UI_TEXT_RTL, "he-IL");
  if (!context) return false;
  auto* ui = context.get();
  const std::string prefix = "line\r\n\nline\nline\nline\nline\n" + std::string(100, 'x');
  const std::string source = prefix + "אב\nend\nend\nend\n";
  auto* code = plainroot_ui_code_block_create_v1(ui, source.data(), source.size(), 200, 3, 1);
  size_t anchor = 0;
  size_t cursor = 0;
  float x = 0;
  float y = 0;
  return require(code && plainroot_ui_context_set_root_v1(ui, code) == PLAINROOT_UI_RESULT_OK &&
      plainroot_ui_code_block_select_range_v1(code, prefix.size() + 4, prefix.size()) == PLAINROOT_UI_RESULT_OK &&
      plainroot_ui_code_block_select_range_v1(code, prefix.size(), prefix.size() + 1) ==
          PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
      layout(ui, 0, 0, 200, 75) &&
      plainroot_ui_code_block_get_selection_v1(code, &anchor, &cursor) == PLAINROOT_UI_RESULT_OK &&
      anchor == prefix.size() + 4 && cursor == prefix.size() &&
      plainroot_ui_scroll_area_get_offset_v1(code, &x, &y) == PLAINROOT_UI_RESULT_OK && x > 0 && y > 0,
      "code selection keeps UTF-8 offsets and scrolls both axes after layout");
}

bool test_rtl_text(const char* language, const char* sample,
                   const char* expected_selection) {
  Context context(PLAINROOT_UI_TEXT_RTL, language);
  if (!require(static_cast<bool>(context), "RTL UI context creation"))
    return false;
  auto* ui = context.get();
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* text = plainroot_ui_rich_text_create_v1(ui, 180, 0);
  if (!require(root != nullptr && text != nullptr,
               "creates an RTL rich text widget"))
    return false;
  const size_t sample_length = std::strlen(sample);
  if (
      plainroot_ui_rich_text_append_v1(
          text, sample, sample_length, PLAINROOT_UI_COLOR_TEXT_PRIMARY,
          0, nullptr, 0, nullptr, nullptr) != PLAINROOT_UI_RESULT_OK ||
      !add(root, text) || plainroot_ui_context_set_root_v1(ui, root) !=
          PLAINROOT_UI_RESULT_OK || !layout(ui, 0, 0, 220, 80))
    return false;

  const auto rect = bounds(text);
  auto down = event(PLAINROOT_UI_EVENT_POINTER_DOWN,
                    rect.x + rect.width - 1.0F,
                    rect.y + rect.height / 2.0F);
  if (!require(plainroot_ui_context_handle_event_v1(ui, &down) ==
                   PLAINROOT_UI_RESULT_OK,
               "places the RTL cursor at the visual right edge"))
    return 1;

  auto move = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_LEFT);
  move.modifiers = PLAINROOT_UI_MODIFIER_SHIFT;
  if (!require(plainroot_ui_context_handle_event_v1(ui, &move) ==
                   PLAINROOT_UI_RESULT_OK,
               "moves the RTL cursor left while extending selection"))
    return false;

  std::vector<char> selection(sample_length + 1);
  size_t required = 0;
  if (!require(plainroot_ui_rich_text_get_selection_v1(
                   text, selection.data(), selection.size(), &required) ==
                   PLAINROOT_UI_RESULT_OK &&
                   std::string(selection.data(), required) == expected_selection,
               "visual left selects the first logical character"))
    return false;

  auto* commands = plainroot_render_command_list_v2_create();
  const bool selection_layout_ok = layout(ui, 0, 0, 220, 80);
  const auto emit_result = commands == nullptr || !selection_layout_ok
      ? PLAINROOT_UI_RESULT_OUT_OF_MEMORY
      : plainroot_ui_context_emit_v1(ui, commands);
  if (!require(emit_result == PLAINROOT_UI_RESULT_OK,
               "emits the RTL text selection")) {
    std::cerr << "emit result: " << emit_result << '\n';
    plainroot_render_command_list_v2_destroy(commands);
    return false;
  }
  bool selection_at_visual_right = false;
  const size_t command_count =
      plainroot_render_command_list_v2_count(commands);
  for (size_t index = 0; index < command_count; ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, index, &command) &&
        command.base.type == PLAINROOT_RENDER_COMMAND_RECTANGLE &&
        command.base.x + command.base.width > rect.x + rect.width - 20.0F)
      selection_at_visual_right = true;
  }
  plainroot_render_command_list_v2_destroy(commands);
  if (!require(selection_at_visual_right,
               "highlights the selected RTL character at the visual right"))
    return false;
  return true;
}

bool test_content_direction(const char* language, const char* source,
                            const char* expected_rtl) {
  Context context(PLAINROOT_UI_TEXT_RTL, language);
  auto* ui = context.get();
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* text = plainroot_ui_rich_text_create_v1(ui, 0, 0);
  if (!require(text &&
      plainroot_ui_widget_set_text_direction_v1(root, PLAINROOT_UI_TEXT_DIRECTION_AUTO) ==
          PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
      plainroot_ui_widget_set_text_direction_v1(text, PLAINROOT_UI_TEXT_DIRECTION_AUTO) ==
          PLAINROOT_UI_RESULT_OK &&
      plainroot_ui_rich_text_set_plain_text_v1(text, source, std::strlen(source)) ==
          PLAINROOT_UI_RESULT_OK && add(root, text) &&
      plainroot_ui_context_set_root_v1(ui, root) == PLAINROOT_UI_RESULT_OK &&
      layout(ui, 0, 0, 220, 80), "only rich text accepts content direction")) return false;

  const auto rect = bounds(text);
  const auto select_from_edge = [&](float x, float y, uint32_t key, const char* expected) {
    auto down = event(PLAINROOT_UI_EVENT_POINTER_DOWN, x, y);
    auto up = event(PLAINROOT_UI_EVENT_POINTER_UP, x, y);
    auto move = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, key);
    move.modifiers = PLAINROOT_UI_MODIFIER_SHIFT;
    char selection[16]{};
    size_t length = 0;
    return plainroot_ui_context_handle_event_v1(ui, &down) == PLAINROOT_UI_RESULT_OK &&
        plainroot_ui_context_handle_event_v1(ui, &up) == PLAINROOT_UI_RESULT_OK &&
        plainroot_ui_context_handle_event_v1(ui, &move) == PLAINROOT_UI_RESULT_OK &&
        plainroot_ui_rich_text_get_selection_v1(text, selection, sizeof(selection), &length) ==
            PLAINROOT_UI_RESULT_OK && std::string_view(selection, length) == expected;
  };
  return require(select_from_edge(rect.x + 1, rect.y + rect.height * 0.25F,
                                  PLAINROOT_UI_KEY_RIGHT, "F"),
                 "selects rightward at the left edge of the Latin paragraph") &&
      require(select_from_edge(rect.x + rect.width - 1, rect.y + rect.height * 0.75F,
                               PLAINROOT_UI_KEY_LEFT, expected_rtl),
              "selects leftward at the right edge of the next RTL paragraph");
}

bool test_inline_content(uint32_t direction) {
  Context context(direction);
  auto* ui = context.get();
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* text = plainroot_ui_rich_text_create_v1(ui, 0, 0);
  const auto span = [](const char* value) {
    return plainroot_ui_rich_text_span_v2{sizeof(plainroot_ui_rich_text_span_v2),
        {sizeof(plainroot_ui_rich_text_span_v1), value, static_cast<uint32_t>(std::strlen(value)),
         PLAINROOT_UI_COLOR_TEXT_PRIMARY, 0, nullptr, 0, nullptr, nullptr}, 0, 0, 0, 0};
  };
  const bool rtl = direction == PLAINROOT_UI_TEXT_RTL;
  const char* prefix = rtl ? "אב" : "AB";
  const char* suffix = rtl ? "גד" : "CD";
  auto image = span("Alternative text");
  image.image_id = 42;
  image.image_width = 100;
  image.image_height = 50;
  const std::array runs{span(prefix), image, span(suffix)};
  if (!require(plainroot_ui_rich_text_append_spans_v2(text, runs.data(), runs.size()) ==
                  PLAINROOT_UI_RESULT_OK && add(root, text) &&
               plainroot_ui_context_set_root_v1(ui, root) == PLAINROOT_UI_RESULT_OK,
               "attaches an inline image between two spans"))
    return false;
  auto emit = [&](float width, float expected_image_width) {
    if (!layout(ui, 0, 0, width, 200)) return false;
    auto* commands = plainroot_render_command_list_v2_create();
    if (commands == nullptr) return false;
    const auto status = plainroot_ui_context_emit_v1(ui, commands);
    std::vector<float> text_x;
    float image_x = -1;
    const size_t count = plainroot_render_command_list_v2_count(commands);
    for (size_t index = 0; index < count; ++index) {
      plainroot_render_command_v2 command{};
      command.struct_size = sizeof(command);
      if (!plainroot_render_command_list_v2_get(commands, index, &command)) continue;
      if (command.base.type == PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT)
        text_x.push_back(command.base.x);
      if (command.base.type == PLAINROOT_RENDER_COMMAND_IMAGE && command.image_id == 42 &&
          std::abs(command.base.width - expected_image_width) < 0.01F &&
          std::abs(command.base.height - expected_image_width * 0.5F) < 0.01F)
        image_x = command.base.x;
    }
    plainroot_render_command_list_v2_destroy(commands);
    if (status != PLAINROOT_UI_RESULT_OK || image_x < 0 || text_x.size() != 2) return false;
    return width < 100 || (text_x[0] < image_x && text_x[1] > image_x);
  };
  return require(emit(220, 100), "image appears inline in visual text order") &&
         require(emit(56, 56), "image wraps and fits a narrow paragraph");
}

bool test_link_group() {
  Context context;
  auto* ui = context.get();
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* text = plainroot_ui_rich_text_create_v1(ui, 0, 0);
  std::vector<std::string> activations;
  auto link = [&](const char* label, const char* uri, uint32_t group, uint32_t style) {
    return plainroot_ui_rich_text_span_v2{sizeof(plainroot_ui_rich_text_span_v2),
        {sizeof(plainroot_ui_rich_text_span_v1), label, static_cast<uint32_t>(std::strlen(label)),
         PLAINROOT_UI_COLOR_TEXT_PRIMARY, style, uri, static_cast<uint32_t>(std::strlen(uri)),
         [](void* data, const char* value, uint32_t length) {
           static_cast<std::vector<std::string>*>(data)->emplace_back(value, length);
         }, &activations}, 0, 0, 0, group};
  };
  const std::array runs{link("One", "https://example.test/1", 1, PLAINROOT_UI_RICH_TEXT_BOLD),
      link(" link ", "https://example.test/1", 1, 0),
      link("Two", "https://example.test/2", 2, 0)};
  if (plainroot_ui_rich_text_append_spans_v2(text, runs.data(), runs.size()) != PLAINROOT_UI_RESULT_OK ||
      !add(root, text) || plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 200, 80))
    return false;
  for (int index = 0; index < 2; ++index) {
    auto down = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_TAB);
    auto up = event(PLAINROOT_UI_EVENT_KEY_UP, 0, 0, PLAINROOT_UI_KEY_TAB);
    auto enter = event(PLAINROOT_UI_EVENT_KEY_DOWN, 0, 0, PLAINROOT_UI_KEY_ENTER);
    if (plainroot_ui_context_handle_event_v1(ui, &down) != PLAINROOT_UI_RESULT_OK ||
        plainroot_ui_context_handle_event_v1(ui, &up) != PLAINROOT_UI_RESULT_OK ||
        plainroot_ui_context_handle_event_v1(ui, &enter) != PLAINROOT_UI_RESULT_OK)
      return false;
  }
  const std::vector<std::string> expected{"https://example.test/1", "https://example.test/2"};
  if (!require(activations == expected, "styled parts of one hyperlink have one tab stop"))
    return false;
  if (plainroot_ui_widget_set_input_callbacks_v1(text,
          [](void*, plainroot_ui_widget*, const plainroot_ui_event_v1*, uint8_t*) {
            return PLAINROOT_UI_RESULT_OK;
          }, nullptr, nullptr, nullptr) != PLAINROOT_UI_RESULT_OK)
    return false;
  const auto rect = bounds(text);
  auto down = event(PLAINROOT_UI_EVENT_POINTER_DOWN, rect.x + 4, rect.y + rect.height / 2);
  auto up = down;
  up.type = PLAINROOT_UI_EVENT_POINTER_UP;
  return plainroot_ui_context_handle_event_v1(ui, &down) == PLAINROOT_UI_RESULT_OK &&
         plainroot_ui_context_handle_event_v1(ui, &up) == PLAINROOT_UI_RESULT_OK &&
         require(activations.size() == 3 && activations.back() == expected.front(),
                 "a passive pointer observer preserves the built-in link click");
}

bool test_emphasis_after_widgets() {
  Context context;
  auto* ui = context.get();
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* text = plainroot_ui_rich_text_create_v1(ui, 0, 0);
  constexpr auto style = PLAINROOT_UI_RICH_TEXT_ITALIC;
  if (!add(root, text) ||
      plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_rich_text_append_v1(text, "Italic", 6, PLAINROOT_UI_COLOR_TEXT_PRIMARY,
          style, nullptr, 0, nullptr, nullptr) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 400, 200))
    return false;
  const auto rendered_text = [&](plainroot_render_command_list_v2* commands)
      -> const plainroot_render_text_layout* {
    if (plainroot_ui_context_emit_v1(ui, commands) != PLAINROOT_UI_RESULT_OK)
      return nullptr;
    for (size_t index = 0; index < plainroot_render_command_list_v2_count(commands); ++index) {
      plainroot_render_command_v2 command{};
      command.struct_size = sizeof(command);
      if (plainroot_render_command_list_v2_get(commands, index, &command) &&
          command.base.type == PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT)
        return command.layout;
    }
    return nullptr;
  };
  using Commands = std::unique_ptr<plainroot_render_command_list_v2,
                                  decltype(&plainroot_render_command_list_v2_destroy)>;
  Commands before(plainroot_render_command_list_v2_create(), plainroot_render_command_list_v2_destroy);
  const auto* original = rendered_text(before.get());
  const auto font = load_font();
  const plainroot_ui_font_face_v1 face{sizeof(face), font.data(), font.size(), 0, nullptr, 0};
  if (!require(original && !font.empty() &&
                   plainroot_ui_context_set_rich_text_faces_v1(ui, style, &face, 1) == PLAINROOT_UI_RESULT_OK,
               "installs an unused emphasis style after widgets exist") ||
      !layout(ui, 0, 0, 400, 200))
    return false;
  Commands after(plainroot_render_command_list_v2_create(), plainroot_render_command_list_v2_destroy);
  const auto* reshaped = rendered_text(after.get());
  return require(reshaped && reshaped != original &&
                     plainroot_ui_context_set_rich_text_faces_v1(ui, style, &face, 1) ==
                         PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
                 "reshapes cached text and protects active style contexts");
}

bool test_plain_text_replacement() {
  Context context(PLAINROOT_UI_TEXT_RTL, "ar-EG");
  auto* ui = context.get();
  auto* root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 0);
  auto* text = plainroot_ui_rich_text_create_v1(ui, 0, 0);
  if (!add(root, text) || plainroot_ui_context_set_root_v1(ui, root) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_rich_text_set_plain_text_v1(text, "CPU", 3) != PLAINROOT_UI_RESULT_OK ||
      !layout(ui, 0, 0, 150, 200)) return false;
  const float one_line = bounds(text).height;
  constexpr std::string_view message = "اختر نقطة في الرسم للاطلاع على قياس المعالج الحالي CPU";
  if (!require(plainroot_ui_rich_text_set_plain_text_v1(text, message.data(), message.size()) ==
                   PLAINROOT_UI_RESULT_OK && layout(ui, 0, 0, 150, 200) &&
                   bounds(text).height > one_line && bounds(text).width <= 150,
               "replaces a paragraph with wrapped RTL and Latin text")) return false;
  const float wrapped = bounds(text).height;
  return require(plainroot_ui_rich_text_set_plain_text_v1(text, nullptr, 1) ==
                     PLAINROOT_UI_RESULT_INVALID_ARGUMENT && layout(ui, 0, 0, 150, 200) &&
                     bounds(text).height == wrapped &&
                     plainroot_ui_rich_text_set_plain_text_v1(text, "CPU", 3) == PLAINROOT_UI_RESULT_OK &&
                     layout(ui, 0, 0, 150, 200) && bounds(text).height == one_line,
                 "keeps the old content on error and reflows on later replacement");
}

}  // namespace

int main() {
  const bool arabic =
      test_rtl_text("ar-EG", "ابج", "ا");
  const bool hebrew =
      test_rtl_text("he-IL", "אבג", "א");
  return arabic && hebrew && test_content_direction("ar-EG", "First.\r\nابج.", "ا") &&
      test_content_direction("he-IL", "First.\r\nאבג.", "א") &&
      test_inline_content(PLAINROOT_UI_TEXT_LTR) &&
      test_inline_content(PLAINROOT_UI_TEXT_RTL) && test_link_group() &&
      test_emphasis_after_widgets() && test_code_selection() &&
      test_plain_text_replacement() ? 0 : 1;
}
