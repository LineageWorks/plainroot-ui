#include "widget_text_area_internal.hpp"
#include "widget_text_field_internal.hpp"
#include "widget_tree_view_internal.hpp"
#include "widgets_internal.hpp"
#include "material_metrics.hpp"

#include <plainroot/render/commands.hpp>

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <vector>

namespace {

class CommandClip final {
 public:
  CommandClip(plainroot_ui_context* context, plainroot_ui_rect_v1 clip)
      : context_(context), active_(context->has_active_clip), previous_(context->active_clip) {
    if (active_) {
      const float right = std::min(clip.x + clip.width, previous_.x + previous_.width);
      const float bottom = std::min(clip.y + clip.height, previous_.y + previous_.height);
      clip.x = std::max(clip.x, previous_.x);
      clip.y = std::max(clip.y, previous_.y);
      clip.width = std::max(0.0F, right - clip.x);
      clip.height = std::max(0.0F, bottom - clip.y);
    }
    context_->active_clip = clip;
    context_->has_active_clip = true;
  }
  ~CommandClip() {
    context_->active_clip = previous_;
    context_->has_active_clip = active_;
  }
 private:
  plainroot_ui_context* context_;
  bool active_;
  plainroot_ui_rect_v1 previous_;
};

float widget_corner_radius(const plainroot_ui_widget* widget) {
  if (widget == nullptr || widget->owner == nullptr) return 0.0F;
  if (widget->corner_radius_override >= 0.0F)
    return widget->corner_radius_override;
  const auto style = plainroot::ui::widgets::resolve_style_internal(widget);
  if ((style.property_mask & PLAINROOT_UI_STYLE_CORNER_RADIUS) != 0)
    return style.corner_radius;
  if (widget->role == PLAINROOT_UI_WIDGET_BUTTON ||
      widget->role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON)
    return std::min(20.0F, widget->bounds.height * 0.5F);
  if (widget->role == PLAINROOT_UI_WIDGET_CARD) return 12.0F;
  return widget->owner->theme.control_radius;
}

float interaction_state_opacity(const plainroot_ui_widget* widget,
                                float fallback) {
  if (widget == nullptr || !widget->interaction_state_initialized)
    return fallback;
  return std::clamp(widget->interaction_state_motion.value, 0.0F, 0.10F);
}

void apply_active_clip(const plainroot_ui_context* context,
                       plainroot_render_command_v2& command) {
  if (!context->has_active_clip) return;
  command.base.has_clip = 1;
  command.base.clip_x = context->active_clip.x;
  command.base.clip_y = context->active_clip.y;
  command.base.clip_width = context->active_clip.width;
  command.base.clip_height = context->active_clip.height;
}

bool active_clip_is_empty(const plainroot_ui_context* context) {
  return context != nullptr && context->has_active_clip &&
         (!(context->active_clip.width > 0.0F) ||
          !(context->active_clip.height > 0.0F));
}

bool emit_rectangle_rgba(plainroot_ui_context* context,
                         plainroot_render_command_list_v2* commands,
                         const float color[4],
                         const plainroot_ui_rect_v1& bounds, float radius) {
  if (active_clip_is_empty(context)) return true;
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_RECTANGLE;
  std::copy(color, color + 4, command.base.color);
  command.base.x = bounds.x;
  command.base.y = bounds.y;
  command.base.width = bounds.width;
  command.base.height = bounds.height;
  command.base.corner_radius = radius;
  apply_active_clip(context, command);
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_rectangle(plainroot_ui_context* context,
                    plainroot_render_command_list_v2* commands,
                    uint32_t color_role, const plainroot_ui_rect_v1& bounds,
                    float radius) {
  return emit_rectangle_rgba(context, commands,
                             context->semantic_colors[color_role].data(),
                             bounds, radius);
}

bool emit_layer_scope(plainroot_render_command_list_v2* commands,
                      uint32_t type, float x, float y, float opacity,
                      const plainroot_ui_rect_v1* clip) {
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = type;
  command.base.x = x;
  command.base.y = y;
  command.base.color[3] = opacity;
  if (clip != nullptr) {
    command.base.has_clip = 1;
    command.base.clip_x = clip->x;
    command.base.clip_y = clip->y;
    command.base.clip_width = clip->width;
    command.base.clip_height = clip->height;
  }
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_menu_chevron(plainroot_ui_context* context,
                       plainroot_render_command_list_v2* commands,
                       const plainroot_ui_widget* item, bool rtl) {
  if (active_clip_is_empty(context)) return true;
  const float center_x = rtl ? item->bounds.x + 12.0F
      : item->bounds.x + item->bounds.width - 12.0F;
  const float center_y = item->bounds.y + item->bounds.height * 0.5F;
  const float direction = rtl ? -1.0F : 1.0F;
  const std::array<plainroot::render::Point, 3> points{{
      {center_x - direction * 2.5F, center_y - 4.0F},
      {center_x + direction * 2.5F, center_y},
      {center_x - direction * 2.5F, center_y + 4.0F}}};
  plainroot_render_command_v1 common{};
  common.struct_size = sizeof(common);
  std::copy(context->semantic_colors[PLAINROOT_UI_COLOR_ON_SURFACE_V3].begin(),
            context->semantic_colors[PLAINROOT_UI_COLOR_ON_SURFACE_V3].end(),
            common.color);
  common.x = center_x - 3.0F;
  common.y = center_y - 4.5F;
  common.width = 6.0F;
  common.height = 9.0F;
  if (context->has_active_clip) {
    common.has_clip = 1;
    common.clip_x = context->active_clip.x;
    common.clip_y = context->active_clip.y;
    common.clip_width = context->active_clip.width;
    common.clip_height = context->active_clip.height;
  }
  std::vector<double> packed_points;
  plainroot_render_command_v2 command{};
  if (!plainroot::render::make_convex_polygon(
          common, points, &command, packed_points))
    return false;
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_menu_checkmark(plainroot_ui_context* context,
                         plainroot_render_command_list_v2* commands,
                         float x, float y, bool enabled) {
  if (active_clip_is_empty(context)) return true;
  plainroot_render_command_v1 common{};
  common.struct_size = sizeof(common);
  common.x = x - 6.0F;
  common.y = y - 5.0F;
  common.width = 12.0F;
  common.height = 10.0F;
  auto color = context->semantic_colors[PLAINROOT_UI_COLOR_ON_SURFACE_V3];
  if (!enabled) color[3] *= 0.38F;
  const std::array<plainroot::render::PolylinePoint, 3> points{
      {{1.0F, 5.0F, color}, {4.5F, 8.5F, color}, {11.0F, 1.5F, color}}};
  plainroot_render_command_v2 command{};
  std::vector<double> packed_points;
  if (!plainroot::render::make_polyline(common, 2.0F, points, &command, packed_points))
    return false;
  apply_active_clip(context, command);
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_style_border(plainroot_ui_context* context,
                       plainroot_render_command_list_v2* commands,
                       const plainroot_ui_widget* widget,
                       const plainroot_ui_style_declarations_v2& style) {
  constexpr uint32_t required = PLAINROOT_UI_STYLE_BORDER_COLOR_ROLE_V2 |
                                PLAINROOT_UI_STYLE_BORDER_WIDTH_V2;
  if ((style.property_mask & required) != required || style.border_width <= 0.0F)
    return true;
  const auto& bounds = widget->bounds;
  const float width = std::min(style.border_width,
      std::min(bounds.width, bounds.height) * 0.5F);
  const float radius = std::min(widget_corner_radius(widget),
                                std::min(bounds.width, bounds.height) * 0.5F);
  const plainroot_ui_rect_v1 edges[] = {
      {sizeof(plainroot_ui_rect_v1), bounds.x, bounds.y, bounds.width, width},
      {sizeof(plainroot_ui_rect_v1), bounds.x, bounds.y + bounds.height - width,
       bounds.width, width},
      {sizeof(plainroot_ui_rect_v1), bounds.x, bounds.y + width, width,
       std::max(0.0F, bounds.height - 2.0F * width)},
      {sizeof(plainroot_ui_rect_v1), bounds.x + bounds.width - width,
       bounds.y + width, width,
       std::max(0.0F, bounds.height - 2.0F * width)},
  };
  for (size_t index = 0; index < std::size(edges); ++index) {
    const float edge_radius = index < 2
        ? std::min(radius, width * 0.5F) : 0.0F;
    if (!emit_rectangle(context, commands, style.border_color_role,
                        edges[index], edge_radius))
      return false;
  }
  return true;
}

enum class ElevationLevel { level1, level2, level3 };

bool emit_card_shadow(plainroot_ui_context* context,
                      plainroot_render_command_list_v2* commands,
                      const plainroot_ui_rect_v1& bounds, float radius,
                      ElevationLevel level = ElevationLevel::level1) {
  const float offsets[3] = {1.0F, 2.0F, 4.0F};
  const float opacities[3] = {0.10F, 0.07F, 0.035F};
  const float level_scale = level == ElevationLevel::level3 ? 1.5F
      : level == ElevationLevel::level2 ? 1.2F : 1.0F;
  for (size_t index = 0; index < std::size(offsets); ++index) {
    float shadow[4];
    std::copy(context->semantic_colors[PLAINROOT_UI_COLOR_SHADOW_V3].begin(),
              context->semantic_colors[PLAINROOT_UI_COLOR_SHADOW_V3].end(),
              shadow);
    shadow[3] *= opacities[index] * level_scale;
    auto shadow_bounds = bounds;
    shadow_bounds.y += offsets[index] * level_scale;
    shadow_bounds.x -= offsets[index] * 0.15F * level_scale;
    shadow_bounds.width += offsets[index] * 0.30F * level_scale;
    if (!emit_rectangle_rgba(context, commands, shadow, shadow_bounds, radius))
      return false;
  }
  return true;
}

bool emit_dark_elevation_tint(plainroot_ui_context* context,
                              plainroot_render_command_list_v2* commands,
                              const plainroot_ui_rect_v1& bounds,
                              float radius) {
  const auto& surface =
      context->semantic_colors[PLAINROOT_UI_COLOR_SURFACE_V3];
  const float surface_brightness =
      (surface[0] + surface[1] + surface[2]) / 3.0F;
  if (surface_brightness >= 0.5F) return true;

  // M3 uses a subtle primary surface tint to communicate elevation in dark
  // themes. Keep the base surfaceContainerLow role and add the 1 dp tint over
  // it; light themes continue to communicate this elevation with a shadow.
  auto tint = context->semantic_colors[PLAINROOT_UI_COLOR_SURFACE_TINT_V3];
  tint[3] = 0.05F;
  return emit_rectangle_rgba(context, commands, tint.data(), bounds, radius);
}

bool emit_card_outline(plainroot_ui_context* context,
                       plainroot_render_command_list_v2* commands,
                       const plainroot_ui_rect_v1& bounds, float radius,
                       uint32_t color_role) {
  const float border = std::min(1.0F,
      std::min(bounds.width, bounds.height) * 0.5F);
  if (border <= 0.0F) return true;
  const plainroot_ui_rect_v1 edges[] = {
      {sizeof(plainroot_ui_rect_v1), bounds.x, bounds.y, bounds.width, border},
      {sizeof(plainroot_ui_rect_v1), bounds.x,
       bounds.y + bounds.height - border, bounds.width, border},
      {sizeof(plainroot_ui_rect_v1), bounds.x, bounds.y + border, border,
       std::max(0.0F, bounds.height - 2.0F * border)},
      {sizeof(plainroot_ui_rect_v1), bounds.x + bounds.width - border,
       bounds.y + border, border,
       std::max(0.0F, bounds.height - 2.0F * border)},
  };
  for (size_t index = 0; index < std::size(edges); ++index) {
    const float edge_radius = index < 2
        ? std::min(radius, border * 0.5F) : 0.0F;
    if (!emit_rectangle(context, commands, color_role, edges[index], edge_radius))
      return false;
  }
  return true;
}

bool emit_rounded_outline_1px_rgba(
    plainroot_ui_context* context,
    plainroot_render_command_list_v2* commands,
    const plainroot_ui_rect_v1& bounds, float radius, const float color[4]);

bool emit_button_outline(plainroot_ui_context* context,
                         plainroot_render_command_list_v2* commands,
                         const plainroot_ui_rect_v1& bounds, float radius) {
  return emit_rounded_outline_1px_rgba(
      context, commands, bounds, radius,
      context->semantic_colors[PLAINROOT_UI_COLOR_OUTLINE_V3].data());
}

bool emit_rounded_outline_1px_rgba(
    plainroot_ui_context* context,
    plainroot_render_command_list_v2* commands,
    const plainroot_ui_rect_v1& bounds, float radius, const float color[4]) {
  const float border = std::min(1.0F,
      std::min(bounds.width, bounds.height) * 0.5F);
  radius = std::min(radius, std::min(bounds.width, bounds.height) * 0.5F);
  if (border <= 0.0F) return true;

  const auto emit_segment = [&](const plainroot_ui_rect_v1& segment) {
    if (!(segment.width > 0.0F) || !(segment.height > 0.0F)) return true;
    return emit_rectangle_rgba(context, commands, color, segment, 0.0F);
  };

  const plainroot_ui_rect_v1 sides[] = {
      {sizeof(plainroot_ui_rect_v1), bounds.x, bounds.y + radius, border,
       std::max(0.0F, bounds.height - 2.0F * radius)},
      {sizeof(plainroot_ui_rect_v1), bounds.x + bounds.width - border,
       bounds.y + radius, border,
       std::max(0.0F, bounds.height - 2.0F * radius)},
  };
  for (const auto& side : sides) {
    if (!emit_segment(side)) return false;
  }

  const float inner_radius = std::max(0.0F, radius - border);
  const int corner_rows = static_cast<int>(std::ceil(radius));
  for (int row = 0; row < corner_rows; ++row) {
    const float sample_y = static_cast<float>(row) + 0.5F;
    if (sample_y >= radius) break;
    const float outer_offset = radius - std::sqrt(std::max(
        0.0F, radius * radius - (radius - sample_y) * (radius - sample_y)));
    const float top = bounds.y + static_cast<float>(row);
    const float bottom = bounds.y + bounds.height -
                         static_cast<float>(row + 1);
    if (sample_y <= border || inner_radius <= 0.0F) {
      const float span = std::max(0.0F, bounds.width - 2.0F * outer_offset);
      const plainroot_ui_rect_v1 top_edge{
          sizeof(plainroot_ui_rect_v1), bounds.x + outer_offset, top, span,
          1.0F};
      const plainroot_ui_rect_v1 bottom_edge{
          sizeof(plainroot_ui_rect_v1), bounds.x + outer_offset, bottom, span,
          1.0F};
      if (!emit_segment(top_edge) || !emit_segment(bottom_edge))
        return false;
      continue;
    }

    const float inner_y = sample_y - border;
    if (inner_y >= inner_radius) continue;
    const float inner_offset = border + inner_radius - std::sqrt(std::max(
        0.0F, inner_radius * inner_radius -
                  (inner_radius - inner_y) * (inner_radius - inner_y)));
    const float thickness = std::max(0.0F, inner_offset - outer_offset);
    const plainroot_ui_rect_v1 top_left{
        sizeof(plainroot_ui_rect_v1), bounds.x + outer_offset, top, thickness,
        1.0F};
    const plainroot_ui_rect_v1 top_right{
        sizeof(plainroot_ui_rect_v1), bounds.x + bounds.width - inner_offset,
        top, thickness, 1.0F};
    const plainroot_ui_rect_v1 bottom_left{
        sizeof(plainroot_ui_rect_v1), bounds.x + outer_offset, bottom,
        thickness, 1.0F};
    const plainroot_ui_rect_v1 bottom_right{
        sizeof(plainroot_ui_rect_v1), bounds.x + bounds.width - inner_offset,
        bottom, thickness, 1.0F};
    if (!emit_segment(top_left) || !emit_segment(top_right) ||
        !emit_segment(bottom_left) || !emit_segment(bottom_right))
      return false;
  }
  return true;
}

bool emit_rounded_outline_rgba(
    plainroot_ui_context* context,
    plainroot_render_command_list_v2* commands,
    const plainroot_ui_rect_v1& bounds, float radius, float requested_width,
    const float color[4]) {
  const float width = std::min(std::max(2.0F, requested_width),
      std::min(bounds.width, bounds.height) * 0.5F);
  if (width <= 0.0F) return true;
  radius = std::min(radius, std::min(bounds.width, bounds.height) * 0.5F);
  const float inner_width = std::max(0.0F, bounds.width - 2.0F * width);
  const float inner_height = std::max(0.0F, bounds.height - 2.0F * width);
  const float inner_radius = std::max(0.0F, radius - width);
  for (float row = 0.0F; row < bounds.height; row += 1.0F) {
    const float row_height = std::min(1.0F, bounds.height - row);
    const float sample_y = row + row_height * 0.5F;
    float outer_inset = 0.0F;
    const float outer_corner_y = sample_y < radius
        ? radius - sample_y
        : sample_y > bounds.height - radius
            ? sample_y - (bounds.height - radius) : 0.0F;
    if (outer_corner_y > 0.0F)
      outer_inset = radius - std::sqrt(std::max(
          0.0F, radius * radius - outer_corner_y * outer_corner_y));
    const float outer_width = std::max(0.0F,
        bounds.width - 2.0F * outer_inset);
    const float inner_y = sample_y - width;
    const bool has_inner_row = inner_width > 0.0F && inner_height > 0.0F &&
                               inner_y >= 0.0F && inner_y <= inner_height;
    if (!has_inner_row) {
      if (outer_width > 0.0F) {
        const plainroot_ui_rect_v1 edge{sizeof(edge),
            bounds.x + outer_inset, bounds.y + row, outer_width, row_height};
        if (!emit_rectangle_rgba(context, commands, color, edge, 0.0F))
          return false;
      }
      continue;
    }
    float inner_left = bounds.x + bounds.width - outer_inset;
    float inner_right = bounds.x + outer_inset;
    {
      float inner_inset = 0.0F;
      const float inner_corner_y = inner_y < inner_radius
          ? inner_radius - inner_y
          : inner_y > inner_height - inner_radius
              ? inner_y - (inner_height - inner_radius) : 0.0F;
      if (inner_corner_y > 0.0F)
        inner_inset = inner_radius - std::sqrt(std::max(
            0.0F, inner_radius * inner_radius -
                      inner_corner_y * inner_corner_y));
      inner_left = bounds.x + width + inner_inset;
      inner_right = bounds.x + width + inner_width - inner_inset;
    }
    const float left_width = std::max(0.0F, inner_left -
        (bounds.x + outer_inset));
    const float right_width = std::max(0.0F,
        bounds.x + bounds.width - outer_inset - inner_right);
    if (left_width > 0.0F) {
      const plainroot_ui_rect_v1 left{sizeof(left), bounds.x + outer_inset,
          bounds.y + row, left_width, row_height};
      if (!emit_rectangle_rgba(context, commands, color, left, 0.0F))
        return false;
    }
    if (right_width > 0.0F) {
      const plainroot_ui_rect_v1 right{sizeof(right), inner_right,
          bounds.y + row, right_width, row_height};
      if (!emit_rectangle_rgba(context, commands, color, right, 0.0F))
        return false;
    }
  }
  return true;
}

bool emit_button_focus_ring(plainroot_ui_context* context,
                            plainroot_render_command_list_v2* commands,
                            const plainroot_ui_rect_v1& bounds, float radius,
                            float requested_width) {
  return emit_rounded_outline_rgba(
      context, commands, bounds, radius, requested_width,
      context->semantic_colors[PLAINROOT_UI_COLOR_FOCUS].data());
}

bool emit_raised_button_shadow(
    plainroot_ui_context* context, plainroot_render_command_list_v2* commands,
    const plainroot_ui_rect_v1& bounds, float radius) {
  return emit_card_shadow(context, commands, bounds, radius,
                          ElevationLevel::level1);
}

bool emit_scrim(plainroot_ui_context* context,
                plainroot_render_command_list_v2* commands,
                const plainroot_ui_rect_v1& bounds, float opacity) {
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_RECTANGLE;
  command.base.color[0] = 0.0F;
  command.base.color[1] = 0.0F;
  command.base.color[2] = 0.0F;
  command.base.color[3] = std::clamp(opacity, 0.0F, 1.0F);
  command.base.x = bounds.x;
  command.base.y = bounds.y;
  command.base.width = bounds.width;
  command.base.height = bounds.height;
  apply_active_clip(context, command);
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_image_quad(plainroot_ui_context* context,
                     plainroot_render_command_list_v2* commands,
                     plainroot_render_image_id image_id,
                     const plainroot_ui_rect_v1& destination, float opacity,
                     float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1) {
  if (active_clip_is_empty(context) || image_id == 0) return true;
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_IMAGE;
  command.base.x = destination.x;
  command.base.y = destination.y;
  command.base.width = destination.width;
  command.base.height = destination.height;
  std::fill_n(command.base.color, 4, 1.0F);
  command.base.color[3] = opacity;
  apply_active_clip(context, command);
  command.image_id = image_id;
  command.uv[0] = u0;
  command.uv[1] = v0;
  command.uv[2] = u1;
  command.uv[3] = v1;
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_image(plainroot_ui_context* context,
                plainroot_render_command_list_v2* commands,
                const plainroot_ui_widget* widget,
                const plainroot_ui_rect_v1& viewport, float opacity = 1.0F) {
  if (active_clip_is_empty(context) || widget->image_id == 0 ||
      viewport.width <= 0.0F ||
      viewport.height <= 0.0F)
    return true;
  plainroot_ui_rect_v1 destination = viewport;
  float u0 = 0.0F;
  float v0 = 0.0F;
  float u1 = 1.0F;
  float v1 = 1.0F;
  const float source_ratio =
      static_cast<float>(widget->image_source_width) /
      static_cast<float>(widget->image_source_height);
  const float viewport_ratio = destination.width / destination.height;
  if (widget->image_fit == PLAINROOT_UI_IMAGE_FIT_CONTAIN) {
    if (source_ratio > viewport_ratio) {
      destination.height = destination.width / source_ratio;
      destination.y += (viewport.height - destination.height) * 0.5F;
    } else {
      destination.width = destination.height * source_ratio;
      destination.x += (viewport.width - destination.width) * 0.5F;
    }
  } else if (widget->image_fit == PLAINROOT_UI_IMAGE_FIT_COVER) {
    if (source_ratio > viewport_ratio) {
      const float visible = viewport_ratio / source_ratio;
      u0 = (1.0F - visible) * 0.5F;
      u1 = 1.0F - u0;
    } else if (source_ratio < viewport_ratio) {
      const float visible = source_ratio / viewport_ratio;
      v0 = (1.0F - visible) * 0.5F;
      v1 = 1.0F - v0;
    }
  }

  return emit_image_quad(context, commands, widget->image_id, destination,
                         opacity, u0, v0, u1, v1);
}

bool emit_text_at(plainroot_ui_context* context, plainroot_ui_widget* widget,
                  plainroot_render_command_list_v2* commands,
                  plainroot_render_text_layout* layout,
                  const plainroot_render_text_metrics_v1& metrics,
                  uint32_t color_role, float x, float top,
                  bool use_style = true) {
  if (layout == nullptr || active_clip_is_empty(context)) return true;
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT;
  const auto style = plainroot::ui::widgets::resolve_style_internal(widget);
  if (use_style &&
      (style.property_mask & PLAINROOT_UI_STYLE_TEXT_COLOR_ROLE) != 0)
    color_role = style.text_color_role;
  std::copy(context->semantic_colors[color_role].begin(),
            context->semantic_colors[color_role].end(), command.base.color);
  command.base.x = x;
  command.base.y = top + metrics.ascent;
  command.layout = layout;
  apply_active_clip(context, command);
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_editing_caret(plainroot_ui_context* context, plainroot_ui_widget* widget,
                        plainroot_render_command_list_v2* commands, plainroot_ui_rect_v1 caret) {
  context->ime_caret = caret;
  context->ime_caret_field = widget->accessibility_id;
  if (context->preedit_field != widget->accessibility_id || !context->preedit_layout)
    return widget->cursor != widget->selection_anchor ||
        emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3, caret, 0);
  const CommandClip clipping(context, widget->bounds);
  const auto& clip = context->active_clip;
  if (active_clip_is_empty(context)) return true;
  const auto& metrics = context->preedit_metrics;
  const float advance = std::abs(metrics.advance_x);
  const auto offset = [&](int32_t pos) {
    return plainroot::ui::widgets::text_layout_cursor_x_internal(
        context->preedit_layout.get(), pos, context->preedit_length,
        PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING);
  };
  const bool has_cursor = context->preedit_cursor_begin >= 0;
  const float last = has_cursor ? offset(context->preedit_cursor_end) : 0.0F;
  auto box = caret;
  box.width = std::min(clip.width, std::max(1.0F, advance));
  box.x = std::clamp(caret.x, clip.x, clip.x + clip.width - box.width);
  const float caret_width = std::min(caret.width, box.width);
  const float usable_width = box.width - caret_width;
  const float scroll = advance > box.width
      ? std::clamp(last - usable_width, 0.0F, advance - usable_width) : 0.0F;
  const float origin = box.x - scroll;
  context->ime_caret.x = std::clamp(origin + last, box.x, box.x + usable_width);
  const CommandClip composition_clip(context, box);
  auto underline = box;
  underline.y += std::max(0.0F, underline.height - 1);
  underline.height = 1;
  if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_SURFACE_V3, box, 0) ||
      !emit_text_at(context, widget, commands, context->preedit_layout.get(), metrics,
                    PLAINROOT_UI_COLOR_ON_SURFACE_V3, origin,
                    box.y + (box.height - metrics.ascent - metrics.descent) * 0.5F) ||
      !emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3, underline, 0))
    return false;
  if (!has_cursor) return true;
  const float first = offset(context->preedit_cursor_begin);
  caret.x = std::clamp(origin + std::min(first, last), box.x, box.x + usable_width);
  caret.width = caret_width;
  if (first != last) {
    caret.y = underline.y - 1;
    caret.width = std::min(box.x + box.width - caret.x,
                          std::max(1.0F, origin + std::max(first, last) - caret.x));
    caret.height = 2;
  }
  return emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3, caret, 0);
}

bool emit_selected_text_overlay(
    plainroot_ui_context* context, plainroot_ui_widget* widget,
    plainroot_render_command_list_v2* commands,
    plainroot_render_text_layout* layout,
    const plainroot_render_text_metrics_v1& metrics, float x, float top,
    float height, const std::vector<std::pair<float, float>>& spans) {
  for (const auto& span : spans) {
    const bool previous_has_clip = context->has_active_clip;
    const plainroot_ui_rect_v1 previous_clip = context->active_clip;
    plainroot_ui_rect_v1 clip{sizeof(clip), x + span.first, top,
                              std::max(1.0F, span.second - span.first), height};
    if (previous_has_clip) {
      const float right = std::min(clip.x + clip.width,
                                   previous_clip.x + previous_clip.width);
      const float bottom = std::min(clip.y + clip.height,
                                    previous_clip.y + previous_clip.height);
      clip.x = std::max(clip.x, previous_clip.x);
      clip.y = std::max(clip.y, previous_clip.y);
      clip.width = std::max(0.0F, right - clip.x);
      clip.height = std::max(0.0F, bottom - clip.y);
    }
    context->has_active_clip = true;
    context->active_clip = clip;
    const bool emitted = emit_text_at(
        context, widget, commands, layout, metrics,
        PLAINROOT_UI_COLOR_ON_PRIMARY_V3, x, top, false);
    context->has_active_clip = previous_has_clip;
    context->active_clip = previous_clip;
    if (!emitted) return false;
  }
  return true;
}

bool emit_text_area_line(
    plainroot_ui_context* context, plainroot_ui_widget* widget,
    plainroot_render_command_list_v2* commands, const plainroot_ui_text_line& line,
    float x, float top) {
  const auto& ranges = widget->text_area_color_ranges;
  const auto after_offset = [](const auto& range, size_t offset) {
    return range.end_utf8_byte <= offset;
  };
  const auto first_range = std::lower_bound(ranges.begin(), ranges.end(), line.start, after_offset);
  const size_t line_end = line.start + line.length;
  if (first_range == ranges.end() || first_range->begin_utf8_byte >= line_end)
    return emit_text_at(context, widget, commands, line.layout, line.metrics,
                        PLAINROOT_UI_COLOR_ON_SURFACE_V3, x, top);
  const auto last_range = std::lower_bound(first_range, ranges.end(), line_end,
      [](const auto& range, size_t offset) { return range.begin_utf8_byte < offset; });
  const auto display_offset = [&](size_t source) {
    return plainroot::ui::widgets::text_line_source_to_display_internal(
        line, std::clamp(source, line.start, line_end) - line.start);
  };
  const auto in_range = [&](size_t index) -> uint32_t {
    plainroot_render_text_glyph_v1 glyph{};
    glyph.struct_size = sizeof(glyph);
    if (!plainroot_render_text_layout_glyph_v1(line.layout, index, &glyph)) return UINT32_MAX;
    const auto range = std::lower_bound(first_range, last_range, glyph.cluster,
        [&](const auto& candidate, uint32_t offset) {
          return display_offset(candidate.end_utf8_byte) <= offset;
        });
    return range != last_range && glyph.cluster >= display_offset(range->begin_utf8_byte)
        ? range->color_role : UINT32_MAX;
  };
  const size_t count = plainroot_render_text_layout_glyph_count(line.layout);
  if (!count) return true;
  size_t first = 0;
  auto color = in_range(first);
  for (size_t end = 1; end <= count; ++end) {
    const auto next = end < count ? in_range(end) : UINT32_MAX;
    if (end < count && next == color) continue;
    auto* view = plainroot_render_text_layout_create_glyph_view_v1(line.layout, first, end - first);
    if (!view) return false;
    const bool uncategorized = color == UINT32_MAX;
    const bool result = emit_text_at(context, widget, commands, view, line.metrics,
        uncategorized ? static_cast<uint32_t>(PLAINROOT_UI_COLOR_ON_SURFACE_V3) : color,
        x, top, uncategorized);
    plainroot_render_text_layout_destroy(view);
    if (!result) return false;
    first = end;
    color = next;
  }
  return true;
}

bool emit_text_layout(plainroot_ui_context* context, plainroot_ui_widget* widget,
                      plainroot_render_command_list_v2* commands,
                      uint32_t color_role,
                      plainroot_render_text_layout* layout,
                      const plainroot_render_text_metrics_v1& metrics,
                      float x_offset = 0.0F, bool align_end = false,
                      float opacity = 1.0F, float y_offset = 0.0F) {
  if (layout == nullptr || active_clip_is_empty(context)) return true;
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT;
  const auto style = plainroot::ui::widgets::resolve_style_internal(widget);
  if ((style.property_mask & PLAINROOT_UI_STYLE_TEXT_COLOR_ROLE) != 0)
    color_role = style.text_color_role;
  std::copy(context->semantic_colors[color_role].begin(),
            context->semantic_colors[color_role].end(), command.base.color);
  command.base.color[3] *= opacity;
  command.base.x = widget->bounds.x + x_offset;
  const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                   PLAINROOT_UI_TEXT_RTL;
  if (rtl && align_end)
    command.base.x = widget->bounds.x + widget->bounds.width - x_offset -
                     std::abs(metrics.advance_x);
  const float text_height = metrics.ascent + metrics.descent + metrics.line_gap;
  command.base.y = widget->bounds.y +
                   (widget->bounds.height - text_height) * 0.5F +
                   metrics.ascent + y_offset;
  command.layout = layout;
  apply_active_clip(context, command);
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_text(plainroot_ui_context* context, plainroot_ui_widget* widget,
               plainroot_render_command_list_v2* commands, uint32_t color_role,
               float x_offset = 0.0F, bool align_end = false) {
  if (widget->field_mode == 2)
    return emit_text_layout(context, widget, commands, color_role,
                            widget->display_layout,
                            widget->display_metrics, x_offset, align_end);
  return emit_text_layout(context, widget, commands, color_role,
                          widget->text_layout, widget->text_metrics,
                          x_offset, align_end);
}

bool emit_label_text(plainroot_ui_context* context,
                     plainroot_ui_widget* widget,
                     plainroot_render_command_list_v2* commands) {
  const bool overflows =
      widget->text_metrics.advance_x > widget->bounds.width;
  auto* layout = overflows ? widget->ellipsis_layout : widget->text_layout;
  const auto& metrics = overflows ? widget->ellipsis_metrics
                                  : widget->text_metrics;
  if (layout == nullptr) return true;

  const bool previous_has_clip = context->has_active_clip;
  const plainroot_ui_rect_v1 previous_clip = context->active_clip;
  plainroot_ui_rect_v1 clip = widget->bounds;
  if (previous_has_clip) {
    const float right = std::min(clip.x + clip.width,
                                 previous_clip.x + previous_clip.width);
    const float bottom = std::min(clip.y + clip.height,
                                  previous_clip.y + previous_clip.height);
    clip.x = std::max(clip.x, previous_clip.x);
    clip.y = std::max(clip.y, previous_clip.y);
    clip.width = std::max(0.0F, right - clip.x);
    clip.height = std::max(0.0F, bottom - clip.y);
  }
  context->has_active_clip = true;
  context->active_clip = clip;
  const bool emitted = emit_text_layout(
      context, widget, commands, widget->color_role, layout, metrics, 0.0F,
      true);
  context->has_active_clip = previous_has_clip;
  context->active_clip = previous_clip;
  return emitted;
}

bool emit_rich_text(plainroot_ui_context* context, plainroot_ui_widget* widget,
                    plainroot_render_command_list_v2* commands) {
  if (widget->paragraph_layout == nullptr) return true;
  const size_t selection_begin =
      std::min(widget->cursor, widget->selection_anchor);
  const size_t selection_end =
      std::max(widget->cursor, widget->selection_anchor);
  const bool has_selection = selection_begin != selection_end;
  for (size_t index = 0; index < widget->paragraph_metrics.fragment_count;
       ++index) {
    plainroot_render_text_paragraph_fragment_v2 item{};
    item.struct_size = sizeof(item);
    item.base.struct_size = sizeof(item.base);
    const auto& fragment = item.base;
    if (!plainroot_render_text_paragraph_layout_fragment_v2(
            widget->paragraph_layout, index, &item) ||
        fragment.run_index >= widget->rich_text_runs.size())
      continue;
    const auto& run = widget->rich_text_runs[fragment.run_index];
    if (item.object_width > 0) {
      const plainroot_ui_rect_v1 destination{sizeof(destination),
          widget->bounds.x + fragment.x,
          widget->bounds.y + fragment.baseline - item.object_height,
          item.object_width, item.object_height};
      const bool selected = has_selection && selection_begin < run.text_offset + run.text.size() &&
                            selection_end > run.text_offset;
      if (!emit_image_quad(context, commands, run.image_id, destination, selected ? 0.65F : 1.0F))
        return false;
      if (run.activated && context->focused == widget &&
          context->focused_link_run == run.link_start) {
        auto indicator = destination;
        indicator.height = std::min(destination.height, std::max(2.0F, context->theme.focus_width));
        indicator.y += destination.height - indicator.height;
        if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3, indicator, 0))
          return false;
      }
      continue;
    }
    plainroot_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    if (!plainroot_render_text_layout_metrics_v1(fragment.layout, &metrics))
      return false;
    const size_t source_begin = run.text_offset + fragment.source_offset;
    const size_t source_end = source_begin + fragment.source_length;
    const float x = widget->bounds.x + fragment.x;
    const float top = widget->bounds.y + fragment.baseline - metrics.ascent;
    const float text_height = metrics.ascent + metrics.descent + metrics.line_gap;
    if (context->has_active_clip) {
      const float clip_bottom =
          context->active_clip.y + context->active_clip.height;
      if (top + text_height <= context->active_clip.y || top >= clip_bottom)
        continue;
    }
    const bool selected = has_selection && selection_begin < source_end &&
                          selection_end > source_begin;
    if (selected) {
      const size_t local_begin = selection_begin <= source_begin ? 0
          : std::min(fragment.source_length, selection_begin - source_begin);
      const size_t local_end = selection_end >= source_end
          ? fragment.source_length
          : std::min(fragment.source_length, selection_end - source_begin);
      const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                       PLAINROOT_UI_TEXT_RTL;
      const auto position_x = [&](size_t byte_offset) {
        if (byte_offset >= fragment.source_length)
          return rtl ? 0.0F : metrics.advance_x;
        float nearest_cluster = std::numeric_limits<float>::max();
        float position = rtl ? 0.0F : metrics.advance_x;
        bool found = false;
        for (size_t glyph_index = 0;
             glyph_index < plainroot_render_text_layout_glyph_count(
                               fragment.layout); ++glyph_index) {
          plainroot_render_text_glyph_v1 glyph{};
          glyph.struct_size = sizeof(glyph);
          if (!plainroot_render_text_layout_glyph_v1(fragment.layout, glyph_index,
                                                    &glyph))
            continue;
          if (glyph.cluster >= byte_offset &&
              glyph.cluster < nearest_cluster) {
            nearest_cluster = glyph.cluster;
            position = rtl ? glyph.x + glyph.advance_x : glyph.x;
            found = true;
          }
        }
        return found ? position : (rtl ? 0.0F : metrics.advance_x);
      };
      const float begin_x = position_x(local_begin);
      const float end_x = position_x(local_end);
      plainroot_ui_rect_v1 highlight{sizeof(highlight),
          x + std::min(begin_x, end_x), top,
          std::max(1.0F, std::abs(end_x - begin_x)),
          std::max(1.0F, text_height + metrics.line_gap)};
      if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3,
                          highlight, 0.0F))
        return false;
    } else if ((run.decorations & PLAINROOT_UI_RICH_TEXT_CODE) != 0) {
      plainroot_ui_rect_v1 code{sizeof(code), x, top,
          std::max(1.0F, metrics.advance_x), std::max(1.0F, text_height)};
      if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3,
                          code, widget_corner_radius(widget) * 0.35F))
        return false;
    }
    const bool link = run.activated != nullptr && !run.link_uri.empty();
    const uint32_t color = selected
        ? static_cast<uint32_t>(PLAINROOT_UI_COLOR_ON_PRIMARY_V3)
        : link && (run.decorations & PLAINROOT_UI_RICH_TEXT_LINK_CUSTOM_COLOR) == 0
            ? static_cast<uint32_t>(PLAINROOT_UI_COLOR_PRIMARY_V3) : run.color_role;
    if (!emit_text_at(context, widget, commands, fragment.layout, metrics, color, x,
                      top))
      return false;
    if (link || (run.decorations & PLAINROOT_UI_RICH_TEXT_UNDERLINE) != 0) {
      const bool focused = link && context->focused == widget &&
                           context->focused_link_run == run.link_start;
      const float thickness = std::max(1.0F, context->theme.focus_width) + (focused ? 1.0F : 0.0F);
      plainroot_ui_rect_v1 underline{sizeof(underline), x,
          widget->bounds.y + fragment.baseline + metrics.descent * 0.35F,
          std::max(1.0F, metrics.advance_x), thickness};
      if (!emit_rectangle(context, commands, color, underline, 0.0F))
        return false;
    }
    if ((run.decorations & PLAINROOT_UI_RICH_TEXT_STRIKETHROUGH) != 0) {
      plainroot_ui_rect_v1 strike{sizeof(strike), x,
          widget->bounds.y + fragment.baseline - metrics.ascent * 0.32F,
          std::max(1.0F, metrics.advance_x),
          std::max(1.0F, context->theme.focus_width)};
      if (!emit_rectangle(context, commands, color, strike, 0.0F))
        return false;
    }
    if (context->focused == widget && !has_selection &&
        widget->cursor >= source_begin && widget->cursor <= source_end) {
      const size_t local_cursor = widget->cursor - source_begin;
      float caret_offset = metrics.advance_x;
      for (size_t glyph_index = 0;
           glyph_index < plainroot_render_text_layout_glyph_count(
                             fragment.layout); ++glyph_index) {
        plainroot_render_text_glyph_v1 glyph{};
        glyph.struct_size = sizeof(glyph);
        if (plainroot_render_text_layout_glyph_v1(fragment.layout, glyph_index,
                                                 &glyph) &&
            glyph.cluster >= local_cursor)
          caret_offset = std::min(caret_offset, glyph.x);
      }
      plainroot_ui_rect_v1 caret{sizeof(caret), x + caret_offset, top,
          std::max(1.0F, context->theme.focus_width),
          std::max(1.0F, text_height + metrics.line_gap)};
      if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3, caret,
                          0.0F))
        return false;
    }
  }
  if (context->focused == widget &&
      context->focused_link_run == static_cast<size_t>(-1)) {
    const float width = std::max(1.0F, context->theme.focus_width);
    const plainroot_ui_rect_v1 edges[] = {
        {sizeof(plainroot_ui_rect_v1), widget->bounds.x, widget->bounds.y,
         widget->bounds.width, width},
        {sizeof(plainroot_ui_rect_v1), widget->bounds.x,
         widget->bounds.y + widget->bounds.height - width,
         widget->bounds.width, width},
        {sizeof(plainroot_ui_rect_v1), widget->bounds.x, widget->bounds.y,
         width, widget->bounds.height},
        {sizeof(plainroot_ui_rect_v1), widget->bounds.x + widget->bounds.width -
             width, widget->bounds.y, width, widget->bounds.height},
    };
    for (const auto& edge : edges)
      if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3, edge,
                          0.0F))
        return false;
  }
  return true;
}

