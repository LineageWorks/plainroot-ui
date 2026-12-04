#include "test_support.hpp"

#include <plainroot/render/text.h>

using namespace ui_test;

namespace {

void unused_action(void*, plainroot_ui_widget*) {}

bool read_button_text(plainroot_ui_context* context,
                      plainroot_render_command_list_v2* commands,
                      float* x, float* width, plainroot_ui_rect_v1* clip = nullptr,
                      unsigned text_index = 0) {
  if (!require(commands != nullptr && x != nullptr && width != nullptr,
               "has render output storage"))
    return false;
  plainroot_render_command_list_v2_clear(commands);
  if (!require(plainroot_ui_context_emit_v1(context, commands) ==
                   PLAINROOT_UI_RESULT_OK,
               "emits button text"))
    return false;
  for (size_t index = 0;
       index < plainroot_render_command_list_v2_count(commands); ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, index, &command) != 1 ||
        command.base.type != PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT ||
        command.layout == nullptr)
      continue;
    if (text_index > 0) {
      --text_index;
      continue;
    }
    plainroot_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    if (!require(plainroot_render_text_layout_metrics_v1(command.layout,
                                                        &metrics) != 0,
                 "reads button text metrics"))
      return false;
    *x = command.base.x;
    *width = metrics.advance_x;
    if (clip != nullptr) {
      *clip = {sizeof(*clip), command.base.clip_x, command.base.clip_y,
               command.base.clip_width, command.base.clip_height};
    }
    return true;
  }
  require(false, "finds emitted button text layout");
  return false;
}

bool check_direction(uint32_t direction) {
  Context context(direction);
  if (!require(static_cast<bool>(context), "creates text-alignment context"))
    return false;
  auto* ui = context.get();
  auto* button = plainroot_ui_button_create_v1(
      ui, "File row", 8, 1.0F, nullptr, nullptr);
  auto* root = plainroot_ui_box_create_v1(
      ui, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 0.0F);
  auto* label = plainroot_ui_label_create_v1(
      ui, "Label", 5, PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0.0F);
  auto* split_button = plainroot_ui_split_button_create_v1(
      ui, "Split", 5, 0.0F, nullptr, unused_action, nullptr);
  auto* commands = plainroot_render_command_list_v2_create();
  if (!require(button != nullptr && root != nullptr && label != nullptr &&
                   split_button != nullptr && commands != nullptr,
               "creates test controls") ||
      !add(root, button) ||
      !require(plainroot_ui_context_set_root_v1(ui, root) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets button container as the root") ||
      !layout(ui, 0.0F, 0.0F, 320.0F, 64.0F)) {
    plainroot_render_command_list_v2_destroy(commands);
    return false;
  }

  const auto rect = bounds(button);
  float center_x = 0.0F;
  float text_width = 0.0F;
  bool ok = read_button_text(ui, commands, &center_x, &text_width) &&
      require(near(center_x,
                   rect.x + (rect.width - text_width) * 0.5F),
              "button text remains centered by default");
  const bool rtl = direction == PLAINROOT_UI_TEXT_RTL;
  const uint32_t start_alignment = PLAINROOT_UI_ALIGN_START;
  const uint32_t end_alignment = PLAINROOT_UI_ALIGN_END;
  ok = ok && require(plainroot_ui_button_set_text_alignment_v1(
                          button, PLAINROOT_UI_ALIGN_STRETCH) ==
                          PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
                      "rejects stretch alignment for button text");
  ok = ok && require(plainroot_ui_button_set_text_alignment_v1(
                          label, start_alignment) ==
                          PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
                      "rejects alignment changes for non-button widgets");
  ok = ok && require(plainroot_ui_button_set_text_alignment_v1(
                          split_button, start_alignment) ==
                          PLAINROOT_UI_RESULT_OK,
                      "supports alignment on split buttons");

  ok = ok && require(plainroot_ui_button_set_text_alignment_v1(
                         button, start_alignment) == PLAINROOT_UI_RESULT_OK,
                     "sets START alignment") &&
      layout(ui, 0.0F, 0.0F, 320.0F, 64.0F);
  float start_x = 0.0F;
  float start_width = 0.0F;
  const bool read_start = read_button_text(ui, commands, &start_x,
                                           &start_width);
  ok = ok && read_start &&
      require(rtl ? start_x > center_x : start_x < center_x,
              "START aligns to the logical leading edge");

  ok = ok && require(plainroot_ui_button_set_text_alignment_v1(
                         button, end_alignment) == PLAINROOT_UI_RESULT_OK,
                     "sets END alignment") &&
      layout(ui, 0.0F, 0.0F, 320.0F, 64.0F);
  float end_x = 0.0F;
  float end_width = 0.0F;
  ok = ok && read_button_text(ui, commands, &end_x, &end_width) &&
      require(rtl ? end_x < center_x : end_x > center_x,
              "END aligns to the logical trailing edge");

  plainroot_ui_rect_v1 clip{};
  ok = ok && layout(ui, 0, 0, 60, 48) &&
      read_button_text(ui, commands, &end_x, &end_width, &clip);
  const auto narrow = bounds(button);
  ok = ok && require(clip.width > 0 && clip.width < end_width &&
                     clip.x >= narrow.x && clip.x + clip.width <= narrow.x + narrow.width &&
                     clip.y >= narrow.y && clip.y + clip.height <= narrow.y + narrow.height,
                     "an oversized button label is clipped inside the button");

  float icon_x = 0.0F, icon_width = 0.0F;
  float label_x = 0.0F, label_width = 0.0F;
  ok = ok && require(plainroot_ui_button_set_leading_icon_v1(
                         button, PLAINROOT_UI_ICON_FOLDER_OPEN) ==
                         PLAINROOT_UI_RESULT_OK,
                     "sets a decorative leading icon") &&
      require(plainroot_ui_button_set_text_alignment_v1(button, start_alignment) ==
                    PLAINROOT_UI_RESULT_OK, "aligns the icon and label to START") &&
      layout(ui, 0.0F, 0.0F, 320.0F, 64.0F) &&
      read_button_text(ui, commands, &icon_x, &icon_width) &&
      read_button_text(ui, commands, &label_x, &label_width, nullptr, 1) &&
      require(rtl ? icon_x > label_x + label_width : icon_x + icon_width < label_x,
              "icon leads the label with a gap in both reading directions") &&
      require(plainroot_ui_button_set_leading_icon_v1(button, 0) ==
                    PLAINROOT_UI_RESULT_OK, "clears the leading icon") &&
      layout(ui, 0.0F, 0.0F, 320.0F, 64.0F) &&
      read_button_text(ui, commands, &label_x, &label_width) &&
      require(near(label_x, start_x), "restores the label-only position");

  plainroot_render_command_list_v2_destroy(commands);
  return ok;
}

}  // namespace

int main() {
  if (!check_direction(PLAINROOT_UI_TEXT_LTR)) return 1;
  if (!check_direction(PLAINROOT_UI_TEXT_RTL)) return 1;
  return 0;
}
