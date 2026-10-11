#include <plainroot/ui/ui.h>

#include "geometry.hpp"

#include <algorithm>
#include <cmath>

extern "C" {

plainroot_ui_result_v1 plainroot_ui_emit_surface_v1(
    const plainroot_ui_theme_v1* theme, uint32_t color_role,
    const plainroot_ui_rect_v1* bounds, float corner_radius,
    plainroot_render_command_list* commands) {
  if (plainroot_ui_theme_validate_v1(theme) != PLAINROOT_UI_RESULT_OK ||
      color_role >= PLAINROOT_UI_COLOR_ROLE_COUNT ||
      !plainroot::ui::internal::valid_rect(bounds) ||
      !std::isfinite(corner_radius) || corner_radius < 0.0F ||
      commands == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  plainroot_render_command_v1 command{};
  command.struct_size = sizeof(command);
  command.type = PLAINROOT_RENDER_COMMAND_RECTANGLE;
  std::copy(theme->colors[color_role], theme->colors[color_role] + 4,
            command.color);
  command.x = bounds->x;
  command.y = bounds->y;
  command.width = bounds->width;
  command.height = bounds->height;
  command.corner_radius = corner_radius;
  return plainroot_render_command_list_emit(commands, &command) != 0
             ? PLAINROOT_UI_RESULT_OK
             : PLAINROOT_UI_RESULT_RENDER_ERROR;
}

}  // extern "C"