bool emit_widget_contents(plainroot_ui_context* context, plainroot_ui_widget* widget,
                          plainroot_render_command_list_v2* commands);

bool emit_widget(plainroot_ui_context* context, plainroot_ui_widget* widget,
                 plainroot_render_command_list_v2* commands) {
  if (widget == nullptr ||
      (!widget->presence_visible && !widget->presence_transition_animating))
    return true;
  const bool presence_animating = widget->presence_transition_animating;
  float opacity = widget->style_opacity;
  float x = 0.0F;
  float y = 0.0F;
  if (presence_animating) {
    const float progress =
        std::clamp(widget->presence_transition.progress, 0.0F, 1.0F);
    float presence_opacity = progress;
    if (widget->presence_transition.pattern ==
        PLAINROOT_UI_TRANSITION_FADE_THROUGH)
      presence_opacity = progress < 0.5F ? 0.0F : (progress - 0.5F) * 2.0F;
    opacity *= presence_opacity;
    if (widget->presence_transition.pattern ==
        PLAINROOT_UI_TRANSITION_SHARED_AXIS) {
      const float direction = widget->presence_transition.direction ==
              PLAINROOT_UI_TRANSITION_BACKWARD ? -1.0F : 1.0F;
      const float remain = widget->presence_visible ? 1.0F - progress : progress;
      const float distance = std::max(1.0F, context->theme.spacing * 4.0F);
      if (widget->presence_transition.axis ==
          PLAINROOT_UI_TRANSITION_AXIS_BLOCK)
        y = direction * distance * remain *
            (widget->presence_visible ? 1.0F : -1.0F);
      else if (widget->presence_transition.axis ==
               PLAINROOT_UI_TRANSITION_AXIS_INLINE) {
        const float rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                PLAINROOT_UI_TEXT_RTL ? -1.0F : 1.0F;
        x = direction * rtl * distance * remain *
            (widget->presence_visible ? 1.0F : -1.0F);
      }
    }
  }
  if (!presence_animating && std::abs(opacity - 1.0F) <= 0.0001F)
    return emit_widget_contents(context, widget, commands);
  if (opacity <= 0.0F || widget->bounds.width <= 0.0F ||
      widget->bounds.height <= 0.0F)
    return true;
  if (context->has_active_clip) {
    const auto& clip = context->active_clip;
    const float left = widget->bounds.x + x;
    const float top = widget->bounds.y + y;
    const float right = left + widget->bounds.width;
    const float bottom = top + widget->bounds.height;
    if (clip.width <= 0.0F || clip.height <= 0.0F ||
        right <= clip.x || bottom <= clip.y ||
        left >= clip.x + clip.width || top >= clip.y + clip.height)
      return true;
  }
  if (!emit_layer_scope(commands, PLAINROOT_RENDER_COMMAND_PUSH_LAYER,
                        x, y, opacity, &widget->bounds))
    return false;
  const bool emitted = emit_widget_contents(context, widget, commands);
  return emitted && emit_layer_scope(commands, PLAINROOT_RENDER_COMMAND_POP_LAYER,
                                     0.0F, 0.0F, 0.0F, nullptr);
}

