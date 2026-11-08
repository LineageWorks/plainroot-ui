#include "test_support.hpp"

#include <plainroot/ui/motion.h>
#include <plainroot/ui/style.h>

#include <string_view>

using namespace ui_test;

namespace {

bool set_stylesheet(plainroot_ui_context* context, std::string_view css) {
  return require(plainroot_ui_context_set_stylesheet_v1(
                     context, css.data(), css.size()) == PLAINROOT_UI_RESULT_OK,
                 "sets the supported stylesheet");
}

float label_height(plainroot_ui_context* context, plainroot_ui_widget* label,
                   float width) {
  if (!layout(context, 0.0F, 0.0F, width, 240.0F)) return -1.0F;
  return bounds(label).height;
}

float first_clipped_layer_opacity(plainroot_ui_context* context) {
  auto* commands = plainroot_render_command_list_v2_create();
  if (commands == nullptr) return -1.0F;
  const auto emit_result = plainroot_ui_context_emit_v1(context, commands);
  const bool emitted = emit_result == PLAINROOT_UI_RESULT_OK;
  if (!emitted)
    std::cerr << "UI emit result while checking opacity: "
              << static_cast<int>(emit_result) << '\n';
  float opacity = -1.0F;
  for (size_t index = 0;
       emitted && index < plainroot_render_command_list_v2_count(commands);
       ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (plainroot_render_command_list_v2_get(commands, index, &command) != 1)
      continue;
    if (command.base.type == PLAINROOT_RENDER_COMMAND_PUSH_LAYER &&
        command.base.has_clip != 0U) {
      opacity = command.base.color[3];
      break;
    }
  }
  plainroot_render_command_list_v2_destroy(commands);
  return opacity;
}

bool setup_label(plainroot_ui_context* context, plainroot_ui_widget** root_out,
                 plainroot_ui_widget** label_out) {
  auto* root = plainroot_ui_box_create_v1(
      context, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
  constexpr char text[] = "Adaptive typography";
  auto* label = plainroot_ui_label_create_v1(
      context, text, sizeof(text) - 1U,
      PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0.0F);
  constexpr char style_class[] = "adaptive-heading";
  if (!require(root != nullptr && label != nullptr,
               "creates typography example widgets") ||
      !require(plainroot_ui_widget_set_style_classes_v1(
                   label, style_class, sizeof(style_class) - 1U) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets the typography label class") ||
      !add(root, label) ||
      !require(plainroot_ui_context_set_root_v1(context, root) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets typography example root"))
    return false;
  *root_out = root;
  *label_out = label;
  return true;
}

bool setup_hover_label(plainroot_ui_context* context,
                       plainroot_ui_widget** label_out) {
  auto* root = plainroot_ui_box_create_v1(
      context, PLAINROOT_UI_AXIS_VERTICAL, 0.0F, 1.0F);
  constexpr char text[] = "Fade opacity";
  auto* label = plainroot_ui_label_create_v1(
      context, text, sizeof(text) - 1U,
      PLAINROOT_UI_COLOR_ON_SURFACE_V3, 0.0F);
  constexpr char style_class[] = "fade-on-hover";
  if (!require(root != nullptr && label != nullptr,
               "creates hover transition widgets") ||
      !require(plainroot_ui_widget_set_style_classes_v1(
                   label, style_class, sizeof(style_class) - 1U) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets hover transition class") ||
      !add(root, label) ||
      !require(plainroot_ui_context_set_root_v1(context, root) ==
                   PLAINROOT_UI_RESULT_OK,
               "sets hover transition root"))
    return false;
  *label_out = label;
  return true;
}

}  // namespace

int main() {
  Context typography_context;
  if (!typography_context) return 1;
  plainroot_ui_widget* typography_root = nullptr;
  plainroot_ui_widget* heading = nullptr;
  if (!setup_label(typography_context.get(), &typography_root, &heading))
    return 1;

  constexpr std::string_view typography_css = R"CSS(
@media (width < 600px) {
  label.adaptive-heading { font-role: var(--plainroot-type-title-large); }
}
@media (width >= 600px) {
  label.adaptive-heading { font-role: var(--plainroot-type-body-small); }
}
)CSS";
  if (!set_stylesheet(typography_context.get(), typography_css)) return 1;
  const float phone_height =
      label_height(typography_context.get(), heading, 390.0F);
  const float tablet_height =
      label_height(typography_context.get(), heading, 768.0F);
  if (!require(phone_height > 0.0F && tablet_height > 0.0F &&
                   phone_height > tablet_height,
               "semantic typography roles update label shaping across media breakpoints"))
    return 1;

  constexpr std::string_view invalid_typography =
      "label.adaptive-heading:hover { font-role: var(--plainroot-type-title-large); }";
  if (!require(plainroot_ui_context_set_stylesheet_v1(
                   typography_context.get(), invalid_typography.data(),
                   invalid_typography.size()) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "rejects state-dependent typography that would relayout on hover") ||
      !require(label_height(typography_context.get(), heading, 390.0F) >
                   tablet_height,
               "failed typography replacement preserves the active media rule"))
    return 1;

  constexpr std::string_view fade_css = R"CSS(
label.fade-on-hover {
  opacity: 1;
  transition: opacity var(--plainroot-motion-duration-short) var(--plainroot-motion-easing-standard);
}
label.fade-on-hover:hover { opacity: 0.4; }
)CSS";
  Context motion_context;
  if (!motion_context) return 1;
  plainroot_ui_widget* fade_label = nullptr;
  if (!setup_hover_label(motion_context.get(), &fade_label) ||
      !set_stylesheet(motion_context.get(), fade_css) ||
      !layout(motion_context.get(), 0.0F, 0.0F, 400.0F, 180.0F))
    return 1;
  const auto fade_bounds = bounds(fade_label);
  auto pointer = event(PLAINROOT_UI_EVENT_POINTER_MOVE,
                       fade_bounds.x + fade_bounds.width * 0.5F,
                       fade_bounds.y + fade_bounds.height * 0.5F);
  if (!require(plainroot_ui_context_handle_event_v1(
                   motion_context.get(), &pointer) == PLAINROOT_UI_RESULT_OK,
               "moves pointer over the CSS opacity target") ||
      !layout(motion_context.get(), 0.0F, 0.0F, 400.0F, 180.0F))
    return 1;
  uint32_t redraw = 0;
  uint32_t active = 0;
  if (!require(plainroot_ui_context_advance_animations_v1(
                   motion_context.get(), 0.075F, &redraw, &active) ==
                   PLAINROOT_UI_RESULT_OK &&
                   redraw == 1U && active == 1U,
               "CSS opacity changes enter the existing animation timeline"))
    return 1;
  if (!layout(motion_context.get(), 0.0F, 0.0F, 400.0F, 180.0F)) return 1;
  const float intermediate_opacity =
      first_clipped_layer_opacity(motion_context.get());
  if (!require(intermediate_opacity < 1.0F && intermediate_opacity > 0.4F,
               "renderer receives an intermediate opacity layer during the transition"))
    return 1;
  if (!require(plainroot_ui_context_advance_animations_v1(
                   motion_context.get(), 0.15F, &redraw, &active) ==
                   PLAINROOT_UI_RESULT_OK && active == 0U,
               "CSS opacity transition settles and stops requesting frames") ||
      !layout(motion_context.get(), 0.0F, 0.0F, 400.0F, 180.0F) ||
      !require(near(first_clipped_layer_opacity(motion_context.get()), 0.4F),
               "settled CSS opacity reaches its target"))
    return 1;

  Context reduced_context;
  if (!reduced_context) return 1;
  plainroot_ui_theme_v1 reduced_theme{};
  reduced_theme.struct_size = sizeof(reduced_theme);
  if (!require(plainroot_ui_theme_default_v1(
                   PLAINROOT_UI_THEME_LIGHT, &reduced_theme) ==
                   PLAINROOT_UI_RESULT_OK,
               "loads the default theme for reduced motion"))
    return 1;
  reduced_theme.reduced_motion = 1U;
  if (!require(plainroot_ui_context_set_theme_v1(
                   reduced_context.get(), &reduced_theme) ==
                   PLAINROOT_UI_RESULT_OK,
               "enables reduced motion for CSS transitions"))
    return 1;
  plainroot_ui_widget* reduced_label = nullptr;
  if (!setup_hover_label(reduced_context.get(), &reduced_label) ||
      !set_stylesheet(reduced_context.get(), fade_css) ||
      !layout(reduced_context.get(), 0.0F, 0.0F, 400.0F, 180.0F))
    return 1;
  const auto reduced_bounds = bounds(reduced_label);
  pointer = event(PLAINROOT_UI_EVENT_POINTER_MOVE,
                  reduced_bounds.x + reduced_bounds.width * 0.5F,
                  reduced_bounds.y + reduced_bounds.height * 0.5F);
  if (!require(plainroot_ui_context_handle_event_v1(
                   reduced_context.get(), &pointer) == PLAINROOT_UI_RESULT_OK,
               "moves pointer over a reduced-motion opacity target") ||
      !layout(reduced_context.get(), 0.0F, 0.0F, 400.0F, 180.0F) ||
      !require(near(first_clipped_layer_opacity(reduced_context.get()), 0.4F),
               "reduced motion applies the CSS state immediately") ||
      !require(plainroot_ui_context_advance_animations_v1(
                   reduced_context.get(), 0.075F, &redraw, &active) ==
                   PLAINROOT_UI_RESULT_OK && active == 0U,
               "reduced-motion CSS state does not schedule an animation"))
    return 1;

  constexpr std::string_view unsupported_transition =
      "label.fade-on-hover { transition: transform var(--plainroot-motion-duration-short); }";
  if (!require(plainroot_ui_context_set_stylesheet_v1(
                   motion_context.get(), unsupported_transition.data(),
                   unsupported_transition.size()) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
               "rejects unsupported CSS transition properties"))
    return 1;
  return 0;
}
