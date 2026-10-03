#include "widgets_internal.hpp"

#include <algorithm>
#include <cmath>

namespace {

bool emit_rectangle(lattice_render_command_list_v2* commands,
                    const lattice_ui_theme_v1& theme, uint32_t color_role,
                    const lattice_ui_rect_v1& bounds, float radius) {
  lattice_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = LATTICE_RENDER_COMMAND_RECTANGLE;
  std::copy(theme.colors[color_role], theme.colors[color_role] + 4,
            command.base.color);
  command.base.x = bounds.x;
  command.base.y = bounds.y;
  command.base.width = bounds.width;
  command.base.height = bounds.height;
  command.base.corner_radius = radius;
  return lattice_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_scrim(lattice_render_command_list_v2* commands,
                const lattice_ui_rect_v1& bounds) {
  lattice_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = LATTICE_RENDER_COMMAND_RECTANGLE;
  command.base.color[0] = 0.0F;
  command.base.color[1] = 0.0F;
  command.base.color[2] = 0.0F;
  command.base.color[3] = 0.58F;
  command.base.x = bounds.x;
  command.base.y = bounds.y;
  command.base.width = bounds.width;
  command.base.height = bounds.height;
  return lattice_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_text(lattice_ui_context* context, lattice_ui_widget* widget,
               lattice_render_command_list_v2* commands, uint32_t color_role) {
  if (widget->text_layout == nullptr) return true;
  lattice_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = LATTICE_RENDER_COMMAND_TEXT_LAYOUT;
  std::copy(context->theme.colors[color_role],
            context->theme.colors[color_role] + 4, command.base.color);
  const float advance = widget->text_metrics.advance_x;
  command.base.x = widget->bounds.x;
  if (context->text_direction == LATTICE_UI_TEXT_RTL)
    command.base.x += std::max(0.0F, widget->bounds.width - advance);
  const float text_height = widget->text_metrics.ascent +
                            widget->text_metrics.descent;
  command.base.y = widget->bounds.y +
                   (widget->bounds.height - text_height) * 0.5F +
                   widget->text_metrics.ascent;
  command.layout = widget->text_layout;
  return lattice_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_widget(lattice_ui_context* context, lattice_ui_widget* widget,
                 lattice_render_command_list_v2* commands) {
  if (widget->role == LATTICE_UI_WIDGET_BUTTON) {
    if (context->focused == widget) {
      const float outer = context->theme.focus_width;
      if (!emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_FOCUS,
                          widget->bounds, context->theme.control_radius))
        return false;
      lattice_ui_rect_v1 inner = widget->bounds;
      inner.x += outer;
      inner.y += outer;
      inner.width = std::max(0.0F, inner.width - 2.0F * outer);
      inner.height = std::max(0.0F, inner.height - 2.0F * outer);
      if (!emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_ACCENT,
                          inner,
                          std::max(0.0F, context->theme.control_radius - outer)))
        return false;
    } else if (!emit_rectangle(commands, context->theme,
                               LATTICE_UI_COLOR_ACCENT, widget->bounds,
                               context->theme.control_radius)) {
      return false;
    }
    if (!emit_text(context, widget, commands, LATTICE_UI_COLOR_ON_ACCENT))
      return false;
  } else if (widget->role == LATTICE_UI_WIDGET_LABEL) {
    if (!emit_text(context, widget, commands, widget->color_role)) return false;
  }
  for (auto* child : widget->children)
    if (!emit_widget(context, child, commands)) return false;
  return true;
}

}  // namespace

extern "C" lattice_ui_result_v1 lattice_ui_context_emit_v1(
    lattice_ui_context* context, lattice_render_command_list_v2* commands) {
  if (context == nullptr || commands == nullptr || context->root == nullptr)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  if (!context->laid_out) return LATTICE_UI_RESULT_INSUFFICIENT_SPACE;
  try {
    if (!emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_CANVAS,
                        context->root->bounds, 0.0F) ||
        !emit_widget(context, context->root, commands))
      return LATTICE_UI_RESULT_RENDER_ERROR;
    if (context->modal_root != nullptr &&
        (!emit_scrim(commands, context->root->bounds) ||
         !emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_SURFACE,
                         context->modal_panel_bounds,
                         context->theme.control_radius) ||
         !emit_widget(context, context->modal_root, commands)))
      return LATTICE_UI_RESULT_RENDER_ERROR;
    return LATTICE_UI_RESULT_OK;
  } catch (...) {
    return LATTICE_UI_RESULT_INTERNAL_ERROR;
  }
}