bool emit_scroll_content(plainroot_ui_context* context, plainroot_ui_widget* area,
                         plainroot_render_command_list_v2* commands) {
  if (area->children.empty()) return true;
  auto* child = area->children.front();
  const float scale = area->content_scale;
  if (scale == 1.0F) return emit_widget(context, child, commands);

  using CommandList = std::unique_ptr<plainroot_render_command_list_v2,
      decltype(&plainroot_render_command_list_v2_destroy)>;
  CommandList local{plainroot_render_command_list_v2_create(),
                    plainroot_render_command_list_v2_destroy};
  if (!local) return false;
  // The child lays out and clips in its logical coordinates. Render-layer
  // offsets and command clips use target coordinates, even inside a transform.
  const auto clip = context->active_clip;
  auto& local_clip = context->active_clip;
  plainroot::ui::widgets::scroll_unproject_point_internal(area, local_clip.x, local_clip.y);
  local_clip.width /= scale;
  local_clip.height /= scale;
  const bool emitted = emit_widget(context, child, local.get());
  context->active_clip = clip;
  if (!emitted) return false;

  const auto& origin = child->bounds;
  const auto push = plainroot::render::make_push_transform({}, {
      scale, 0, 0, scale, origin.x * (1.0F - scale), origin.y * (1.0F - scale)});
  if (!plainroot_render_command_list_v2_emit(commands, &push)) return false;
  const size_t count = plainroot_render_command_list_v2_count(local.get());
  for (size_t index = 0; index < count; ++index) {
    plainroot_render_command_v2 command{};
    command.struct_size = sizeof(command);
    if (!plainroot_render_command_list_v2_get(local.get(), index, &command))
      return false;
    auto& base = command.base;
    if (base.has_clip) {
      plainroot_ui_rect_v1 projected{sizeof(projected), base.clip_x, base.clip_y,
          base.clip_width, base.clip_height};
      plainroot::ui::widgets::scroll_project_rect_internal(area, projected);
      base.clip_x = projected.x;
      base.clip_y = projected.y;
      base.clip_width = projected.width;
      base.clip_height = projected.height;
    }
    if (base.type == PLAINROOT_RENDER_COMMAND_PUSH_LAYER) {
      base.x *= scale;
      base.y *= scale;
    }
    if (!plainroot_render_command_list_v2_emit(commands, &command)) return false;
  }
  const auto pop = plainroot::render::make_pop_transform({});
  return plainroot_render_command_list_v2_emit(commands, &pop) != 0;
}

