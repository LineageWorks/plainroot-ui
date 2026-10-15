#include "widgets_internal.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <new>

namespace {

constexpr float kPi = 3.14159265358979323846F;

bool valid_progress(const plainroot_ui_widget *widget) {
  return widget != nullptr &&
         widget->role == PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR &&
         plainroot::ui::widgets::owns_widget(widget->owner, widget);
}

bool belongs_to_snackbar(const plainroot_ui_widget *widget,
                         const plainroot_ui_widget *snackbar) {
  for (auto *current = widget; current != nullptr; current = current->parent)
    if (current == snackbar)
      return true;
  return false;
}

void set_progress_animation_state(plainroot_ui_context *context) {
  if (context == nullptr || context->theme.reduced_motion != 0U ||
      context->theme.motion_scale <= 0.0F)
    return;
  for (const auto &owned : context->widgets) {
    if (owned->role == PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR &&
        !owned->progress_determinate) {
      context->has_active_animations = true;
      return;
    }
  }
}

void clear_snackbar_interaction_state(plainroot_ui_context *context,
                                     plainroot_ui_widget *snackbar) {
  if (belongs_to_snackbar(context->pressed, snackbar))
    context->pressed = nullptr;
  if (belongs_to_snackbar(context->keyboard_pressed, snackbar)) {
    context->keyboard_pressed = nullptr;
    context->keyboard_pressed_key = 0;
  }
  if (belongs_to_snackbar(context->hovered, snackbar))
    context->hovered = nullptr;
  if (belongs_to_snackbar(context->tooltip_target, snackbar) ||
      belongs_to_snackbar(context->tooltip_visible, snackbar)) {
    context->tooltip_refresh_pending = true;
    context->tooltip_target = nullptr;
    context->tooltip_visible = nullptr;
  }
}

bool emit_status_rectangle(plainroot_ui_context *context,
                           plainroot_render_command_list_v2 *commands,
                           uint32_t color_role,
                           const plainroot_ui_rect_v1 &bounds,
                           float corner_radius) {
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_RECTANGLE;
  const auto &color = context->semantic_colors[color_role];
  std::copy(color.begin(), color.end(), command.base.color);
  command.base.x = bounds.x;
  command.base.y = bounds.y;
  command.base.width = bounds.width;
  command.base.height = bounds.height;
  command.base.corner_radius = corner_radius;
  if (context->has_active_clip) {
    command.base.has_clip = 1;
    command.base.clip_x = context->active_clip.x;
    command.base.clip_y = context->active_clip.y;
    command.base.clip_width = context->active_clip.width;
    command.base.clip_height = context->active_clip.height;
  }
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_ring_segment(plainroot_ui_context *context,
                       plainroot_render_command_list_v2 *commands,
                       const plainroot_ui_rect_v1 &bounds, float angle,
                       float radius, float thickness, float length,
                       uint32_t color_role) {
  const float cosine = std::cos(angle);
  const float sine = std::sin(angle);
  const float tx = -sine;
  const float ty = cosine;
  const float cx = bounds.x + bounds.width * 0.5F + cosine * radius;
  const float cy = bounds.y + bounds.height * 0.5F + sine * radius;
  const float half_length = length * 0.5F;
  const float half_thickness = thickness * 0.5F;
  const std::array<double, 8> points{
      cx - tx * half_length - cosine * half_thickness,
      cy - ty * half_length - sine * half_thickness,
      cx + tx * half_length - cosine * half_thickness,
      cy + ty * half_length - sine * half_thickness,
      cx + tx * half_length + cosine * half_thickness,
      cy + ty * half_length + sine * half_thickness,
      cx - tx * half_length + cosine * half_thickness,
      cy - ty * half_length + sine * half_thickness};
  float left = static_cast<float>(points[0]);
  float right = left;
  float top = static_cast<float>(points[1]);
  float bottom = top;
  for (size_t index = 2; index < points.size(); index += 2) {
    left = std::min(left, static_cast<float>(points[index]));
    right = std::max(right, static_cast<float>(points[index]));
    top = std::min(top, static_cast<float>(points[index + 1]));
    bottom = std::max(bottom, static_cast<float>(points[index + 1]));
  }
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_CONVEX_POLYGON;
  const auto &color = context->semantic_colors[color_role];
  std::copy(color.begin(), color.end(), command.base.color);
  command.base.x = left;
  command.base.y = top;
  command.base.width = right - left;
  command.base.height = bottom - top;
  command.base.bar_count = 4;
  command.base.spectrum = points.data();
  command.base.spectrum_count = static_cast<uint32_t>(points.size());
  if (context->has_active_clip) {
    command.base.has_clip = 1;
    command.base.clip_x = context->active_clip.x;
    command.base.clip_y = context->active_clip.y;
    command.base.clip_width = context->active_clip.width;
    command.base.clip_height = context->active_clip.height;
  }
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

} // namespace

namespace plainroot::ui::widgets {

bool emit_progress_indicator_internal(
    plainroot_ui_context *context, const plainroot_ui_widget *widget,
    plainroot_render_command_list_v2 *commands) {
  if (widget->role != PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR ||
      widget->bounds.width <= 0.0F || widget->bounds.height <= 0.0F)
    return true;
  if (widget->progress_type == PLAINROOT_UI_PROGRESS_LINEAR) {
    const float track_height = std::min(4.0F, widget->bounds.height);
    const float y = widget->bounds.y +
                    (widget->bounds.height - track_height) * 0.5F;
    const plainroot_ui_rect_v1 track{sizeof(track), widget->bounds.x, y,
                                     widget->bounds.width, track_height};
    if (!emit_status_rectangle(context, commands,
                               PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGHEST_V3,
                               track, track_height * 0.5F))
      return false;
    float fill_x = widget->bounds.x;
    float fill_width = widget->bounds.width * widget->progress_value;
    if (!widget->progress_determinate) {
      fill_width = std::min(widget->bounds.width,
                            std::max(24.0F, widget->bounds.width * 0.32F));
      const float travel = std::max(0.0F, widget->bounds.width - fill_width);
      const float phase = context->theme.reduced_motion != 0U ||
                                  context->theme.motion_scale <= 0.0F
                              ? 0.0F
                              : context->progress_phase;
      const float triangle = phase < 0.5F ? phase * 2.0F
                                          : 2.0F - phase * 2.0F;
      fill_x += travel * triangle;
    }
    const plainroot_ui_rect_v1 fill{sizeof(fill), fill_x, y,
                                    std::clamp(fill_width, 0.0F,
                                               widget->bounds.width),
                                    track_height};
    return fill.width <= 0.0F ||
           emit_status_rectangle(context, commands,
                                 PLAINROOT_UI_COLOR_PRIMARY_V3, fill,
                                 track_height * 0.5F);
  }

  constexpr size_t kSegments = 60;
  const float diameter = std::min(widget->bounds.width, widget->bounds.height);
  const float thickness = std::clamp(diameter * 0.09F, 3.0F, 4.0F);
  const float radius = std::max(0.0F, diameter * 0.5F - thickness * 0.5F);
  const float segment_length = std::max(
      0.75F, 2.0F * radius * std::sin(kPi / static_cast<float>(kSegments)) -
                 1.0F);
  const float phase = context->theme.reduced_motion != 0U ||
                              context->theme.motion_scale <= 0.0F
                          ? 0.0F
                          : context->progress_phase;
  const size_t first = widget->progress_determinate
                           ? 0
                           : static_cast<size_t>(phase * kSegments) % kSegments;
  const size_t active_count = widget->progress_determinate
                                  ? static_cast<size_t>(std::ceil(
                                        widget->progress_value * kSegments))
                                  : 15;
  for (size_t index = 0; index < kSegments; ++index) {
    const float angle = -kPi * 0.5F + static_cast<float>(index) *
                            (2.0F * kPi / static_cast<float>(kSegments));
    if (!emit_ring_segment(context, commands, widget->bounds, angle, radius,
                           thickness, segment_length,
                           PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGHEST_V3))
      return false;
  }
  for (size_t index = 0; index < active_count; ++index) {
    const size_t segment = (first + index) % kSegments;
    const float angle = -kPi * 0.5F + static_cast<float>(segment) *
                            (2.0F * kPi / static_cast<float>(kSegments));
    if (!emit_ring_segment(context, commands, widget->bounds, angle, radius,
                           thickness, segment_length,
                           PLAINROOT_UI_COLOR_PRIMARY_V3))
      return false;
  }
  return true;
}

} // namespace plainroot::ui::widgets

extern "C" plainroot_ui_widget *plainroot_ui_progress_indicator_create_v1(
    plainroot_ui_context *context, uint32_t type, uint32_t determinate,
    float value, float flex_weight) {
  if (context == nullptr ||
      (type != PLAINROOT_UI_PROGRESS_LINEAR &&
       type != PLAINROOT_UI_PROGRESS_CIRCULAR) ||
      determinate > 1U || !std::isfinite(value) || value < 0.0F ||
      value > 1.0F || !std::isfinite(flex_weight) || flex_weight < 0.0F)
    return nullptr;
  auto *indicator = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR, flex_weight);
  if (indicator == nullptr)
    return nullptr;
  indicator->progress_type = type;
  indicator->progress_determinate = determinate != 0U;
  indicator->progress_value = value;
  if (!indicator->progress_determinate)
    set_progress_animation_state(context);
  return indicator;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_progress_indicator_set_value_v1(plainroot_ui_widget *indicator,
                                             float value) {
  if (!valid_progress(indicator) || !std::isfinite(value) || value < 0.0F ||
      value > 1.0F)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (!indicator->progress_determinate || indicator->progress_value != value) {
    indicator->progress_value = value;
    indicator->progress_determinate = true;
    plainroot::ui::widgets::mark_dirty(indicator->owner);
  }
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_progress_indicator_set_indeterminate_v1(
    plainroot_ui_widget *indicator, uint32_t indeterminate) {
  if (!valid_progress(indicator) || indeterminate > 1U)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool determinate = indeterminate == 0U;
  if (indicator->progress_determinate != determinate) {
    indicator->progress_determinate = determinate;
    if (!determinate)
      set_progress_animation_state(indicator->owner);
    plainroot::ui::widgets::mark_dirty(indicator->owner);
  }
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_progress_indicator_get_value_v1(
    const plainroot_ui_widget *indicator, float *value,
    uint32_t *determinate) {
  if (!valid_progress(indicator) || value == nullptr || determinate == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *value = indicator->progress_value;
  *determinate = indicator->progress_determinate ? 1U : 0U;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_widget *plainroot_ui_snackbar_create_v1(
    plainroot_ui_context *context, const char *message_utf8,
    uint32_t message_length, const char *action_label_utf8,
    uint32_t action_label_length,
    plainroot_ui_button_activated_fn action_activated, void *user_data) {
  if (context == nullptr || message_utf8 == nullptr || message_length == 0U ||
      (action_label_length != 0U &&
       (action_label_utf8 == nullptr || action_activated == nullptr)) ||
      (action_label_length == 0U && action_activated != nullptr))
    return nullptr;
  auto *snackbar = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_SNACKBAR, 0.0F);
  if (snackbar == nullptr)
    return nullptr;
  snackbar->axis = PLAINROOT_UI_AXIS_HORIZONTAL;
  snackbar->spacing = 8.0F;
  snackbar->padding_left = 16.0F;
  snackbar->padding_right = 8.0F;
  snackbar->padding_top = 8.0F;
  snackbar->padding_bottom = 8.0F;
  snackbar->corner_radius_override = 4.0F;
  auto *message = plainroot_ui_label_create_v1(
      context, message_utf8, message_length,
      PLAINROOT_UI_COLOR_INVERSE_ON_SURFACE_V3, 1.0F);
  if (message == nullptr ||
      plainroot_ui_widget_add_child_v1(snackbar, message) !=
          PLAINROOT_UI_RESULT_OK)
    return nullptr;
  if (plainroot_ui_widget_set_accessible_name_v1(
          snackbar, message_utf8, message_length) != PLAINROOT_UI_RESULT_OK)
    return nullptr;
  if (action_label_length != 0U) {
    auto *action = plainroot_ui_button_create_v1(
        context, action_label_utf8, action_label_length, 0.0F,
        action_activated, user_data);
    if (action == nullptr ||
        plainroot_ui_button_set_style_v1(
            action, PLAINROOT_UI_BUTTON_STYLE_TEXT) !=
            PLAINROOT_UI_RESULT_OK ||
        plainroot_ui_widget_add_child_v1(snackbar, action) !=
            PLAINROOT_UI_RESULT_OK)
      return nullptr;
    action->padding_left = 8.0F;
    action->padding_right = 8.0F;
    action->padding_top = 0.0F;
    action->padding_bottom = 0.0F;
  }
  return snackbar;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_context_show_snackbar_v1(plainroot_ui_context *context,
                                      plainroot_ui_widget *snackbar) {
  if (context == nullptr || snackbar == nullptr ||
      !plainroot::ui::widgets::owns_widget(context, snackbar) ||
      snackbar->role != PLAINROOT_UI_WIDGET_SNACKBAR ||
      snackbar->parent != nullptr || context->root == nullptr ||
      context->modal_root != nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (context->open_dropdown != nullptr)
    (void)plainroot_ui_dropdown_set_open_v1(context->open_dropdown, 0U);
  if (context->open_menu != nullptr)
    plainroot::ui::widgets::menu_close_internal(context, true);
  if (context->snackbar_widget != snackbar) {
    auto *previous = context->snackbar_widget;
    if (previous != nullptr) {
      if (belongs_to_snackbar(context->focused, previous))
        context->focused = context->focus_before_snackbar;
      clear_snackbar_interaction_state(context, previous);
    }
    if (previous == nullptr)
      context->focus_before_snackbar = context->focused;
    context->snackbar_widget = snackbar;
    plainroot::ui::widgets::mark_dirty(context);
  }
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_context_dismiss_snackbar_v1(plainroot_ui_context *context,
                                         plainroot_ui_widget *snackbar) {
  if (context == nullptr || snackbar == nullptr ||
      !plainroot::ui::widgets::owns_widget(context, snackbar) ||
      snackbar->role != PLAINROOT_UI_WIDGET_SNACKBAR)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (context->snackbar_widget == snackbar) {
    context->snackbar_widget = nullptr;
    if (belongs_to_snackbar(context->focused, snackbar)) {
      context->focused = context->focus_before_snackbar;
    }
    context->focus_before_snackbar = nullptr;
    clear_snackbar_interaction_state(context, snackbar);
    plainroot::ui::widgets::mark_dirty(context);
  }
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_context_dismiss_current_snackbar_v1(
    plainroot_ui_context *context) {
  if (context == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto *snackbar = context->snackbar_widget;
  return snackbar == nullptr
      ? PLAINROOT_UI_RESULT_OK
      : plainroot_ui_context_dismiss_snackbar_v1(context, snackbar);
}

namespace plainroot::ui::widgets {

bool snackbar_contains_point_internal(const plainroot_ui_context *context,
                                      float x, float y) {
  const auto *widget = context == nullptr ? nullptr : context->snackbar_widget;
  return widget != nullptr &&
         x >= widget->bounds.x && y >= widget->bounds.y &&
         x < widget->bounds.x + widget->bounds.width &&
         y < widget->bounds.y + widget->bounds.height;
}

} // namespace plainroot::ui::widgets
