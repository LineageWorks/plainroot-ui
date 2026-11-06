#include "widgets_internal.hpp"

#include <algorithm>
#include <memory>

namespace {

plainroot_ui_rect_v1 intersect(const plainroot_ui_rect_v1& left,
                               const plainroot_ui_rect_v1& right) {
  const float x = std::max(left.x, right.x);
  const float y = std::max(left.y, right.y);
  return {sizeof(plainroot_ui_rect_v1), x, y,
          std::max(0.0F, std::min(left.x + left.width,
                                 right.x + right.width) - x),
          std::max(0.0F, std::min(left.y + left.height,
                                 right.y + right.height) - y)};
}

} // namespace

namespace plainroot::ui::widgets {

bool emit_custom_widget_internal(plainroot_ui_context* context,
                                 plainroot_ui_widget* widget,
                                 plainroot_render_command_list_v2* commands) {
  if (widget->render_callback == nullptr) return true;
  auto clip = widget->bounds;
  if (context->has_active_clip)
    clip = intersect(clip, context->active_clip);
  if (clip.width <= 0.0F || clip.height <= 0.0F) return true;

  // Use the public command-list ownership contract: get() borrows payloads,
  // emit() copies arrays/strings and retains text layouts before this list dies.
  using CommandList = std::unique_ptr<plainroot_render_command_list_v2,
      decltype(&plainroot_render_command_list_v2_destroy)>;
  CommandList local{plainroot_render_command_list_v2_create(),
                    plainroot_render_command_list_v2_destroy};
  if (local == nullptr ||
      widget->render_callback(widget->callback_data, &widget->bounds,
                               &context->theme, local.get()) == 0)
    return false;
  const size_t count = plainroot_render_command_list_v2_count(local.get());
  for (size_t index = 0; index < count; ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (!plainroot_render_command_list_v2_get(local.get(), index, &command))
      return false;
    // A target clear changes global renderer state and cannot be widget-clipped.
    // Custom drawing must use a rectangle for its local background.
    if (command.base.type == PLAINROOT_RENDER_COMMAND_CLEAR_COLOR) return false;
    // Transform markers carry scope state, not pixels, and their render
    // contract requires all geometry/clip fields to remain zero. The widget
    // clip belongs on drawable commands inside the scope.
    const bool transform_scope =
        command.base.type == PLAINROOT_RENDER_COMMAND_PUSH_TRANSFORM ||
        command.base.type == PLAINROOT_RENDER_COMMAND_POP_TRANSFORM;
    if (!transform_scope) {
      auto command_clip = clip;
      if (command.base.has_clip != 0) {
        const plainroot_ui_rect_v1 supplied{
            sizeof(supplied), command.base.clip_x, command.base.clip_y,
            command.base.clip_width, command.base.clip_height};
        command_clip = intersect(command_clip, supplied);
      }
      // Render validators reject empty clips. Omit an invisible command instead.
      if (command_clip.width <= 0.0F || command_clip.height <= 0.0F) continue;
      command.base.has_clip = 1;
      command.base.clip_x = command_clip.x;
      command.base.clip_y = command_clip.y;
      command.base.clip_width = command_clip.width;
      command.base.clip_height = command_clip.height;
    }
    if (!plainroot_render_command_list_v2_emit(commands, &command)) return false;
  }
  return true;
}

} // namespace plainroot::ui::widgets