bool emit_widget_contents(plainroot_ui_context* context, plainroot_ui_widget* widget,
                          plainroot_render_command_list_v2* commands) {
  if (widget->bounds.width <= 0.0F || widget->bounds.height <= 0.0F)
    return true;
  if (context->has_active_clip) {
    const auto& clip = context->active_clip;
    if (clip.width <= 0.0F || clip.height <= 0.0F ||
        widget->bounds.x + widget->bounds.width <= clip.x ||
        widget->bounds.y + widget->bounds.height <= clip.y ||
        widget->bounds.x >= clip.x + clip.width ||
        widget->bounds.y >= clip.y + clip.height)
      return true;
  }
  const auto style = plainroot::ui::widgets::resolve_style_internal_v2(widget);
  const auto fill_role = [&](uint32_t fallback) {
    if ((style.property_mask & PLAINROOT_UI_STYLE_SURFACE_COLOR_ROLE_V2) != 0)
      return style.surface_color_role;
    return widget->surface_color_role != UINT32_MAX
        ? widget->surface_color_role : fallback;
  };
  const auto emit_fill = [&](uint32_t fallback,
                             const plainroot_ui_rect_v1& bounds, float radius) {
    return emit_rectangle(context, commands, fill_role(fallback), bounds,
                          radius);
  };
  const auto emit_custom_render = [&]() {
    return plainroot::ui::widgets::emit_custom_widget_internal(
        context, widget, commands);
  };
  if (widget->role == PLAINROOT_UI_WIDGET_TREE_ROW &&
      !plainroot::ui::widgets::emit_tree_row_internal(context, widget,
                                                      commands))
    return false;
  if (widget->role != PLAINROOT_UI_WIDGET_CARD &&
      widget->role != PLAINROOT_UI_WIDGET_CHIP &&
      widget->role != PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR &&
      widget->role != PLAINROOT_UI_WIDGET_SNACKBAR &&
      widget->role != PLAINROOT_UI_WIDGET_DATE_PICKER &&
      widget->role != PLAINROOT_UI_WIDGET_TIME_PICKER &&
      widget->role != PLAINROOT_UI_WIDGET_TREE_ROW &&
      !widget->fab_button &&
      ((style.property_mask & PLAINROOT_UI_STYLE_SURFACE_COLOR_ROLE_V2) != 0 ||
       widget->surface_color_role != UINT32_MAX) &&
      !emit_rectangle(context, commands, fill_role(widget->surface_color_role),
                      widget->bounds, widget_corner_radius(widget)))
    return false;
  if (widget->role == PLAINROOT_UI_WIDGET_LIST_BOX &&
      widget->navigation_drawer &&
      !emit_fill(PLAINROOT_UI_COLOR_SURFACE_CONTAINER_V3, widget->bounds,
                 widget_corner_radius(widget)))
    return false;
  if (widget->role == PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR)
    return plainroot::ui::widgets::emit_progress_indicator_internal(
               context, widget, commands) &&
           plainroot::ui::widgets::emit_badge_internal(context, widget,
                                                       commands);
  if (widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER ||
      widget->role == PLAINROOT_UI_WIDGET_TIME_PICKER)
    return plainroot::ui::widgets::emit_date_time_picker_internal(
               context, widget, commands) &&
           emit_style_border(context, commands, widget, style) &&
           plainroot::ui::widgets::emit_badge_internal(context, widget,
                                                       commands);
  if (widget->role == PLAINROOT_UI_WIDGET_SNACKBAR) {
    if (!emit_fill(PLAINROOT_UI_COLOR_INVERSE_SURFACE_V3, widget->bounds,
                   widget_corner_radius(widget)) ||
        !emit_custom_render())
      return false;
    for (auto *child : widget->children)
      if (!emit_widget(context, child, commands))
        return false;
    return emit_style_border(context, commands, widget, style) &&
           plainroot::ui::widgets::emit_badge_internal(context, widget,
                                                       commands);
  }
  if (widget->role == PLAINROOT_UI_WIDGET_TABLE)
    return plainroot::ui::widgets::emit_table_widget_internal(
               context, widget, commands) &&
           emit_style_border(context, commands, widget, style) &&
           plainroot::ui::widgets::emit_badge_internal(context, widget,
                                                       commands);
  if (widget->role == PLAINROOT_UI_WIDGET_LIST) {
    size_t previous_visible = widget->children.size();
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const auto* item_widget = widget->children[index];
      const auto& item = item_widget->bounds;
      if (!item_widget->presence_visible || item.width <= 32.0F ||
          item.height <= 0.0F)
        continue;
      if (previous_visible == widget->children.size()) {
        previous_visible = index;
        continue;
      }

      const auto& previous = widget->children[previous_visible]->bounds;
      plainroot_ui_rect_v1 divider{sizeof(divider), previous.x + 16.0F,
          previous.y + previous.height - 1.0F,
          previous.width - 32.0F, 1.0F};
      if (!emit_rectangle(context, commands,
                          PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3, divider, 0.0F))
        return false;
      previous_visible = index;
    }
  }
  if (widget->role == PLAINROOT_UI_WIDGET_SCROLL_AREA) {
    const plainroot_ui_rect_v1 previous_clip = context->active_clip;
    const bool had_previous_clip = context->has_active_clip;
    if (!emit_fill(PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3, widget->bounds,
                   widget_corner_radius(widget)))
      return false;
    if (!had_previous_clip) {
      context->active_clip = widget->viewport_bounds;
    } else {
      const float left = std::max(previous_clip.x,
                                  widget->viewport_bounds.x);
      const float top = std::max(previous_clip.y,
                                 widget->viewport_bounds.y);
      const float right = std::min(previous_clip.x + previous_clip.width,
          widget->viewport_bounds.x + widget->viewport_bounds.width);
      const float bottom = std::min(previous_clip.y + previous_clip.height,
          widget->viewport_bounds.y + widget->viewport_bounds.height);
      context->active_clip = plainroot_ui_rect_v1{
          sizeof(plainroot_ui_rect_v1), left, top,
          std::max(0.0F, right - left), std::max(0.0F, bottom - top)};
    }
    context->has_active_clip = true;
    bool result = emit_custom_render() && emit_scroll_content(context, widget, commands);
    context->active_clip = previous_clip;
    context->has_active_clip = had_previous_clip;
    const float thumb_height =
        plainroot::ui::widgets::scroll_area_thumb_height_internal(widget);
    const float horizontal_thumb_width =
        plainroot::ui::widgets::scroll_area_thumb_width_internal(widget);
    if (result && thumb_height > 0.0F) {
      const float track_width = 8.0F;
      const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                       PLAINROOT_UI_TEXT_RTL;
      const float track_x = rtl
          ? widget->bounds.x +
                (plainroot::ui::widgets::kScrollBarSize - track_width) * 0.5F
          : widget->viewport_bounds.x + widget->viewport_bounds.width +
                (plainroot::ui::widgets::kScrollBarSize - track_width) * 0.5F;
      plainroot_ui_rect_v1 track{sizeof(track), track_x,
          widget->viewport_bounds.y +
              plainroot::ui::widgets::kScrollBarEndMargin,
          track_width, std::max(0.0F, widget->viewport_bounds.height -
              2.0F * plainroot::ui::widgets::kScrollBarEndMargin)};
      plainroot_ui_rect_v1 thumb{sizeof(thumb), track_x,
          plainroot::ui::widgets::scroll_area_thumb_top_internal(widget),
          track_width, thumb_height};
      result = emit_rectangle(context, commands,
                              PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3, track, 4.0F) &&
               emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3,
                              thumb, 4.0F);
    }
    if (result && horizontal_thumb_width > 0.0F) {
      const float track_height = 8.0F;
      const float track_y = widget->viewport_bounds.y +
          widget->viewport_bounds.height +
          (plainroot::ui::widgets::kScrollBarSize - track_height) * 0.5F;
      plainroot_ui_rect_v1 track{sizeof(track), widget->viewport_bounds.x +
          plainroot::ui::widgets::kScrollBarEndMargin, track_y,
          std::max(0.0F, widget->viewport_bounds.width -
              2.0F * plainroot::ui::widgets::kScrollBarEndMargin), track_height};
      plainroot_ui_rect_v1 thumb{sizeof(thumb),
          plainroot::ui::widgets::scroll_area_thumb_left_internal(widget),
          track_y, horizontal_thumb_width, track_height};
      result = emit_rectangle(context, commands,
                              PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3, track, 4.0F) &&
               emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3,
                              thumb, 4.0F);
    }
    context->active_clip = previous_clip;
    context->has_active_clip = had_previous_clip;
    if (result && widget->scroll_keyboard_navigation && widget == context->focused &&
        !context->pointer_modality)
      result = emit_button_focus_ring(context, commands, widget->bounds, 0.0F, 2.0F);
    return result && emit_style_border(context, commands, widget, style) &&
           plainroot::ui::widgets::emit_badge_internal(context, widget,
                                                       commands);
  }
  if (widget->role == PLAINROOT_UI_WIDGET_CARD) {
    const float radius = widget_corner_radius(widget);
    if (widget->card_variant == PLAINROOT_UI_CARD_ELEVATED &&
        !emit_card_shadow(context, commands, widget->bounds, radius))
      return false;
    const uint32_t surface_role =
        widget->card_variant == PLAINROOT_UI_CARD_ELEVATED
            ? PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3
        : widget->card_variant == PLAINROOT_UI_CARD_FILLED
            ? PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGH_V3
            : PLAINROOT_UI_COLOR_SURFACE_V3;
    if (!emit_fill(surface_role, widget->bounds, radius)) return false;
    constexpr uint32_t border_mask =
        PLAINROOT_UI_STYLE_BORDER_COLOR_ROLE_V2 |
        PLAINROOT_UI_STYLE_BORDER_WIDTH_V2;
    const bool has_custom_border = (style.property_mask & border_mask) ==
                                   border_mask;
    if (widget->card_variant == PLAINROOT_UI_CARD_OUTLINED &&
        !has_custom_border &&
        !emit_card_outline(context, commands, widget->bounds, radius,
                           PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3))
      return false;
  } else if (widget->role == PLAINROOT_UI_WIDGET_CALLOUT) {
    if (!emit_fill(PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3, widget->bounds,
                   widget_corner_radius(widget)))
      return false;
    const float accent_width = std::min(
        widget->bounds.width, std::max(2.0F, context->theme.focus_width * 2.0F));
    const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                     PLAINROOT_UI_TEXT_RTL;
    plainroot_ui_rect_v1 accent{sizeof(accent),
        rtl ? widget->bounds.x + widget->bounds.width - accent_width : widget->bounds.x,
        widget->bounds.y, accent_width, widget->bounds.height};
    if (!emit_rectangle(context, commands, widget->color_role, accent,
                        widget_corner_radius(widget)))
      return false;
  } else if (widget->role == PLAINROOT_UI_WIDGET_DIVIDER) {
    plainroot_ui_rect_v1 line = widget->bounds;
    if (widget->axis == PLAINROOT_UI_AXIS_HORIZONTAL) {
      line.height = std::min(1.0F, line.height);
      line.y += std::max(0.0F, (widget->bounds.height - line.height) * 0.5F);
    } else {
      line.width = std::min(1.0F, line.width);
      line.x += std::max(0.0F, (widget->bounds.width - line.width) * 0.5F);
    }
    if (!emit_rectangle(context, commands, widget->divider_color_role, line,
                        0.0F))
      return false;
  } else if (widget->role == PLAINROOT_UI_WIDGET_LINK) {
    if (context->focused == widget &&
        !emit_button_focus_ring(context, commands, widget->bounds,
                                widget_corner_radius(widget),
                                std::max(2.0F, context->theme.focus_width)))
      return false;
    if (!emit_text(context, widget, commands, PLAINROOT_UI_COLOR_PRIMARY_V3,
                   0.0F, true))
      return false;
    const float thickness = std::max(1.0F, context->theme.focus_width);
    const float underline_x =
        plainroot::ui::widgets::text_direction_internal(widget) ==
                PLAINROOT_UI_TEXT_RTL
        ? widget->bounds.x + widget->bounds.width - widget->text_metrics.advance_x
        : widget->bounds.x;
    plainroot_ui_rect_v1 underline{sizeof(underline), underline_x,
        widget->bounds.y + (widget->bounds.height +
                            widget->text_metrics.ascent) * 0.5F,
        widget->text_metrics.advance_x, thickness};
    if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3, underline,
                        0.0F))
      return false;
  } else if (widget->role == PLAINROOT_UI_WIDGET_DISCLOSURE) {
    const bool header_action_visible =
        plainroot::ui::widgets::disclosure_header_action_visible_internal(
            widget);
    const float title_height = widget->text_metrics.ascent +
                               widget->text_metrics.descent;
    const plainroot_ui_natural_size action_size =
        header_action_visible
        ? plainroot::ui::widgets::natural_size_internal(
              widget->disclosure_header_action)
        : plainroot_ui_natural_size{};
    const float header_content_height = std::max(title_height, action_size.height);
    const float header_gap = plainroot::ui::widgets::styled_gap_internal(
        widget, widget->spacing);
    const float header_vertical_padding =
        header_action_visible ? header_gap : 0.0F;
    const float header_height =
        header_content_height + header_gap + header_vertical_padding;
    plainroot_ui_rect_v1 header{sizeof(header), widget->bounds.x,
        widget->bounds.y, widget->bounds.width,
        std::min(header_height, widget->bounds.height)};
    if (!emit_fill(
            context->focused == widget ? PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3
                                       : PLAINROOT_UI_COLOR_SURFACE_V3,
            header, widget_corner_radius(widget)))
      return false;
    const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                     PLAINROOT_UI_TEXT_RTL;
    const float indent = context->theme.font_size * 1.4F;
    float text_left = widget->bounds.x + indent;
    float text_right = widget->bounds.x + widget->bounds.width - indent;
    if (header_action_visible) {
      const float action_width = std::min(
          action_size.width,
          std::max(0.0F, widget->bounds.width - header_gap));
      const float action_x = rtl
          ? widget->bounds.x + header_gap
          : widget->bounds.x + widget->bounds.width - header_gap - action_width;
      if (rtl) {
        text_left = action_x + action_width + header_gap;
      } else {
        text_right = action_x - header_gap;
      }
    }
    const float text_x = rtl
        ? widget->bounds.x + widget->bounds.width - indent -
              widget->text_metrics.advance_x
        : widget->bounds.x + indent;
    const float text_top = widget->bounds.y + header_vertical_padding +
        (header_content_height - title_height) * 0.5F + 2.0F;
    const bool previous_has_clip = context->has_active_clip;
    const plainroot_ui_rect_v1 previous_clip = context->active_clip;
    if (header_action_visible) {
      float text_top_clip = widget->bounds.y;
      float text_bottom_clip = widget->bounds.y +
          std::min(header_height, widget->bounds.height);
      if (previous_has_clip) {
        text_left = std::max(text_left, previous_clip.x);
        text_right = std::min(text_right,
                              previous_clip.x + previous_clip.width);
        text_top_clip = std::max(text_top_clip, previous_clip.y);
        text_bottom_clip = std::min(
            text_bottom_clip, previous_clip.y + previous_clip.height);
      }
      context->active_clip = {sizeof(plainroot_ui_rect_v1), text_left,
                              text_top_clip,
                              std::max(0.0F, text_right - text_left),
                              std::max(0.0F,
                                       text_bottom_clip - text_top_clip)};
      context->has_active_clip = true;
    }
    const bool text_emitted = emit_text_at(
        context, widget, commands, widget->text_layout, widget->text_metrics,
        PLAINROOT_UI_COLOR_ON_SURFACE_V3, text_x, text_top);
    context->has_active_clip = previous_has_clip;
    context->active_clip = previous_clip;
    if (!text_emitted) return false;
    const float indicator_size = std::max(2.0F, context->theme.focus_width);
    const float center_x = rtl
        ? widget->bounds.x + widget->bounds.width -
              context->theme.font_size * 0.55F
        : widget->bounds.x + context->theme.font_size * 0.55F;
    const float center_y = widget->bounds.y + header_height * 0.5F;
    plainroot_ui_rect_v1 horizontal{sizeof(horizontal),
        center_x - context->theme.font_size * 0.18F,
        center_y - indicator_size * 0.5F, context->theme.font_size * 0.36F,
        indicator_size};
    if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
                        horizontal, 0.0F))
      return false;
    if (!widget->expanded) {
      plainroot_ui_rect_v1 vertical{sizeof(vertical),
          center_x - indicator_size * 0.5F,
          center_y - context->theme.font_size * 0.18F, indicator_size,
          context->theme.font_size * 0.36F};
      if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
                          vertical, 0.0F))
        return false;
    }
  }
  if (widget->role == PLAINROOT_UI_WIDGET_DROPDOWN) {
    const float outline = context->focused == widget
        ? std::max(2.0F, context->theme.focus_width) : 0.0F;
    if (outline > 0.0F &&
        !emit_rectangle(context, commands, PLAINROOT_UI_COLOR_FOCUS,
                        widget->bounds, widget_corner_radius(widget)))
      return false;
    plainroot_ui_rect_v1 control = widget->bounds;
    control.x += outline;
    control.y += outline;
    control.width = std::max(0.0F, control.width - outline * 2.0F);
    control.height = std::max(0.0F, control.height - outline * 2.0F);
    const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                     PLAINROOT_UI_TEXT_RTL;
    const float pad_left =
        plainroot::ui::widgets::styled_padding_internal(
            widget, 0, plainroot::ui::widgets::spacing_token_internal(
                context, PLAINROOT_UI_SPACE_4));
    const float pad_right =
        plainroot::ui::widgets::styled_padding_internal(
            widget, 2, plainroot::ui::widgets::spacing_token_internal(
                context, PLAINROOT_UI_SPACE_4));
    const float text_edge_inset = outline + (rtl ? pad_right : pad_left);
    const float text_width = std::max(0.0F,
        control.width - pad_left - pad_right -
        plainroot::ui::widgets::kDropdownIndicatorReserve);
    auto* text_layout = widget->text_layout;
    const auto* text_metrics = &widget->text_metrics;
    if (widget->text_metrics.advance_x > text_width &&
        widget->ellipsis_layout != nullptr) {
      text_layout = widget->ellipsis_layout;
      text_metrics = &widget->ellipsis_metrics;
    }
    const float text_left = control.x + (rtl
        ? pad_left + plainroot::ui::widgets::kDropdownIndicatorReserve
        : pad_left);
    plainroot_ui_rect_v1 text_clip{sizeof(text_clip), text_left, control.y,
        text_width, control.height};
    if (!emit_fill(PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3, control,
                   std::max(0.0F, widget_corner_radius(widget) - outline)))
      return false;
    const bool previous_has_clip = context->has_active_clip;
    const plainroot_ui_rect_v1 previous_clip = context->active_clip;
    if (previous_has_clip) {
      const float right = std::min(text_clip.x + text_clip.width,
                                   previous_clip.x + previous_clip.width);
      const float bottom = std::min(text_clip.y + text_clip.height,
                                    previous_clip.y + previous_clip.height);
      text_clip.x = std::max(text_clip.x, previous_clip.x);
      text_clip.y = std::max(text_clip.y, previous_clip.y);
      text_clip.width = std::max(0.0F, right - text_clip.x);
      text_clip.height = std::max(0.0F, bottom - text_clip.y);
    }
    context->has_active_clip = true;
    context->active_clip = text_clip;
    const bool text_emitted = emit_text_layout(
        context, widget, commands, PLAINROOT_UI_COLOR_ON_SURFACE_V3,
        text_layout, *text_metrics, text_edge_inset, true);
    context->has_active_clip = previous_has_clip;
    context->active_clip = previous_clip;
    if (!text_emitted) return false;
    const float center_x =
        plainroot::ui::widgets::text_direction_internal(widget) ==
                PLAINROOT_UI_TEXT_RTL
        ? control.x + plainroot::ui::widgets::styled_padding_internal(
              widget, 0, plainroot::ui::widgets::spacing_token_internal(
                  context, PLAINROOT_UI_SPACE_4))
        : control.x + control.width -
              plainroot::ui::widgets::styled_padding_internal(
                  widget, 2, plainroot::ui::widgets::spacing_token_internal(
                      context, PLAINROOT_UI_SPACE_4));
    const float center_y = control.y + control.height * 0.5F;
    for (int row = 0; row < 3; ++row) {
      const float width = static_cast<float>((3 - row) * 2);
      plainroot_ui_rect_v1 mark{sizeof(mark), center_x - width * 0.5F,
          center_y + static_cast<float>(row) * 2.0F - 2.0F,
          width, 1.5F};
      if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_ON_SURFACE_V3,
                          mark, 0.75F))
        return false;
    }
  } else if (widget->role == PLAINROOT_UI_WIDGET_CHIP) {
    const CommandClip clipping(context, widget->bounds);
    const bool selected = widget->chip_type == PLAINROOT_UI_CHIP_FILTER &&
                          widget->checked;
    const bool input = widget->chip_type == PLAINROOT_UI_CHIP_INPUT;
    const bool unselected_filter =
        widget->chip_type == PLAINROOT_UI_CHIP_FILTER && !selected;
    const bool outlined = widget->chip_type == PLAINROOT_UI_CHIP_ASSIST ||
        unselected_filter || input;
    const bool focused = context->focused == widget;
    const bool pressed = context->pressed == widget ||
                         context->keyboard_pressed == widget;
    const bool hovered = context->hovered == widget;
    const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                     PLAINROOT_UI_TEXT_RTL;
    const float outer = focused ? context->theme.focus_width : 0.0F;
    if (focused && !emit_button_focus_ring(
            context, commands, widget->bounds, widget_corner_radius(widget),
            outer))
      return false;
    plainroot_ui_rect_v1 face = widget->bounds;
    face.y += 4.0F;
    face.height = std::max(0.0F, face.height - 8.0F);
    if (outer > 0.0F) {
      face.x += outer;
      face.y += outer;
      face.width = std::max(0.0F, face.width - outer * 2.0F);
      face.height = std::max(0.0F, face.height - outer * 2.0F);
    }
    const float radius = std::min(8.0F, face.height * 0.5F);
    const uint32_t foreground = selected
        ? PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3
        : unselected_filter ? PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3
                            : PLAINROOT_UI_COLOR_ON_SURFACE_V3;
    const uint32_t background = selected
        ? PLAINROOT_UI_COLOR_SECONDARY_CONTAINER_V3
        : widget->chip_type == PLAINROOT_UI_CHIP_SUGGESTION
            ? PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3
            : PLAINROOT_UI_COLOR_SURFACE_V3;
    if (!unselected_filter && !emit_fill(background, face, radius)) return false;
    const float state_opacity = interaction_state_opacity(
        widget, pressed ? 0.10F : hovered ? 0.08F : 0.0F);
    if (state_opacity > 0.0F) {
      auto layer = context->semantic_colors[foreground];
      layer[3] = state_opacity;
      if (!emit_rectangle_rgba(context, commands, layer.data(), face, radius))
        return false;
    }
    const auto chip_style = plainroot::ui::widgets::resolve_style_internal_v2(
        widget);
    const uint32_t custom_border =
        PLAINROOT_UI_STYLE_BORDER_COLOR_ROLE_V2 |
        PLAINROOT_UI_STYLE_BORDER_WIDTH_V2;
    if (outlined && (chip_style.property_mask & custom_border) != custom_border) {
      const uint32_t outline_role = unselected_filter
          ? PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3
          : PLAINROOT_UI_COLOR_OUTLINE_V3;
      auto outline_color = context->semantic_colors[outline_role];
      if (!widget->enabled) outline_color[3] *= 0.12F;
      if (!emit_rounded_outline_1px_rgba(context, commands, face, radius,
                                         outline_color.data()))
        return false;
    }
    const float pad_left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, 12.0F);
    const float pad_right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, 12.0F);
    const bool show_check = selected && widget->chip_check_layout != nullptr;
    const float leading = show_check ? 26.0F : 0.0F;
    const float trailing = input ? 28.0F : 0.0F;
    const float text_inset = (rtl ? pad_right : pad_left) + leading + outer;
    const bool previous_has_clip = context->has_active_clip;
    const plainroot_ui_rect_v1 previous_clip = context->active_clip;
    plainroot_ui_rect_v1 text_clip{};
    text_clip.struct_size = sizeof(text_clip);
    text_clip.x = widget->bounds.x + outer + pad_left +
                  (rtl ? trailing : leading);
    text_clip.y = face.y;
    text_clip.width = std::max(
        0.0F, widget->bounds.width - outer * 2.0F - pad_left - pad_right -
                  leading - trailing);
    text_clip.height = face.height;
    if (previous_has_clip) {
      const float right = std::min(text_clip.x + text_clip.width,
                                   previous_clip.x + previous_clip.width);
      const float bottom = std::min(text_clip.y + text_clip.height,
                                    previous_clip.y + previous_clip.height);
      text_clip.x = std::max(text_clip.x, previous_clip.x);
      text_clip.y = std::max(text_clip.y, previous_clip.y);
      text_clip.width = std::max(0.0F, right - text_clip.x);
      text_clip.height = std::max(0.0F, bottom - text_clip.y);
    }
    context->has_active_clip = true;
    context->active_clip = text_clip;
    const bool text_emitted = emit_text_layout(
        context, widget, commands, foreground, widget->text_layout,
        widget->text_metrics, text_inset, rtl,
        widget->enabled ? 1.0F : 0.38F);
    context->has_active_clip = previous_has_clip;
    context->active_clip = previous_clip;
    if (!text_emitted)
      return false;
    if (show_check) {
      const float check_inset = (rtl ? pad_right : pad_left) + outer;
      if (!emit_text_layout(context, widget, commands,
                            PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3,
                            widget->chip_check_layout,
                            widget->chip_check_metrics, check_inset, rtl,
                            widget->enabled ? 1.0F : 0.38F))
        return false;
    }
    if (input && widget->chip_remove_layout != nullptr) {
      const float close_inset = rtl
          ? pad_left + trailing * 0.5F -
                widget->chip_remove_metrics.advance_x * 0.5F
          : widget->bounds.width - pad_right - trailing * 0.5F -
                widget->chip_remove_metrics.advance_x * 0.5F;
      if (!emit_text_layout(context, widget, commands, foreground,
                            widget->chip_remove_layout,
                            widget->chip_remove_metrics, close_inset, false,
                            widget->enabled ? 1.0F : 0.38F))
        return false;
    }
  } else if (widget->role == PLAINROOT_UI_WIDGET_BUTTON ||
             widget->role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON) {
    if (widget->fab_button) {
      const bool focused = context->focused == widget;
      const bool pressed = context->pressed == widget ||
                           context->keyboard_pressed == widget;
      const bool hovered = context->hovered == widget;
      const auto fab_style = plainroot::ui::widgets::resolve_style_internal(widget);
      float radius = widget->fab_large ? 28.0F : 16.0F;
      if ((fab_style.property_mask & PLAINROOT_UI_STYLE_CORNER_RADIUS) != 0)
        radius = fab_style.corner_radius;
      if (widget->enabled && !emit_card_shadow(context, commands,
                                                widget->bounds, radius,
                                                ElevationLevel::level3))
        return false;

      plainroot_ui_rect_v1 face = widget->bounds;
      float face_radius = radius;
      if (focused) {
        const float outer = std::max(2.0F, context->theme.focus_width);
        if (!emit_button_focus_ring(context, commands, widget->bounds,
                                    radius, outer))
          return false;
        face.x += outer;
        face.y += outer;
        face.width = std::max(0.0F, face.width - outer * 2.0F);
        face.height = std::max(0.0F, face.height - outer * 2.0F);
        face_radius = std::max(0.0F, radius - outer);
      }
      if (widget->enabled) {
        if (!emit_fill(PLAINROOT_UI_COLOR_PRIMARY_CONTAINER_V3, face,
                       face_radius))
          return false;
      } else {
        auto disabled_surface =
            context->semantic_colors[PLAINROOT_UI_COLOR_ON_SURFACE_V3];
        disabled_surface[3] = 0.12F;
        if (!emit_rectangle_rgba(context, commands, disabled_surface.data(),
                                 face, face_radius))
          return false;
      }

      const float state_opacity = interaction_state_opacity(
          widget, pressed ? 0.10F : hovered ? 0.08F : 0.0F);
      if (widget->enabled && state_opacity > 0.0F) {
        auto layer =
            context->semantic_colors[PLAINROOT_UI_COLOR_ON_PRIMARY_CONTAINER_V3];
        layer[3] = state_opacity;
        if (!emit_rectangle_rgba(context, commands, layer.data(), face,
                                 face_radius))
          return false;
      }

      const uint32_t foreground = widget->enabled
          ? PLAINROOT_UI_COLOR_ON_PRIMARY_CONTAINER_V3
          : PLAINROOT_UI_COLOR_ON_SURFACE_V3;
      const float content_opacity = widget->enabled ? 1.0F : 0.38F;
      const float face_x_offset = face.x - widget->bounds.x;
      if (widget->extended_fab) {
        const float label_width = widget->text_metrics.advance_x;
        const float icon_width = widget->fab_icon_layout == nullptr
            ? 0.0F : widget->fab_icon_size;
        const float gap = widget->fab_icon_layout == nullptr ? 0.0F : 8.0F;
        const float group_width = icon_width + gap + label_width;
        const float start = std::max(0.0F,
            (face.width - group_width) * 0.5F);
        const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                         PLAINROOT_UI_TEXT_RTL;
        if (widget->fab_icon_layout != nullptr) {
          const float icon_x = face_x_offset + start +
                               (rtl ? label_width + gap : 0.0F);
          if (!emit_text_layout(context, widget, commands, foreground,
                                widget->fab_icon_layout,
                                widget->fab_icon_metrics, icon_x, false,
                                content_opacity))
            return false;
        }
        const float label_x = face_x_offset + start +
            (rtl && icon_width > 0.0F ? 0.0F : icon_width + gap);
        if (!emit_text_layout(context, widget, commands, foreground,
                              widget->text_layout, widget->text_metrics,
                              label_x, false, content_opacity))
          return false;
      } else {
        const float x_offset = std::max(
            0.0F, face_x_offset +
                (face.width - widget->text_metrics.advance_x) * 0.5F);
        if (!emit_text_layout(context, widget, commands, foreground,
                              widget->text_layout, widget->text_metrics,
                              x_offset, false, content_opacity))
          return false;
      }
    } else if (widget->selection_tile) {
      const bool focused = widget->enabled && context->focused == widget;
      const bool pressed = context->pressed == widget ||
                           context->keyboard_pressed == widget;
      const bool hovered = context->hovered == widget;
      const float radius = widget_corner_radius(widget);
      if (focused && !emit_button_focus_ring(
              context, commands, widget->bounds, radius,
              std::max(2.0F, context->theme.focus_width)))
        return false;
      const uint32_t foreground = widget->checked
          ? PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3
          : PLAINROOT_UI_COLOR_ON_SURFACE_V3;
      if (widget->checked && !emit_fill(PLAINROOT_UI_COLOR_SECONDARY_CONTAINER_V3,
                                        widget->bounds, radius))
        return false;
      const float state_opacity = interaction_state_opacity(
          widget, pressed ? 0.10F : hovered ? 0.08F : 0.0F);
      if (state_opacity > 0.0F) {
        auto layer = context->semantic_colors[foreground];
        layer[3] = state_opacity;
        if (!emit_rectangle_rgba(context, commands, layer.data(), widget->bounds,
                                 radius))
          return false;
      }
      const bool stacked = widget->selection_tile_stacked;
      const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                       PLAINROOT_UI_TEXT_RTL;
      const float opacity = widget->enabled ? 1.0F : 0.38F;
      const float icon_width = widget->leading_icon_metrics.advance_x;
      const float icon_x = stacked
          ? std::max(0.0F, (widget->bounds.width - icon_width) * 0.5F)
          : (rtl ? std::max(0.0F, widget->bounds.width - 12.0F - icon_width)
                 : 12.0F);
      const float label_width = widget->text_metrics.advance_x;
      const float label_x = stacked
          ? std::max(8.0F, (widget->bounds.width - label_width) * 0.5F)
          : (rtl ? std::max(8.0F, widget->bounds.width - 42.0F - label_width)
                 : 42.0F);
      const float icon_y = stacked ? -19.0F : 0.0F;
      const float label_y = stacked ? 27.0F : 0.0F;
      {
        CommandClip clip(context, widget->bounds);
        if (widget->image_id) {
          const float size = stacked ? 44.0F : 24.0F;
          const plainroot_ui_rect_v1 viewport{sizeof(viewport),
              widget->bounds.x + (stacked ? (widget->bounds.width - size) * 0.5F :
                  rtl ? widget->bounds.width - size - 10.0F : 10.0F),
              widget->bounds.y + (widget->bounds.height - size) * 0.5F + icon_y, size, size};
          if (!emit_image(context, commands, widget, viewport, opacity)) return false;
        } else if (!emit_text_layout(context, widget, commands, foreground,
                              widget->leading_icon_layout,
                              widget->leading_icon_metrics, icon_x, false,
                              opacity, icon_y))
          return false;
      }
      plainroot_ui_rect_v1 label_clip = widget->bounds;
      if (stacked) {
        label_clip.x += 8.0F;
        label_clip.width = std::max(0.0F, label_clip.width - 16.0F);
      } else {
        label_clip.x += rtl ? 8.0F : 42.0F;
        label_clip.width = std::max(0.0F, label_clip.width - 50.0F);
      }
      CommandClip clip(context, label_clip);
      if (!emit_text_layout(context, widget, commands, foreground,
                            widget->text_layout, widget->text_metrics,
                            label_x, false, opacity, label_y))
        return false;
    } else if (widget->icon_button) {
      const bool focused = context->focused == widget;
      const bool selected = widget->toggle_icon_button && widget->checked;
      const bool pressed = context->pressed == widget ||
                           context->keyboard_pressed == widget;
      const bool hovered = context->hovered == widget;
      const float radius = widget->bounds.height * 0.5F;
      plainroot_ui_rect_v1 face = widget->bounds;
      if (focused) {
        const float outer = std::max(2.0F, context->theme.focus_width);
        if (!emit_button_focus_ring(context, commands, widget->bounds,
                                    radius, outer))
          return false;
        face.x += outer;
        face.y += outer;
        face.width = std::max(0.0F, face.width - outer * 2.0F);
        face.height = std::max(0.0F, face.height - outer * 2.0F);
      }
      const float face_radius = std::max(0.0F, face.height * 0.5F);
      const uint32_t foreground = selected
          ? PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3
          : PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3;
      if (selected && !emit_fill(PLAINROOT_UI_COLOR_SECONDARY_CONTAINER_V3,
                                 face, face_radius))
        return false;
      const float state_opacity = interaction_state_opacity(
          widget, pressed ? 0.10F : hovered ? 0.08F : 0.0F);
      if (state_opacity > 0.0F) {
        auto layer = context->semantic_colors[foreground];
        layer[3] = state_opacity;
        if (!emit_rectangle_rgba(context, commands, layer.data(), face,
                                 face_radius))
          return false;
      }
      const float icon_opacity = widget->enabled ? 1.0F : 0.38F;
      if (widget->image_id != 0) {
        const float size = std::min({widget->icon_size, face.width, face.height});
        const plainroot_ui_rect_v1 viewport{
            sizeof(viewport), face.x + (face.width - size) * 0.5F,
            face.y + (face.height - size) * 0.5F, size, size};
        if (!emit_image(context, commands, widget, viewport, icon_opacity))
          return false;
      } else {
        const float x_offset = std::max(
            0.0F, (widget->bounds.width - widget->text_metrics.advance_x) * 0.5F);
        if (!emit_text_layout(context, widget, commands, foreground,
                              widget->text_layout, widget->text_metrics,
                              x_offset, false, icon_opacity))
          return false;
      }
    } else {
    const bool text_button =
        widget->button_style == PLAINROOT_UI_BUTTON_STYLE_FLAT;
    const bool outlined = widget->button_style == PLAINROOT_UI_BUTTON_STYLE_OUTLINED;
    const bool elevated =
        widget->button_style == PLAINROOT_UI_BUTTON_STYLE_ELEVATED;
    const bool tonal =
        widget->button_style == PLAINROOT_UI_BUTTON_STYLE_FILLED_TONAL;
    const bool snackbar_action = widget->parent != nullptr &&
        widget->parent->role == PLAINROOT_UI_WIDGET_SNACKBAR;
    const uint32_t default_foreground = snackbar_action
        ? PLAINROOT_UI_COLOR_INVERSE_PRIMARY_V3
        : tonal
        ? PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3
        : (text_button || outlined || elevated
               ? PLAINROOT_UI_COLOR_PRIMARY_V3
               : PLAINROOT_UI_COLOR_ON_PRIMARY_V3);
    const uint32_t fill = tonal
        ? PLAINROOT_UI_COLOR_SECONDARY_CONTAINER_V3
        : elevated ? PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3
                   : PLAINROOT_UI_COLOR_PRIMARY_V3;
    const uint32_t active_foreground =
        (style.base.property_mask & PLAINROOT_UI_STYLE_TEXT_COLOR_ROLE) != 0
            ? style.base.text_color_role
            : default_foreground;
    const uint32_t foreground = widget->enabled
        ? active_foreground
        : static_cast<uint32_t>(PLAINROOT_UI_COLOR_ON_SURFACE_V3);
    const bool focused = widget->enabled && context->focused == widget;
    plainroot_ui_rect_v1 face = widget->bounds;
    float face_radius = widget_corner_radius(widget);
    if (widget->enabled && elevated && !focused &&
        !emit_raised_button_shadow(context, commands, widget->bounds,
                                   widget_corner_radius(widget)))
      return false;
    if (focused) {
      const float outer = std::max(2.0F, context->theme.focus_width);
      if (!emit_button_focus_ring(context, commands, widget->bounds,
                                  widget_corner_radius(widget), outer))
        return false;
      // A filled button can share the focus token's exact color. Leave a
      // gap so its focus indicator is distinct from the button surface.
      const bool matching_fill = !outlined && !text_button &&
          context->semantic_colors[fill] ==
              context->semantic_colors[PLAINROOT_UI_COLOR_FOCUS];
      const float inset = outer + (matching_fill ? 2.0F : 0.0F);
      face.x += inset;
      face.y += inset;
      face.width = std::max(0.0F, face.width - 2.0F * inset);
      face.height = std::max(0.0F, face.height - 2.0F * inset);
      face_radius = std::max(0.0F, face_radius - inset);
    }
    if (widget->enabled && !outlined && !text_button) {
      if (!emit_fill(fill, face, face_radius))
        return false;
      if (elevated &&
          !emit_dark_elevation_tint(context, commands, face, face_radius))
        return false;
    } else if (!widget->enabled && !outlined && !text_button) {
      auto disabled_container =
          context->semantic_colors[PLAINROOT_UI_COLOR_ON_SURFACE_V3];
      disabled_container[3] = 0.12F;
      if (!emit_rectangle_rgba(context, commands, disabled_container.data(),
                               face, face_radius))
        return false;
    }
    const bool pressed = context->pressed == widget ||
                         context->keyboard_pressed == widget;
    const bool hovered = context->hovered == widget;
    const float state_opacity = widget->enabled
        ? interaction_state_opacity(widget,
              pressed ? 0.10F : hovered ? 0.08F : 0.0F)
        : 0.0F;
    if (state_opacity > 0.0F) {
      auto layer = context->semantic_colors[active_foreground];
      layer[3] = state_opacity;
      plainroot_ui_rect_v1 layer_bounds = face;
      float layer_radius = face_radius;
      if (outlined) {
        const float inset = std::min(1.0F,
            std::min(face.width, face.height) * 0.5F);
        layer_bounds.x += inset;
        layer_bounds.y += inset;
        layer_bounds.width = std::max(0.0F, layer_bounds.width - inset * 2.0F);
        layer_bounds.height = std::max(0.0F, layer_bounds.height - inset * 2.0F);
        layer_radius = std::max(0.0F, layer_radius - inset);
      }
      if (!emit_rectangle_rgba(context, commands, layer.data(), layer_bounds,
                               layer_radius))
        return false;
    }
    if (outlined) {
      if (widget->enabled) {
        if (!emit_button_outline(context, commands, face, face_radius))
          return false;
      } else {
        auto disabled_outline =
            context->semantic_colors[PLAINROOT_UI_COLOR_ON_SURFACE_V3];
        disabled_outline[3] = 0.12F;
        if (!emit_rounded_outline_rgba(context, commands, face, face_radius,
                                       1.0F, disabled_outline.data()))
          return false;
      }
    }
    const float split_reserve = widget->role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON
        ? plainroot::ui::widgets::spacing_token_internal(
              context, PLAINROOT_UI_SPACE_6)
        : 0.0F;
    const float pad_left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, plainroot::ui::widgets::spacing_token_internal(
            context, PLAINROOT_UI_SPACE_6));
    const float pad_right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, plainroot::ui::widgets::spacing_token_internal(
            context, PLAINROOT_UI_SPACE_6));
    const bool split_rtl = widget->role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON &&
        plainroot::ui::widgets::text_direction_internal(widget) ==
            PLAINROOT_UI_TEXT_RTL;
    const float content_left = pad_left + (split_rtl ? split_reserve : 0.0F);
    const float content_right = pad_right + (!split_rtl ? split_reserve : 0.0F);
    const auto& content_metrics = widget->field_mode == 2
        ? widget->display_metrics : widget->text_metrics;
    const float text_width = std::abs(content_metrics.advance_x);
    const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                     PLAINROOT_UI_TEXT_RTL;
    const auto& icon_metrics = widget->leading_icon_metrics;
    const float icon_width = std::abs(icon_metrics.advance_x);
    const float icon_gap = icon_width > 0.0F && text_width > 0.0F
        ? plainroot::ui::widgets::spacing_token_internal(
              context, PLAINROOT_UI_SPACE_2)
        : 0.0F;
    const float group_width = text_width + icon_width + icon_gap;
    const float right_aligned = widget->bounds.width - content_right - group_width;
    float group_x = content_left;
    if (widget->button_text_alignment == PLAINROOT_UI_ALIGN_CENTER)
      group_x += std::max(0.0F, (right_aligned - content_left) * 0.5F);
    else if (widget->button_text_alignment == PLAINROOT_UI_ALIGN_START && rtl)
      group_x = right_aligned;
    else if (widget->button_text_alignment == PLAINROOT_UI_ALIGN_END && !rtl)
      group_x = std::max(content_left, right_aligned);
    const float text_x = rtl ? group_x : group_x + icon_width + icon_gap;
    const float icon_x = rtl ? group_x + text_width + icon_gap : group_x;
    const float content_opacity = widget->enabled ? 1.0F : 0.38F;
    {
      auto clip = face;
      clip.x = std::max(face.x, widget->bounds.x + content_left);
      const float right = std::min(face.x + face.width,
                                   widget->bounds.x + widget->bounds.width - content_right);
      clip.width = std::max(0.0F, right - clip.x);
      const CommandClip clipping(context, clip);
      if (!emit_text_layout(context, widget, commands, foreground,
                            widget->leading_icon_layout, icon_metrics,
                            icon_x, false, content_opacity))
        return false;
      if (!emit_text_layout(context, widget, commands, foreground, widget->text_layout,
                            widget->text_metrics, text_x, false, content_opacity))
        return false;
    }
    if (widget->role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON) {
      const CommandClip clipping(context, face);
      const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                       PLAINROOT_UI_TEXT_RTL;
      const float divider_x = rtl ? widget->bounds.x + 24.0F
          : widget->bounds.x + widget->bounds.width - 25.0F;
      plainroot_ui_rect_v1 divider{sizeof(divider), divider_x,
          widget->bounds.y + widget->bounds.height * 0.22F, 1.0F,
          widget->bounds.height * 0.56F};
      const float cy = widget->bounds.y + widget->bounds.height * 0.5F;
      plainroot_ui_rect_v1 chevron_left{sizeof(chevron_left),
          rtl ? divider_x - 17.0F : divider_x + 9.0F,
          cy - 1.5F, 5.0F, 1.5F};
      plainroot_ui_rect_v1 chevron_right{sizeof(chevron_right),
          rtl ? divider_x - 14.0F : divider_x + 12.0F,
          cy, 5.0F, 1.5F};
      if (!emit_rectangle(context, commands, foreground, divider, 0.0F) ||
          !emit_rectangle(context, commands, foreground, chevron_left, 0.75F) ||
          !emit_rectangle(context, commands, foreground, chevron_right, 0.75F))
        return false;
    }
    }
  } else if (widget->role == PLAINROOT_UI_WIDGET_LABEL) {
    if (!emit_label_text(context, widget, commands)) return false;
    if (context->focused == widget && !context->pointer_modality &&
        plainroot::ui::widgets::overflow_tooltip_needed(widget) &&
        !emit_button_focus_ring(context, commands, widget->bounds, 4.0F, 2.0F))
      return false;
  } else if (widget->role == PLAINROOT_UI_WIDGET_ICON) {
    const CommandClip clipping(context, widget->bounds);
    const float x_offset = std::max(
        0.0F, (widget->bounds.width - widget->text_metrics.advance_x) * 0.5F);
    if (!emit_text_layout(context, widget, commands, widget->color_role,
                          widget->text_layout, widget->text_metrics,
                          x_offset))
      return false;
  } else if (widget->role == PLAINROOT_UI_WIDGET_RICH_TEXT) {
    if (!emit_rich_text(context, widget, commands)) return false;
  } else if (widget->role == PLAINROOT_UI_WIDGET_IMAGE) {
    if (!emit_image(context, commands, widget, widget->bounds)) return false;
  } else if (widget->role == PLAINROOT_UI_WIDGET_TEXT_FIELD) {
    const bool invalid = widget->parent != nullptr &&
        widget->parent->role == PLAINROOT_UI_WIDGET_FORM_FIELD &&
        !widget->parent->form_error.empty();
    const bool focused = context->focused == widget;
    const float outline = focused ? std::max(2.0F, context->theme.focus_width)
                                  : 0.0F;
    plainroot_ui_rect_v1 field = widget->bounds;
    field.x += outline;
    field.y += outline;
    field.width = std::max(0.0F, field.width - 2.0F * outline);
    field.height = std::max(0.0F, field.height - 2.0F * outline);
    if (!emit_fill(PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3, field,
                   std::max(0.0F, widget_corner_radius(widget) - outline)))
      return false;
    if (invalid || focused) {
      const uint32_t outline_role = invalid
          ? static_cast<uint32_t>(PLAINROOT_UI_COLOR_ERROR_V3)
          : static_cast<uint32_t>(PLAINROOT_UI_COLOR_FOCUS);
      if (!emit_rounded_outline_rgba(
              context, commands, field, widget_corner_radius(widget),
              invalid && !focused ? 1.0F : outline,
              context->semantic_colors[outline_role].data()))
        return false;
    }
    const auto view = plainroot::ui::widgets::text_field_view_internal(widget);
    const CommandClip clipping(context, view.viewport);
    if (widget->text.empty()) {
      const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                       PLAINROOT_UI_TEXT_RTL;
      const float inset = rtl
          ? widget->bounds.x + widget->bounds.width - view.viewport.x - view.viewport.width
          : view.viewport.x - widget->bounds.x;
      if (!emit_text_layout(context, widget, commands,
                            PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
                            widget->placeholder_layout, widget->placeholder_metrics,
                            inset, true))
        return false;
    } else {
      const auto offset = [widget](size_t source) {
        return plainroot::ui::widgets::text_field_display_offset_internal(widget, source);
      };
      const auto spans = plainroot::ui::widgets::text_layout_selection_spans_internal(
          view.layout, offset(widget->text.size()),
          offset(std::min(widget->cursor, widget->selection_anchor)),
          offset(std::max(widget->cursor, widget->selection_anchor)));
      const float text_height = view.metrics.ascent + view.metrics.descent + view.metrics.line_gap;
      const float text_top = widget->bounds.y + (widget->bounds.height - text_height) * 0.5F;
      for (const auto& span : spans) {
        const plainroot_ui_rect_v1 selection{
            sizeof(selection), view.origin_x + span.first, view.viewport.y,
            std::max(1.0F, span.second - span.first), view.viewport.height};
        if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3, selection, 0.0F))
          return false;
      }
      if (!emit_text_at(context, widget, commands, view.layout, view.metrics,
                        PLAINROOT_UI_COLOR_ON_SURFACE_V3, view.origin_x, text_top) ||
          !emit_selected_text_overlay(context, widget, commands, view.layout,
              view.metrics, view.origin_x, text_top, view.metrics.ascent + view.metrics.descent, spans))
        return false;
    }
    if (focused) {
      auto caret = view.viewport;
      caret.width = std::min(view.viewport.width, std::max(1.0F, context->theme.focus_width));
      caret.x = std::clamp(plainroot::ui::widgets::text_field_caret_x_internal(widget, view),
                          view.viewport.x, view.viewport.x + view.viewport.width - caret.width);
      if (!emit_editing_caret(context, widget, commands, caret))
        return false;
    }
  } else if (widget->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
    const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                     PLAINROOT_UI_TEXT_RTL;
    if (plainroot::ui::widgets::ensure_text_area_line_number_layouts_internal(
            widget) != PLAINROOT_UI_RESULT_OK)
      return false;
    const float line_number_gutter =
        plainroot::ui::widgets::text_area_line_number_gutter_width_internal(
            widget);
    const float outline = context->focused == widget
        ? std::max(2.0F, context->theme.focus_width) : 0.0F;
    if (outline > 0.0F &&
        !emit_rectangle(context, commands, PLAINROOT_UI_COLOR_FOCUS,
                        widget->bounds, widget_corner_radius(widget)))
      return false;
    plainroot_ui_rect_v1 area = widget->bounds;
    area.x += outline;
    area.y += outline;
    area.width = std::max(0.0F, area.width - 2.0F * outline);
    area.height = std::max(0.0F, area.height - 2.0F * outline);
    if (!emit_fill(PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3, area,
                   std::max(0.0F, widget_corner_radius(widget) - outline)))
      return false;
    const float inset_left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, plainroot::ui::widgets::spacing_token_internal(
            context, PLAINROOT_UI_SPACE_2)) +
        (rtl ? plainroot::ui::widgets::kTextAreaScrollBarGutter : 0.0F);
    const float inset_top = plainroot::ui::widgets::styled_padding_internal(
        widget, 1, plainroot::ui::widgets::spacing_token_internal(
            context, PLAINROOT_UI_SPACE_2));
    const float inset_right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, plainroot::ui::widgets::spacing_token_internal(
            context, PLAINROOT_UI_SPACE_2)) +
        (rtl ? 0.0F : plainroot::ui::widgets::kTextAreaScrollBarGutter);
    const float inset_bottom = plainroot::ui::widgets::styled_padding_internal(
        widget, 3, plainroot::ui::widgets::spacing_token_internal(
            context, PLAINROOT_UI_SPACE_2));
    const float content_left = inset_left + (rtl ? 0.0F : line_number_gutter);
    const float content_right = inset_right + (rtl ? line_number_gutter : 0.0F);
    const plainroot_ui_rect_v1 text_clip{sizeof(text_clip), area.x + content_left,
        area.y + inset_top, std::max(0.0F, area.width - content_left - content_right),
        std::max(0.0F, area.height - inset_top - inset_bottom)};
    const float column = widget->text_area_wrap_column * widget->text_area_column_advance;
    if (column > 0.0F && column < text_clip.width) {
      const plainroot_ui_rect_v1 guide{sizeof(guide),
          text_clip.x + (rtl ? text_clip.width - column : column),
          text_clip.y, 1.0F, text_clip.height};
      if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3,
                          guide, 0.0F))
        return false;
    }
    const float line_number_padding = plainroot::ui::widgets::spacing_token_internal(
        context, PLAINROOT_UI_SPACE_2);
    const float line_number_x = rtl
        ? area.x + area.width - inset_right - line_number_gutter
        : area.x + inset_left;
    if (line_number_gutter > 0.0F) {
      plainroot_ui_rect_v1 divider{};
      divider.struct_size = sizeof(divider);
      divider.x = rtl ? line_number_x : line_number_x + line_number_gutter - 1.0F;
      divider.y = area.y + inset_top;
      divider.width = 1.0F;
      divider.height = std::max(0.0F, area.height - inset_top - inset_bottom);
      if (!emit_rectangle(context, commands,
                          PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3, divider, 0.0F))
        return false;
    }
    const auto& first = widget->text_lines.front();
    const float line_height = std::max(
        1.0F, first.metrics.ascent + first.metrics.descent + first.metrics.line_gap);
    const size_t selection_start =
        std::min(widget->cursor, widget->selection_anchor);
    const size_t selection_end =
        std::max(widget->cursor, widget->selection_anchor);
    const size_t first_line = std::min(widget->first_visible_line,
                                       widget->text_lines.size() - 1);
    const size_t last_line = std::min(
        widget->text_lines.size(),
        first_line + plainroot::ui::widgets::text_area_visible_rows_internal(widget));
    const size_t cursor_line =
        plainroot::ui::widgets::text_area_line_index_for_cursor_internal(widget, widget->cursor);
    for (size_t index = first_line; index < last_line; ++index) {
      auto& line = widget->text_lines[index];
      const float top = area.y + inset_top +
                        static_cast<float>(index - first_line) * line_height;
      if (line_number_gutter > 0.0F && !line.continuation) {
        const auto* line_number =
            plainroot::ui::widgets::text_area_line_number_layout_internal(
                widget, index);
        if (line_number == nullptr) return false;
        const float number_right = rtl
            ? line_number_x + line_number_gutter - line_number_padding
            : line_number_x + line_number_gutter - 1.0F -
                  line_number_padding;
        const float number_x = number_right - line_number->metrics.advance_x;
        if (!emit_text_at(context, widget, commands, line_number->layout,
                          line_number->metrics,
                          PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, number_x,
                          top, false))
          return false;
      }
      const CommandClip clip(context, text_clip);
      float x = area.x + content_left;
      if (rtl)
        x += std::max(0.0F, area.width - content_left - content_right -
                              line.metrics.advance_x);
      const size_t line_end = line.start + line.length;
      const size_t selected_begin = std::max(selection_start, line.start);
      const size_t selected_end = std::min(selection_end, line_end);
      const auto line_selection_spans = selected_begin < selected_end
          ? plainroot::ui::widgets::text_layout_selection_spans_internal(
                line.layout,
                plainroot::ui::widgets::text_line_display_length_internal(line),
                plainroot::ui::widgets::text_line_source_to_display_internal(
                    line, selected_begin - line.start),
                plainroot::ui::widgets::text_line_source_to_display_internal(
                    line, selected_end - line.start))
          : std::vector<std::pair<float, float>>{};
      for (const auto& span : line_selection_spans) {
        plainroot_ui_rect_v1 selection{sizeof(selection),
            x + span.first, top, std::max(1.0F, span.second - span.first),
            line_height};
        if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3,
                            selection, 0.0F))
          return false;
      }
      if (widget->text.empty() && index == 0 &&
          widget->placeholder_layout != nullptr) {
        if (!emit_text_at(context, widget, commands, widget->placeholder_layout,
                          widget->placeholder_metrics,
                          PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, x, top))
          return false;
      } else if (!emit_text_area_line(context, widget, commands, line, x, top)) {
        return false;
      }
      if (!widget->text.empty() &&
          !emit_selected_text_overlay(context, widget, commands, line.layout,
                                      line.metrics, x, top, line_height,
                                      line_selection_spans))
        return false;
      if (context->focused == widget && index == cursor_line) {
        const size_t local = widget->cursor - line.start;
        plainroot_render_text_caret_stop_v1 caret_stop{};
        caret_stop.struct_size = sizeof(caret_stop);
        const float caret_offset =
            plainroot::ui::widgets::text_line_caret_stop_internal(
                &line, local, widget->cursor_affinity, &caret_stop)
                ? caret_stop.x
                : plainroot::ui::widgets::text_layout_cursor_x_internal(
                      line.layout, local, line.length,
                      widget->cursor_affinity);
        plainroot_ui_rect_v1 caret{};
        caret.struct_size = sizeof(caret);
        caret.width = std::max(1.0F, context->theme.focus_width);
        caret.x = std::clamp(x + caret_offset, text_clip.x,
            text_clip.x + std::max(0.0F, text_clip.width - caret.width));
        caret.y = top;
        caret.height = line_height;
        if (!emit_editing_caret(context, widget, commands, caret))
          return false;
      }
    }
    const float text_thumb_height =
        plainroot::ui::widgets::text_area_thumb_height_internal(widget);
    if (text_thumb_height > 0.0F) {
      const float track_width = 8.0F;
      const float track_x = rtl ? widget->bounds.x + 2.0F
          : widget->bounds.x + widget->bounds.width - 10.0F;
      plainroot_ui_rect_v1 track{sizeof(track), track_x,
          widget->bounds.y + plainroot::ui::widgets::kScrollBarEndMargin,
          track_width, std::max(0.0F, widget->bounds.height -
              2.0F * plainroot::ui::widgets::kScrollBarEndMargin)};
      plainroot_ui_rect_v1 thumb{sizeof(thumb), track_x,
          plainroot::ui::widgets::text_area_thumb_top_internal(widget),
          track_width, text_thumb_height};
      if (!emit_rectangle(context, commands,
                          PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3, track, 4.0F) ||
          !emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3,
                          thumb, 4.0F))
        return false;
    }
  } else if (widget->role == PLAINROOT_UI_WIDGET_SWITCH) {
    const float track_width = plainroot::ui::material::kSwitchTrackWidth;
    const float track_height = plainroot::ui::material::kSwitchTrackHeight;
    const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                     PLAINROOT_UI_TEXT_RTL;
    const float pad_left = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, 0.0F);
    const float pad_right = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, 0.0F);
    const float x = rtl
        ? widget->bounds.x + widget->bounds.width - pad_right - track_width
        : widget->bounds.x + pad_left;
    const float pad_top = plainroot::ui::widgets::styled_padding_internal(
        widget, 1, 0.0F);
    const float pad_bottom = plainroot::ui::widgets::styled_padding_internal(
        widget, 3, 0.0F);
    const float content_height = std::max(0.0F,
        widget->bounds.height - pad_top - pad_bottom);
    const float y = widget->bounds.y + pad_top +
        std::max(0.0F, (content_height - track_height) * 0.5F);
    plainroot_ui_rect_v1 track{sizeof(track), x, y, track_width, track_height};
    if (context->focused == widget &&
        !emit_rectangle(context, commands, PLAINROOT_UI_COLOR_FOCUS,
                        widget->bounds, widget_corner_radius(widget)))
      return false;
    if (!emit_fill(
            widget->checked ? PLAINROOT_UI_COLOR_PRIMARY_V3
                            : PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3,
            track, track_height * 0.5F))
      return false;
    const float state_opacity = interaction_state_opacity(
        widget, context->pressed == widget ||
                        context->keyboard_pressed == widget
                    ? 0.10F
                    : context->hovered == widget ? 0.08F : 0.0F);
    if (state_opacity > 0.0F) {
      auto layer = context->semantic_colors[
          widget->checked ? PLAINROOT_UI_COLOR_ON_PRIMARY_V3
                          : PLAINROOT_UI_COLOR_ON_SURFACE_V3];
      layer[3] = state_opacity;
      if (!emit_rectangle_rgba(context, commands, layer.data(), track,
                               track_height * 0.5F))
        return false;
    }
    const float knob_size = 24.0F;
    const float knob_inset = (track_height - knob_size) * 0.5F;
    const bool knob_at_right = widget->checked != rtl;
    plainroot_ui_rect_v1 knob{sizeof(knob),
        x + (knob_at_right ? track_width - knob_size - knob_inset
                           : knob_inset),
        y + knob_inset, knob_size, knob_size};
    if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_ON_PRIMARY_V3,
                        knob, knob_size * 0.5F) ||
        !emit_text(context, widget, commands, PLAINROOT_UI_COLOR_ON_SURFACE_V3,
                   (rtl ? pad_right : pad_left) + track_width +
                       plainroot::ui::widgets::spacing_token_internal(
                           context, PLAINROOT_UI_SPACE_3),
                   true))
      return false;
  } else if (widget->role == PLAINROOT_UI_WIDGET_SLIDER) {
    const float label_height = widget->text_metrics.ascent +
                               widget->text_metrics.descent;
    const float label_x =
        plainroot::ui::widgets::text_direction_internal(widget) ==
                PLAINROOT_UI_TEXT_RTL
        ? widget->bounds.x + widget->bounds.width -
              plainroot::ui::widgets::styled_padding_internal(widget, 2, 0.0F) -
              widget->text_metrics.advance_x
        : widget->bounds.x + plainroot::ui::widgets::styled_padding_internal(
              widget, 0, 0.0F);
    if (!emit_text_at(context, widget, commands, widget->text_layout,
                      widget->text_metrics, PLAINROOT_UI_COLOR_ON_SURFACE_V3,
                      label_x, widget->bounds.y +
                          plainroot::ui::widgets::styled_padding_internal(
                              widget, 1, 0.0F) + 2.0F))
      return false;
    const float left = widget->bounds.x + plainroot::ui::widgets::styled_padding_internal(
        widget, 0, 0.0F) + 10.0F;
    const float right_padding = plainroot::ui::widgets::styled_padding_internal(
        widget, 2, 0.0F);
    const float width = std::max(0.0F, widget->bounds.x + widget->bounds.width -
        right_padding - 10.0F - left);
    const float track_height = 4.0F;
    const float y = widget->bounds.y +
        plainroot::ui::widgets::styled_padding_internal(widget, 1, 0.0F) +
        label_height +
        (plainroot::ui::material::kSliderTargetHeight - track_height) * 0.5F;
    const float ratio = static_cast<float>(std::clamp(
        (widget->range_value - widget->range_minimum) /
            (widget->range_maximum - widget->range_minimum),
        0.0, 1.0));
    plainroot_ui_rect_v1 track{sizeof(track), left, y, width, 4.0F};
    if (!emit_fill(PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3, track, 2.0F))
      return false;
    track.width *= ratio;
    if (track.width > 0.0F &&
        !emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3,
                        track, 2.0F))
      return false;
    constexpr float thumb_size = 20.0F;
    plainroot_ui_rect_v1 thumb{sizeof(thumb),
        left + width * ratio - thumb_size * 0.5F,
        y - (thumb_size - track_height) * 0.5F, thumb_size, thumb_size};
    if (context->focused == widget &&
        !emit_rectangle(context, commands, PLAINROOT_UI_COLOR_FOCUS,
                        thumb, thumb_size * 0.5F))
      return false;
    if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3,
                        thumb, thumb_size * 0.5F))
      return false;
  } else if (widget->role == PLAINROOT_UI_WIDGET_NUMBER_STEPPER) {
    const float label_x =
        plainroot::ui::widgets::text_direction_internal(widget) ==
                PLAINROOT_UI_TEXT_RTL
        ? widget->bounds.x + widget->bounds.width -
              plainroot::ui::widgets::styled_padding_internal(widget, 2, 0.0F) -
              widget->text_metrics.advance_x
        : widget->bounds.x + plainroot::ui::widgets::styled_padding_internal(
              widget, 0, 0.0F);
    if (!emit_text_at(context, widget, commands, widget->text_layout,
                      widget->text_metrics, PLAINROOT_UI_COLOR_ON_SURFACE_V3,
                      label_x, widget->bounds.y +
                          plainroot::ui::widgets::styled_padding_internal(
                              widget, 1, 0.0F) + 2.0F))
      return false;
    const float side = plainroot::ui::material::kStepperButtonSize;
    const float row_y = widget->bounds.y + plainroot::ui::widgets::styled_padding_internal(
            widget, 1, 0.0F) + widget->text_metrics.ascent +
        widget->text_metrics.descent + plainroot::ui::widgets::spacing_token_internal(
            context, PLAINROOT_UI_SPACE_2);
    plainroot_ui_rect_v1 decrement{sizeof(decrement), widget->bounds.x,
        row_y, side, side};
    plainroot_ui_rect_v1 increment = decrement;
    increment.x = widget->bounds.x + widget->bounds.width -
        plainroot::ui::widgets::styled_padding_internal(widget, 2, 0.0F) - side;
    decrement.x += plainroot::ui::widgets::styled_padding_internal(
        widget, 0, 0.0F);
    const float value_slot_left = decrement.x + decrement.width;
    const float value_slot_width = std::max(0.0F,
        increment.x - value_slot_left);
    const float value_text_height = widget->range_display_metrics.ascent +
                                    widget->range_display_metrics.descent;
    const float value_x = value_slot_left + std::max(0.0F,
        (value_slot_width - widget->range_display_metrics.advance_x) * 0.5F);
    const float value_y = row_y + std::max(0.0F,
        (side - value_text_height) * 0.5F);
    if (!emit_fill(PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3, decrement,
                   widget_corner_radius(widget)) ||
        !emit_fill(PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3, increment,
                   widget_corner_radius(widget)) ||
        !emit_text_at(context, widget, commands, widget->range_display_layout,
                      widget->range_display_metrics,
                      PLAINROOT_UI_COLOR_ON_SURFACE_V3,
                      value_x, value_y))
      return false;
    const float center_y = row_y + side * 0.5F;
    plainroot_ui_rect_v1 minus{sizeof(minus), decrement.x + side * 0.28F,
        center_y - 1.0F, side * 0.44F, 2.0F};
    plainroot_ui_rect_v1 plus_h = minus;
    plus_h.x = increment.x + side * 0.28F;
    plainroot_ui_rect_v1 plus_v{sizeof(plus_v), increment.x + side * 0.5F - 1.0F,
        center_y - side * 0.22F, 2.0F, side * 0.44F};
    if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_ON_SURFACE_V3,
                        minus, 0.0F) ||
        !emit_rectangle(context, commands, PLAINROOT_UI_COLOR_ON_SURFACE_V3,
                        plus_h, 0.0F) ||
        !emit_rectangle(context, commands, PLAINROOT_UI_COLOR_ON_SURFACE_V3,
                        plus_v, 0.0F))
      return false;
  } else if (widget->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION) {
    const bool selected = widget->parent != nullptr &&
        widget->parent->has_selected_value &&
        widget->parent->selected_value == widget->radio_value;
    const bool focused = context->focused == widget;
    const uint32_t fill = fill_role(selected ? PLAINROOT_UI_COLOR_PRIMARY_V3
                                             : PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3);
    if (focused) {
      if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3,
                          widget->bounds, widget_corner_radius(widget)))
        return false;
      plainroot_ui_rect_v1 inner = widget->bounds;
      inner.x += context->theme.focus_width;
      inner.y += context->theme.focus_width;
      inner.width = std::max(0.0F,
          inner.width - 2.0F * context->theme.focus_width);
      inner.height = std::max(0.0F,
          inner.height - 2.0F * context->theme.focus_width);
      if (!emit_rectangle(context, commands, fill, inner,
                          std::max(0.0F, widget_corner_radius(widget) -
                                              context->theme.focus_width)))
        return false;
    } else if (!emit_rectangle(context, commands, fill, widget->bounds,
                               widget_corner_radius(widget))) {
      return false;
    }
    const uint32_t foreground = selected ? PLAINROOT_UI_COLOR_ON_PRIMARY_V3
                                         : PLAINROOT_UI_COLOR_ON_SURFACE_V3;
    const bool has_icon = widget->leading_icon_layout != nullptr;
    const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                     PLAINROOT_UI_TEXT_RTL;
    const float spacing = plainroot::ui::widgets::spacing_token_internal(
        context, has_icon ? PLAINROOT_UI_SPACE_2 : PLAINROOT_UI_SPACE_4);
    const float padding = plainroot::ui::widgets::styled_padding_internal(
        widget, has_icon && rtl ? 2 : 0, spacing);
    const float label_offset = has_icon
        ? widget->leading_icon_metrics.advance_x + spacing : 0.0F;
    if (has_icon && !emit_text_layout(context, widget, commands, foreground,
                            widget->leading_icon_layout, widget->leading_icon_metrics,
                            padding, true))
      return false;
    if (!emit_text(context, widget, commands, foreground, padding + label_offset, true))
      return false;
  } else if (widget->role == PLAINROOT_UI_WIDGET_MENU_ITEM) {
    const CommandClip clipping(context, widget->bounds);
    const bool hovered = context->hovered == widget;
    const bool focused = context->focused == widget;
    const bool pressed = context->pressed == widget ||
                         context->keyboard_pressed == widget;
    const float opacity = interaction_state_opacity(
        widget, pressed ? 0.10F : (hovered || focused) ? 0.08F : 0.0F);
    if (opacity > 0.0F) {
      auto layer = context->semantic_colors[PLAINROOT_UI_COLOR_ON_SURFACE_V3];
      layer[3] = opacity;
      if (!emit_rectangle_rgba(context, commands, layer.data(), widget->bounds,
                               widget_corner_radius(widget)))
        return false;
    }
    const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                     PLAINROOT_UI_TEXT_RTL;
    const float center_x = rtl ? widget->bounds.x + widget->bounds.width - 20.0F
                               : widget->bounds.x + 20.0F;
    const float center_y = widget->bounds.y + widget->bounds.height * 0.5F;
    if (widget->menu_item_check && widget->checked &&
        !emit_menu_checkmark(context, commands, center_x, center_y, widget->enabled))
      return false;
    if (widget->menu_item_radio) {
      const plainroot_ui_rect_v1 outer{
          sizeof(outer), center_x - 8.0F, center_y - 8.0F, 16.0F, 16.0F};
      if (!emit_rectangle(context, commands,
              widget->menu_item_selected ? PLAINROOT_UI_COLOR_PRIMARY_V3
                                          : PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
              outer, 8.0F))
        return false;
      const plainroot_ui_rect_v1 inner{
          sizeof(inner), center_x - 6.0F, center_y - 6.0F, 12.0F, 12.0F};
      if (!emit_rectangle(context, commands,
                          PLAINROOT_UI_COLOR_SURFACE_CONTAINER_V3, inner,
                          6.0F))
        return false;
      if (widget->menu_item_selected) {
        const plainroot_ui_rect_v1 dot{
            sizeof(dot), center_x - 3.0F, center_y - 3.0F, 6.0F, 6.0F};
        if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3,
                            dot, 3.0F))
          return false;
      }
    }
    {
      const float trailing = widget->menu_submenu != nullptr ? 36.0F : 12.0F;
      auto clip = widget->bounds;
      clip.x += rtl ? trailing : widget->padding_left;
      clip.width = std::max(0.0F, clip.width - widget->padding_left - trailing);
      const CommandClip text_clip(context, clip);
      if (!emit_text_layout(context, widget, commands,
              PLAINROOT_UI_COLOR_ON_SURFACE_V3, widget->text_layout,
              widget->text_metrics, widget->padding_left, true,
              widget->enabled ? 1.0F : 0.38F))
        return false;
    }
    if (widget->menu_submenu != nullptr &&
        !emit_menu_chevron(context, commands, widget, rtl))
      return false;
  } else if (widget->role == PLAINROOT_UI_WIDGET_MENU_SEPARATOR) {
    plainroot_ui_rect_v1 line{sizeof(line), widget->bounds.x + 8.0F,
        widget->bounds.y + widget->bounds.height * 0.5F,
        std::max(0.0F, widget->bounds.width - 16.0F), 1.0F};
    if (!emit_rectangle(context, commands,
                        PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3, line, 0.0F))
      return false;
  } else if (widget->role == PLAINROOT_UI_WIDGET_LIST_BOX_OPTION) {
    const CommandClip clipping(context, widget->bounds);
    const bool selected = widget->parent != nullptr &&
        widget->parent->has_selected_value &&
        widget->parent->selected_value == widget->radio_value;
    const bool focused = context->focused == widget;
    const bool hovered = context->hovered == widget;
    const bool pressed = context->pressed == widget ||
                         context->keyboard_pressed == widget;
    const bool compact_navigation = widget->navigation_drawer_item &&
        widget->parent != nullptr &&
        widget->parent->navigation_drawer_compact;
    const float radius = widget->navigation_drawer_item
        ? std::min(28.0F, widget->bounds.height * 0.5F)
        : widget_corner_radius(widget);
    if (widget->navigation_drawer_item) {
      if (selected) {
        plainroot_ui_rect_v1 indicator = widget->bounds;
        float indicator_radius = radius;
        if (compact_navigation) {
          indicator.x += (indicator.width - 56.0F) * 0.5F;
          indicator.y += 4.0F;
          indicator.width = 56.0F;
          indicator.height = 32.0F;
          indicator_radius = 16.0F;
        }
        if (!emit_fill(PLAINROOT_UI_COLOR_SECONDARY_CONTAINER_V3,
                       indicator, indicator_radius))
          return false;
      }
      if ((hovered || pressed) && widget->enabled) {
        const uint32_t state_role = selected
            ? PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3
            : PLAINROOT_UI_COLOR_ON_SURFACE_V3;
        auto state_layer = context->semantic_colors[state_role];
        state_layer[3] = interaction_state_opacity(
            widget, pressed ? 0.10F : 0.08F);
        if (!emit_rectangle_rgba(context, commands, state_layer.data(),
                                 widget->bounds, radius))
          return false;
      }
      if (focused &&
          !emit_button_focus_ring(context, commands, widget->bounds, radius,
                                  std::max(2.0F,
                                      context->theme.focus_width)))
        return false;
    } else {
      if (selected && !emit_fill(PLAINROOT_UI_COLOR_PRIMARY_V3, widget->bounds,
                                radius))
        return false;
      const uint32_t outline = selected
          ? static_cast<uint32_t>(PLAINROOT_UI_COLOR_ON_PRIMARY_V3)
          : static_cast<uint32_t>(PLAINROOT_UI_COLOR_FOCUS);
      if (focused && !emit_rounded_outline_rgba(
                         context, commands, widget->bounds, radius,
                         context->theme.focus_width,
                         context->semantic_colors[outline].data()))
        return false;
    }
    const uint32_t foreground = widget->navigation_drawer_item
        ? (selected ? PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3
                    : PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3)
        : (selected ? PLAINROOT_UI_COLOR_ON_PRIMARY_V3
                    : PLAINROOT_UI_COLOR_ON_SURFACE_V3);
    const float drawer_padding = plainroot::ui::widgets::styled_padding_internal(
        widget, 0, 16.0F);
    if (compact_navigation) {
      if (widget->leading_icon_layout != nullptr &&
          !emit_text_layout(context, widget, commands, foreground,
                            widget->leading_icon_layout,
                            widget->leading_icon_metrics,
                            (widget->bounds.width - 24.0F) * 0.5F, false,
                            1.0F, -16.0F))
        return false;
      const bool previous_has_clip = context->has_active_clip;
      const plainroot_ui_rect_v1 previous_clip = context->active_clip;
      if (previous_has_clip) {
        const float right = std::min(widget->bounds.x + widget->bounds.width,
                                     previous_clip.x + previous_clip.width);
        const float bottom = std::min(widget->bounds.y + widget->bounds.height,
                                      previous_clip.y + previous_clip.height);
        context->active_clip.x = std::max(widget->bounds.x, previous_clip.x);
        context->active_clip.y = std::max(widget->bounds.y, previous_clip.y);
        context->active_clip.width = std::max(0.0F, right - context->active_clip.x);
        context->active_clip.height = std::max(0.0F, bottom - context->active_clip.y);
      } else {
        context->active_clip = widget->bounds;
        context->has_active_clip = true;
      }
      const bool emitted_label = emit_text_layout(
          context, widget, commands, foreground, widget->text_layout,
          widget->text_metrics,
          (widget->bounds.width - widget->text_metrics.advance_x) * 0.5F,
          false, 1.0F, 12.0F);
      context->has_active_clip = previous_has_clip;
      context->active_clip = previous_clip;
      if (!emitted_label) return false;
      return true;
    }
    const float label_offset = widget->leading_icon_layout != nullptr
        ? drawer_padding + 36.0F : drawer_padding;
    if (widget->leading_icon_layout != nullptr &&
        !emit_text_layout(context, widget, commands, foreground,
                          widget->leading_icon_layout,
                          widget->leading_icon_metrics,
                          drawer_padding, true))
      return false;
    if (!emit_text(context, widget, commands, foreground,
                   widget->navigation_drawer_item
                       ? label_offset
                       : plainroot::ui::widgets::styled_padding_internal(
                             widget, 0,
                             plainroot::ui::widgets::spacing_token_internal(
                                 context, PLAINROOT_UI_SPACE_4)), true))
      return false;
  } else if (widget->role == PLAINROOT_UI_WIDGET_CHECKBOX ||
             widget->role == PLAINROOT_UI_WIDGET_RADIO_BUTTON) {
    const bool radio = widget->role == PLAINROOT_UI_WIDGET_RADIO_BUTTON;
    const float side = radio ? plainroot::ui::material::kRadioSize
                             : plainroot::ui::material::kCheckboxSize;
    const float pad_top = plainroot::ui::widgets::styled_padding_internal(
        widget, 1, 0.0F);
    const float pad_bottom = plainroot::ui::widgets::styled_padding_internal(
        widget, 3, 0.0F);
    const float content_height = std::max(0.0F,
        widget->bounds.height - pad_top - pad_bottom);
    const float y = widget->bounds.y + pad_top +
        std::max(0.0F, (content_height - side) * 0.5F);
    plainroot_ui_rect_v1 indicator{};
    indicator.struct_size = sizeof(indicator);
    indicator.x = plainroot::ui::widgets::text_direction_internal(widget) ==
                          PLAINROOT_UI_TEXT_RTL
        ? widget->bounds.x + widget->bounds.width -
              plainroot::ui::widgets::styled_padding_internal(widget, 2, 0.0F) -
              side
        : widget->bounds.x + plainroot::ui::widgets::styled_padding_internal(
              widget, 0, 0.0F);
    indicator.y = y;
    indicator.width = side;
    indicator.height = side;
    if (context->focused == widget) {
      plainroot_ui_rect_v1 focus = indicator;
      const float outer = context->theme.focus_width;
      focus.x -= outer;
      focus.y -= outer;
      focus.width += 2.0F * outer;
      focus.height += 2.0F * outer;
      if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3,
                          focus, radio ? (side + 2.0F * outer) * 0.5F
                                       : widget_corner_radius(widget)))
        return false;
    }
    const bool selected = radio
        ? widget->parent != nullptr && widget->parent->has_selected_value &&
              widget->parent->selected_value == widget->radio_value
        : widget->checked;
    const uint32_t role = selected
        ? static_cast<uint32_t>(PLAINROOT_UI_COLOR_PRIMARY_V3)
        : fill_role(PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3);
    if (!emit_rectangle(context, commands, role, indicator,
                        radio ? side * 0.5F : widget_corner_radius(widget)))
      return false;
    const float state_opacity = interaction_state_opacity(
        widget, context->pressed == widget ||
                        context->keyboard_pressed == widget
                    ? 0.10F
                    : context->hovered == widget ? 0.08F : 0.0F);
    if (state_opacity > 0.0F) {
      auto layer = context->semantic_colors[
          selected ? PLAINROOT_UI_COLOR_ON_PRIMARY_V3
                   : PLAINROOT_UI_COLOR_ON_SURFACE_V3];
      layer[3] = state_opacity;
      if (!emit_rectangle_rgba(context, commands, layer.data(), indicator,
                               radio ? side * 0.5F
                                     : widget_corner_radius(widget)))
        return false;
    }
    if (selected) {
      indicator.x += side * 0.28F;
      indicator.y += side * 0.28F;
      indicator.width = side * 0.44F;
      indicator.height = side * 0.44F;
      if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_ON_PRIMARY_V3,
                          indicator, radio ? side * 0.22F : 1.0F))
        return false;
    }
    const float label_edge_inset =
        plainroot::ui::widgets::text_direction_internal(widget) ==
                PLAINROOT_UI_TEXT_RTL
        ? plainroot::ui::widgets::styled_padding_internal(widget, 2, 0.0F) + side +
              plainroot::ui::widgets::spacing_token_internal(
                  context, PLAINROOT_UI_SPACE_3)
        : plainroot::ui::widgets::styled_padding_internal(widget, 0, 0.0F) + side +
              plainroot::ui::widgets::spacing_token_internal(
                  context, PLAINROOT_UI_SPACE_3);
    if (!emit_text(context, widget, commands, PLAINROOT_UI_COLOR_ON_SURFACE_V3,
                   label_edge_inset, true))
      return false;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_TABS &&
      !widget->children.empty()) {
    const float header_height = std::min(
        widget->bounds.height,
        plainroot::ui::widgets::tabs_header_height_internal(widget));
    const float tab_width = widget->bounds.width /
                            static_cast<float>(widget->children.size());
    const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                     PLAINROOT_UI_TEXT_RTL;
    for (size_t index = 0; index < widget->children.size(); ++index) {
      const auto tab_bounds = plainroot::ui::widgets::tab_header_bounds_internal(widget, index);
      const float left = tab_bounds.x;
      const bool selected = index == widget->active_index;
      if (!emit_fill(
              selected ? PLAINROOT_UI_COLOR_PRIMARY_V3
                       : PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3,
              tab_bounds, widget_corner_radius(widget)))
        return false;
      auto* page = widget->children[index];
      const bool label_overflows = page->text_metrics.advance_x >
          std::max(0.0F, tab_bounds.width - 32.0F);
      auto* label_layout = label_overflows ? page->ellipsis_layout
                                           : page->text_layout;
      const auto& label_metrics = label_overflows
          ? page->ellipsis_metrics : page->text_metrics;
      const float label_width = label_metrics.advance_x;
      const float label_height = label_metrics.ascent +
                                 label_metrics.descent;
      const float text_x = left + std::max(0.0F,
          (tab_bounds.width - label_width) * 0.5F);
      const float text_y = widget->bounds.y +
          std::max(0.0F, (header_height - label_height) * 0.5F);
      const bool previous_has_clip = context->has_active_clip;
      const plainroot_ui_rect_v1 previous_clip = context->active_clip;
      plainroot_ui_rect_v1 label_clip = tab_bounds;
      if (previous_has_clip) {
        const float right = std::min(label_clip.x + label_clip.width,
                                     previous_clip.x + previous_clip.width);
        const float bottom = std::min(label_clip.y + label_clip.height,
                                      previous_clip.y + previous_clip.height);
        label_clip.x = std::max(label_clip.x, previous_clip.x);
        label_clip.y = std::max(label_clip.y, previous_clip.y);
        label_clip.width = std::max(0.0F, right - label_clip.x);
        label_clip.height = std::max(0.0F, bottom - label_clip.y);
      }
      context->has_active_clip = true;
      context->active_clip = label_clip;
      const bool label_emitted = emit_text_at(
          context, page, commands, label_layout, label_metrics,
          selected ? PLAINROOT_UI_COLOR_ON_PRIMARY_V3
                   : PLAINROOT_UI_COLOR_ON_SURFACE_V3,
          text_x, text_y);
      context->has_active_clip = previous_has_clip;
      context->active_clip = previous_clip;
      if (!label_emitted)
        return false;
    }
    const float indicator_position = std::clamp(
        widget->tab_indicator_initialized
        ? widget->tab_indicator_motion.value
        : static_cast<float>(widget->active_index), 0.0F,
        static_cast<float>(widget->children.size() - 1));
    const float indicator_width = std::min(64.0F, tab_width * 0.4F);
    const float visual_indicator_position = rtl
        ? static_cast<float>(widget->children.size() - 1) - indicator_position
        : indicator_position;
    const float indicator_x = widget->bounds.x +
        (visual_indicator_position + 0.5F) * tab_width - indicator_width * 0.5F;
    const float indicator_height = std::min(3.0F, header_height);
    const plainroot_ui_rect_v1 indicator{
        sizeof(indicator), indicator_x,
        widget->bounds.y + header_height - indicator_height,
        indicator_width, indicator_height};
    if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3,
                        indicator, indicator_height * 0.5F))
      return false;
    if (context->focused == widget) {
      const float focus = std::max(1.0F, context->theme.focus_width);
      const plainroot_ui_rect_v1 edges[] = {
          {sizeof(plainroot_ui_rect_v1), widget->bounds.x, widget->bounds.y,
           widget->bounds.width, focus},
          {sizeof(plainroot_ui_rect_v1), widget->bounds.x,
           widget->bounds.y + header_height - focus, widget->bounds.width,
           focus},
          {sizeof(plainroot_ui_rect_v1), widget->bounds.x, widget->bounds.y,
           focus, header_height},
          {sizeof(plainroot_ui_rect_v1), widget->bounds.x + widget->bounds.width -
               focus, widget->bounds.y, focus, header_height},
      };
      for (const auto& edge : edges)
        if (!emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3, edge,
                            0.0F))
          return false;
    }
  }
  if (!emit_custom_render()) return false;
  if ((widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
       widget->role == PLAINROOT_UI_WIDGET_TABS) &&
      widget->has_outgoing_view && widget->view_transition_animating &&
      widget->outgoing_view_index < widget->children.size() &&
      widget->active_index < widget->children.size()) {
    const float raw_progress = widget->view_transition.progress;
    const float progress = std::clamp(raw_progress, 0.0F, 1.0F);
    float outgoing_opacity = 1.0F - progress;
    float incoming_opacity = progress;
    if (widget->view_transition.pattern ==
        PLAINROOT_UI_TRANSITION_FADE_THROUGH) {
      outgoing_opacity = progress < 0.5F ? 1.0F - progress * 2.0F : 0.0F;
      incoming_opacity = progress < 0.5F ? 0.0F : (progress - 0.5F) * 2.0F;
    }
    float outgoing_x = 0.0F;
    float outgoing_y = 0.0F;
    float incoming_x = 0.0F;
    float incoming_y = 0.0F;
    if (widget->view_transition.pattern ==
            PLAINROOT_UI_TRANSITION_SHARED_AXIS &&
        widget->view_transition.axis != PLAINROOT_UI_TRANSITION_AXIS_NONE) {
      const float direction =
          widget->view_transition.direction == PLAINROOT_UI_TRANSITION_BACKWARD
              ? -1.0F : 1.0F;
      float sign = direction;
      if (widget->view_transition.axis == PLAINROOT_UI_TRANSITION_AXIS_INLINE &&
          plainroot::ui::widgets::text_direction_internal(widget) ==
              PLAINROOT_UI_TEXT_RTL)
        sign = -sign;
      const float motion_progress = widget->view_transition_uses_spring
          ? raw_progress : progress;
      const float distance = std::max(1.0F, context->theme.spacing * 4.0F);
      if (widget->view_transition.axis == PLAINROOT_UI_TRANSITION_AXIS_BLOCK) {
        outgoing_y = -sign * distance * motion_progress;
        incoming_y = sign * distance * (1.0F - motion_progress);
      } else {
        outgoing_x = -sign * distance * motion_progress;
        incoming_x = sign * distance * (1.0F - motion_progress);
      }
    }
    plainroot_ui_rect_v1 page_clip = widget->bounds;
    if (widget->role == PLAINROOT_UI_WIDGET_TABS) {
      const float header = std::min(page_clip.height,
          plainroot::ui::widgets::tabs_header_height_internal(widget));
      page_clip.y += header;
      page_clip.height = std::max(0.0F, page_clip.height - header);
    }
    const plainroot_ui_rect_v1* clip = &page_clip;
    if (context->has_active_clip) {
      const auto& parent = context->active_clip;
      const float left = std::max(page_clip.x, parent.x);
      const float top = std::max(page_clip.y, parent.y);
      const float right = std::min(page_clip.x + page_clip.width,
                                   parent.x + parent.width);
      const float bottom = std::min(page_clip.y + page_clip.height,
                                    parent.y + parent.height);
      page_clip.x = left;
      page_clip.y = top;
      page_clip.width = std::max(0.0F, right - left);
      page_clip.height = std::max(0.0F, bottom - top);
    }
    if (page_clip.width <= 0.0F || page_clip.height <= 0.0F)
      return true;
    const auto emit_page = [&](uint32_t index, float opacity, float x, float y) {
      if (opacity <= 0.0F) return true;
      const bool needs_scope = opacity < 0.9999F || x != 0.0F || y != 0.0F;
      if (needs_scope && !emit_layer_scope(commands,
              PLAINROOT_RENDER_COMMAND_PUSH_LAYER, x, y, opacity, clip))
        return false;
      const bool emitted = emit_widget(context, widget->children[index], commands);
      if (!emitted) return false;
      return !needs_scope || emit_layer_scope(commands,
          PLAINROOT_RENDER_COMMAND_POP_LAYER, 0.0F, 0.0F, 0.0F, nullptr);
    };
    if (!emit_page(widget->outgoing_view_index, outgoing_opacity,
                   outgoing_x, outgoing_y) ||
        !emit_page(widget->active_index, incoming_opacity,
                   incoming_x, incoming_y))
      return false;
  } else {
  for (auto* child : widget->children) {
    if (widget->role == PLAINROOT_UI_WIDGET_DROPDOWN) continue;
    if (widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
        widget->role == PLAINROOT_UI_WIDGET_TABS) {
      if (widget->active_index >= widget->children.size() ||
          child != widget->children[widget->active_index])
        continue;
    }
    if (!emit_widget(context, child, commands)) return false;
  }
  }
  if (widget->role == PLAINROOT_UI_WIDGET_SPLIT_PANE &&
      widget->children.size() == 2) {
    const auto divider =
        plainroot::ui::widgets::split_divider_bounds_internal(widget);
    const uint32_t color = context->focused == widget
        ? PLAINROOT_UI_COLOR_PRIMARY_V3 : PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3;
    if (!emit_rectangle(context, commands, color, divider,
                        widget_corner_radius(widget)))
      return false;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_FORM_FIELD && widget->form_error_layout != nullptr) {
    const CommandClip clipping(context, widget->bounds);
    const auto& metrics = widget->form_error_metrics;
    const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                     PLAINROOT_UI_TEXT_RTL;
    const float x = widget->bounds.x + (rtl ? widget->bounds.width - metrics.advance_x : 0.0F);
    const float y = widget->bounds.y + widget->bounds.height - metrics.ascent - metrics.descent;
    if (!emit_text_at(context, widget, commands, widget->form_error_layout, metrics,
                      PLAINROOT_UI_COLOR_ERROR_V3, x, y))
      return false;
  }
  return emit_style_border(context, commands, widget, style) &&
         plainroot::ui::widgets::emit_badge_internal(context, widget,
                                                     commands);
}

bool emit_popup_rows(plainroot_ui_context* context, plainroot_ui_widget* popup,
                     plainroot_render_command_list_v2* commands) {
  const auto& viewport = popup->viewport_bounds;
  const bool old_has_clip = context->has_active_clip;
  const auto old_clip = context->active_clip;
  context->active_clip = viewport;
  context->has_active_clip = true;
  bool result = true;
  for (auto* item : popup->children) {
    if (item->bounds.y >= viewport.y + viewport.height ||
        item->bounds.y + item->bounds.height <= viewport.y)
      continue;
    if (!emit_widget(context, item, commands)) {
      result = false;
      break;
    }
  }
  const float content_height = popup->content_bounds.height;
  if (result && content_height > viewport.height) {
    constexpr float inset = plainroot::ui::widgets::kScrollBarEndMargin;
    constexpr float bar_width = 4.0F;
    const float track_height = std::max(0.0F, viewport.height - 2.0F * inset);
    const float thumb_height = plainroot::ui::widgets::scroll_area_thumb_height_internal(popup);
    const float thumb_y = plainroot::ui::widgets::scroll_area_thumb_top_internal(popup);
    const bool rtl = plainroot::ui::widgets::text_direction_internal(popup) ==
                     PLAINROOT_UI_TEXT_RTL;
    const float track_x = rtl ? viewport.x + 4.0F
                              : viewport.x + viewport.width - 8.0F;
    plainroot_ui_rect_v1 track{sizeof(track), track_x,
        viewport.y + inset, bar_width, track_height};
    plainroot_ui_rect_v1 thumb{sizeof(thumb), track_x, thumb_y,
        bar_width, thumb_height};
    result = emit_rectangle(context, commands,
                            PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3,
                            track, bar_width * 0.5F) &&
             emit_rectangle(context, commands,
                            PLAINROOT_UI_COLOR_PRIMARY_V3,
                            thumb, bar_width * 0.5F);
  }
  context->has_active_clip = old_has_clip;
  context->active_clip = old_clip;
  return result;
}

bool emit_open_dropdown_popup(plainroot_ui_context* context,
                              plainroot_render_command_list_v2* commands) {
  auto* dropdown = context->open_dropdown;
  if (dropdown == nullptr || !dropdown->dropdown_open) return true;
  return emit_rectangle(context, commands, PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3,
                        dropdown->viewport_bounds, widget_corner_radius(dropdown)) &&
         emit_popup_rows(context, dropdown, commands);
}

bool emit_open_menu_popup(plainroot_ui_context* context,
                          plainroot_render_command_list_v2* commands) {
  std::vector<plainroot_ui_widget*> menu_chain;
  for (auto* menu = context->open_menu; menu != nullptr;
       menu = menu->menu_parent)
    menu_chain.push_back(menu);
  std::reverse(menu_chain.begin(), menu_chain.end());
  for (auto* menu : menu_chain) {
    const auto style = plainroot::ui::widgets::resolve_style_internal_v2(menu);
    const uint32_t surface =
        (style.property_mask & PLAINROOT_UI_STYLE_SURFACE_COLOR_ROLE_V2) != 0
            ? style.surface_color_role
            : static_cast<uint32_t>(PLAINROOT_UI_COLOR_SURFACE_CONTAINER_V3);
    if (!emit_card_shadow(context, commands, menu->bounds,
                          widget_corner_radius(menu),
                          ElevationLevel::level2) ||
        !emit_rectangle(context, commands, surface, menu->bounds,
                        widget_corner_radius(menu)))
      return false;
    if (!emit_popup_rows(context, menu, commands) || !emit_style_border(context, commands, menu, style))
      return false;
  }
  return true;
}

bool emit_context_tooltip(plainroot_ui_context* context,
                          plainroot_render_command_list_v2* commands) {
  auto* widget = context->tooltip_visible;
  if (plainroot::ui::widgets::overflow_tooltip_needed(widget)) return true;
  if (widget == nullptr || widget->tooltip_layout == nullptr ||
      widget->tooltip_text.empty())
    return true;
  plainroot_ui_rect_v1 anchor{};
  anchor.struct_size = sizeof(anchor);
  if (plainroot_ui_widget_visual_bounds_v1(widget, &anchor) != PLAINROOT_UI_RESULT_OK) return false;
  const auto& root = context->root->bounds;
  constexpr float pad_x = 8.0F;
  constexpr float pad_y = 6.0F;
  constexpr float supporting_gap = 4.0F;
  const bool rich = widget->tooltip_supporting_layout != nullptr &&
                    !widget->tooltip_supporting_text.empty();
  const float title_height = widget->tooltip_metrics.ascent +
                             widget->tooltip_metrics.descent;
  const float supporting_width =
      rich ? widget->tooltip_supporting_metrics.width : 0.0F;
  const float supporting_height =
      rich ? widget->tooltip_supporting_metrics.height : 0.0F;
  const float natural_width = std::max(widget->tooltip_metrics.advance_x,
                                       supporting_width) + 2.0F * pad_x;
  const float width = std::min(root.width, natural_width);
  const float height = title_height + (rich ? supporting_gap + supporting_height
                                             : 0.0F) + 2.0F * pad_y;
  float x = anchor.x + (anchor.width - width) * 0.5F;
  float y = anchor.y - height - 8.0F;
  if (y < root.y && anchor.y + anchor.height + height + 8.0F <=
                        root.y + root.height)
    y = anchor.y + anchor.height + 8.0F;
  x = std::clamp(x, root.x, std::max(root.x, root.x + root.width - width));
  y = std::clamp(y, root.y, std::max(root.y, root.y + root.height - height));
  const plainroot_ui_rect_v1 bounds{sizeof(bounds), x, y, width, height};
  if (!emit_rectangle(context, commands,
                      PLAINROOT_UI_COLOR_INVERSE_SURFACE_V3, bounds, 4.0F))
    return false;
  const bool previous_has_clip = context->has_active_clip;
  const auto previous_clip = context->active_clip;
  context->active_clip = bounds;
  context->has_active_clip = true;
  const bool rtl = plainroot::ui::widgets::text_direction_internal(widget) ==
                   PLAINROOT_UI_TEXT_RTL;
  const float title_x = rtl
      ? x + width - pad_x - widget->tooltip_metrics.advance_x
      : x + pad_x;
  bool emitted = emit_text_at(
      context, widget, commands, widget->tooltip_layout,
      widget->tooltip_metrics, PLAINROOT_UI_COLOR_INVERSE_ON_SURFACE_V3,
      title_x, y + pad_y, false);
  if (emitted && rich) {
    const float supporting_x = rtl
        ? x + width - pad_x - supporting_width
        : x + pad_x;
    const float supporting_top = y + pad_y + title_height + supporting_gap;
    for (size_t index = 0;
         emitted && index < widget->tooltip_supporting_metrics.fragment_count;
         ++index) {
      plainroot_render_text_paragraph_fragment_v1 fragment{};
      fragment.struct_size = sizeof(fragment);
      if (!plainroot_render_text_paragraph_layout_fragment_v1(
              widget->tooltip_supporting_layout, index, &fragment) ||
          fragment.layout == nullptr) {
        emitted = false;
        break;
      }
      plainroot_render_text_metrics_v1 metrics{};
      metrics.struct_size = sizeof(metrics);
      if (!plainroot_render_text_layout_metrics_v1(fragment.layout, &metrics)) {
        emitted = false;
        break;
      }
      emitted = emit_text_at(
          context, widget, commands, fragment.layout, metrics,
          PLAINROOT_UI_COLOR_INVERSE_ON_SURFACE_V3,
          supporting_x + fragment.x,
          supporting_top + fragment.baseline - metrics.ascent, false);
    }
  }
  context->active_clip = previous_clip;
  context->has_active_clip = previous_has_clip;
  return emitted;
}

}  // namespace

namespace plainroot::ui::widgets {

bool emit_tree_row_internal(plainroot_ui_context* context,
                            plainroot_ui_widget* row,
                            plainroot_render_command_list_v2* commands) {
  if (context == nullptr || row == nullptr || commands == nullptr ||
      row->role != PLAINROOT_UI_WIDGET_TREE_ROW || row->tree_owner == nullptr ||
      row->tree_owner->tree_state == nullptr)
    return false;
  const auto* state = row->tree_owner->tree_state.get();
  if (state->nodes.find(row->tree_node_id) == state->nodes.end()) return true;
  const bool selected = state->selected_id == row->tree_node_id;
  const bool hovered = state->hovered_id == row->tree_node_id;
  const bool pressed = state->pointer_press_id == row->tree_node_id;
  const bool keyboard_focused = state->focused_id == row->tree_node_id &&
      context->focused == row->tree_owner && !context->pointer_modality;
  const auto style = resolve_style_internal_v2(row);
  const bool custom_surface =
      (style.property_mask & PLAINROOT_UI_STYLE_SURFACE_COLOR_ROLE_V2) != 0;
  const uint32_t surface = custom_surface
      ? style.surface_color_role
      : selected
          ? static_cast<uint32_t>(PLAINROOT_UI_COLOR_SECONDARY_CONTAINER_V3)
          : static_cast<uint32_t>(PLAINROOT_UI_COLOR_SURFACE_V3);
  const float radius = std::min(8.0F, row->bounds.height * 0.5F);
  if ((selected || custom_surface) &&
      !emit_rectangle(context, commands, surface, row->bounds, radius))
    return false;
  if (hovered || pressed) {
    const uint32_t foreground = selected
        ? PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3
        : PLAINROOT_UI_COLOR_ON_SURFACE_V3;
    auto layer = context->semantic_colors[foreground];
    layer[3] *= pressed ? 0.10F : 0.08F;
    if (!emit_rectangle_rgba(context, commands, layer.data(), row->bounds,
                             radius))
      return false;
  }
  if (keyboard_focused &&
      !emit_button_focus_ring(context, commands, row->bounds, radius,
                              std::max(2.0F, context->theme.focus_width)))
    return false;
  return emit_style_border(context, commands, row, style);
}

}  // namespace plainroot::ui::widgets

extern "C" plainroot_ui_result_v1 plainroot_ui_context_emit_v1(
    plainroot_ui_context* context, plainroot_render_command_list_v2* commands) {
  return plainroot_ui_context_emit_v2(context, commands, 0);
}

extern "C" plainroot_ui_result_v1 plainroot_ui_context_emit_v2(
    plainroot_ui_context* context, plainroot_render_command_list_v2* commands,
    uint32_t flags) {
  if (context == nullptr || commands == nullptr || context->root == nullptr ||
      (flags & ~static_cast<uint32_t>(PLAINROOT_UI_EMIT_NO_SURFACE)) != 0)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot::ui::widgets::context_operation_scope operation(context);
  if (!context->laid_out) return PLAINROOT_UI_RESULT_INSUFFICIENT_SPACE;
  context->has_active_clip = false;
  try {
    if (((flags & PLAINROOT_UI_EMIT_NO_SURFACE) == 0 &&
         !emit_rectangle(context, commands, PLAINROOT_UI_COLOR_SURFACE_V3,
                         context->root->bounds, 0.0F)) ||
        !emit_widget(context, context->root, commands))
      return PLAINROOT_UI_RESULT_RENDER_ERROR;
    if (context->modal_root != nullptr &&
        (!emit_scrim(context, commands, context->root->bounds,
                     0.58F * (context->modal_sheet_edge != 0
                                  ? std::clamp(context->modal_sheet_transition.progress,
                                               0.0F, 1.0F)
                                  : 1.0F)) ||
         !emit_rectangle(context, commands, PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3,
                         context->modal_panel_bounds,
                         widget_corner_radius(context->modal_root)) ||
         (context->modal_sheet_drag_enabled &&
          !emit_rectangle(context, commands, PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3,
              context->modal_sheet_edge == PLAINROOT_UI_SHEET_BOTTOM
                  ? plainroot_ui_rect_v1{sizeof(plainroot_ui_rect_v1),
                      context->modal_panel_bounds.x +
                          (context->modal_panel_bounds.width - 40.0F) * 0.5F,
                      context->modal_panel_bounds.y + 12.0F, 40.0F, 4.0F}
                  : plainroot_ui_rect_v1{sizeof(plainroot_ui_rect_v1),
                      context->modal_sheet_handle_bounds.x + 10.0F,
                      context->modal_panel_bounds.y +
                          (context->modal_panel_bounds.height - 40.0F) * 0.5F,
                      4.0F, 40.0F},
              2.0F)) ||
         !emit_widget(context, context->modal_root, commands)))
      return PLAINROOT_UI_RESULT_RENDER_ERROR;
    if (context->rubber_band.area && context->rubber_band.active &&
        context->rubber_band.modal_scope == context->modal_root &&
        !context->open_menu && !context->open_dropdown) {
      const auto& rect = context->rubber_band.bounds;
      auto fill = context->semantic_colors[PLAINROOT_UI_COLOR_PRIMARY_V3];
      fill[3] *= 0.20F;
      if (!emit_rectangle_rgba(context, commands, fill.data(), rect, 0.0F))
        return PLAINROOT_UI_RESULT_RENDER_ERROR;
      const auto line = [&](float x, float y, float w, float h) {
        return emit_rectangle(context, commands, PLAINROOT_UI_COLOR_PRIMARY_V3,
                              {sizeof(rect), x, y, w, h}, 0.0F);
      };
      if (rect.width >= 1 && rect.height >= 1 &&
          (!line(rect.x, rect.y, rect.width, 1) ||
           !line(rect.x, rect.y + rect.height - 1, rect.width, 1) ||
           !line(rect.x, rect.y, 1, rect.height) ||
           !line(rect.x + rect.width - 1, rect.y, 1, rect.height)))
        return PLAINROOT_UI_RESULT_RENDER_ERROR;
    }
    if (!emit_open_dropdown_popup(context, commands))
      return PLAINROOT_UI_RESULT_RENDER_ERROR;
    if (!emit_open_menu_popup(context, commands))
      return PLAINROOT_UI_RESULT_RENDER_ERROR;
    if (context->snackbar_widget != nullptr &&
        !emit_widget(context, context->snackbar_widget, commands))
      return PLAINROOT_UI_RESULT_RENDER_ERROR;
    if (!emit_context_tooltip(context, commands))
      return PLAINROOT_UI_RESULT_RENDER_ERROR;
    if (context->overflow_tooltip_callback != nullptr) {
      const auto* visible = context->tooltip_visible;
      if (!plainroot::ui::widgets::overflow_tooltip_needed(visible)) visible = nullptr;
      const auto* target = context->pointer_modality && context->open_menu == nullptr
          ? context->hovered : nullptr;
      if (!plainroot::ui::widgets::overflow_tooltip_needed(target)) target = nullptr;
      const auto* label = visible == nullptr ? target : visible;
      context->overflow_tooltip_callback(context->overflow_tooltip_data, label,
          visible == nullptr ? nullptr : visible->text.data(),
          visible == nullptr ? 0U : static_cast<uint32_t>(visible->text.size()),
          context->pointer_modality ? 1U : 0U);
    }
    return PLAINROOT_UI_RESULT_OK;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}
