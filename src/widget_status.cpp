#include "widgets_internal.hpp"

#include <plainroot/render/commands.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <new>

namespace {

bool valid_progress(const plainroot_ui_widget *widget) {
  return widget != nullptr &&
         widget->role == PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR &&
         plainroot::ui::widgets::owns_widget(widget->owner, widget);
}

bool valid_badge_target(const plainroot_ui_widget *widget) {
  return widget != nullptr &&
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
        !owned->progress_determinate && !owned->progress_paused) {
      context->has_active_animations = true;
      return;
    }
  }
}

float progress_phase_for_widget(const plainroot_ui_context *context,
                                const plainroot_ui_widget *widget) {
  if (widget->progress_determinate || context->theme.reduced_motion != 0U ||
      context->theme.motion_scale <= 0.0F)
    return 0.0F;
  if (widget->progress_paused) return widget->progress_phase_at_pause;
  return std::fmod(context->progress_phase + widget->progress_phase_offset,
                   1.0F);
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

bool emit_status_arc(plainroot_ui_context *context,
                     plainroot_render_command_list_v2 *commands,
                     const plainroot_ui_rect_v1 &bounds, float start_turn,
                     float sweep_turn, float stroke_width,
                     uint32_t color_role, float wave_amplitude = 0.0F,
                     float wave_length = 0.0F, float wave_phase = 0.0F) {
  plainroot_render_command_v1 common{};
  common.struct_size = sizeof(common);
  const auto &color = context->semantic_colors[color_role];
  std::copy(color.begin(), color.end(), common.color);
  common.x = bounds.x;
  common.y = bounds.y;
  common.width = bounds.width;
  common.height = bounds.height;
  if (context->has_active_clip) {
    common.has_clip = 1;
    common.clip_x = context->active_clip.x;
    common.clip_y = context->active_clip.y;
    common.clip_width = context->active_clip.width;
    common.clip_height = context->active_clip.height;
  }
  const auto command = plainroot::render::make_arc(
      common, {.start_turn = start_turn, .sweep_turn = sweep_turn,
               .stroke_width = stroke_width,
               .wave_amplitude = wave_amplitude, .wave_length = wave_length,
               .wave_phase = wave_phase});
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_status_wavy_line(plainroot_ui_context *context,
                           plainroot_render_command_list_v2 *commands,
                           const plainroot_ui_rect_v1 &bounds,
                           float stroke_width, float wave_amplitude,
                           float wave_length, float wave_phase,
                           float start_fraction, float extent_fraction,
                           uint32_t color_role) {
  plainroot_render_command_v1 common{};
  common.struct_size = sizeof(common);
  const auto &color = context->semantic_colors[color_role];
  std::copy(color.begin(), color.end(), common.color);
  common.x = bounds.x;
  common.y = bounds.y;
  common.width = bounds.width;
  common.height = bounds.height;
  if (context->has_active_clip) {
    common.has_clip = 1;
    common.clip_x = context->active_clip.x;
    common.clip_y = context->active_clip.y;
    common.clip_width = context->active_clip.width;
    common.clip_height = context->active_clip.height;
  }
  const auto command = plainroot::render::make_wavy_line(
      common, {.stroke_width = stroke_width,
               .wave_amplitude = wave_amplitude,
               .wave_length = wave_length, .wave_phase = wave_phase,
               .start_fraction = start_fraction,
               .extent_fraction = extent_fraction});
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
  const bool wavy =
      widget->progress_style == PLAINROOT_UI_PROGRESS_STYLE_WAVY;
  const float phase = progress_phase_for_widget(context, widget);
  const bool rtl = text_direction_internal(widget) == PLAINROOT_UI_TEXT_RTL;
  if (wavy && widget->progress_type == PLAINROOT_UI_PROGRESS_LINEAR) {
    const float stroke_width = std::min(8.0F, widget->bounds.height);
    const float wave_amplitude = std::min(
        2.0F, std::max(0.0F, (widget->bounds.height - stroke_width) * 0.5F));
    if (wave_amplitude <= 0.0F) return true;
    const plainroot_ui_rect_v1 bounds{sizeof(bounds), widget->bounds.x,
                                     widget->bounds.y, widget->bounds.width,
                                     widget->bounds.height};
    if (!emit_status_wavy_line(
            context, commands, bounds, stroke_width, wave_amplitude, 20.0F,
            phase, 0.0F, 1.0F,
            PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGHEST_V3))
      return false;
    float start_fraction = 0.0F;
    float extent_fraction = widget->progress_value;
    if (!widget->progress_determinate) {
      extent_fraction = 0.32F;
      const float travel = 1.0F - extent_fraction;
      const float triangle = phase < 0.5F ? phase * 2.0F
                                          : 2.0F - phase * 2.0F;
      start_fraction = travel * triangle;
    }
    if (rtl) start_fraction = std::max(0.0F, 1.0F - start_fraction - extent_fraction);
    return extent_fraction <= 0.0F ||
           emit_status_wavy_line(
               context, commands, bounds, stroke_width, wave_amplitude, 20.0F,
               phase, start_fraction, extent_fraction,
               PLAINROOT_UI_COLOR_PRIMARY_V3);
  }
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
      const float triangle = phase < 0.5F ? phase * 2.0F
                                          : 2.0F - phase * 2.0F;
      fill_x += travel * triangle;
    }
    if (rtl) fill_x = widget->bounds.x + widget->bounds.width -
        (fill_x - widget->bounds.x) - fill_width;
    const plainroot_ui_rect_v1 fill{sizeof(fill), fill_x, y,
                                    std::clamp(fill_width, 0.0F,
                                               widget->bounds.width),
                                    track_height};
    return fill.width <= 0.0F ||
           emit_status_rectangle(context, commands,
                                 PLAINROOT_UI_COLOR_PRIMARY_V3, fill,
                                 track_height * 0.5F);
  }

  const float diameter = std::min(widget->bounds.width, widget->bounds.height);
  const plainroot_ui_rect_v1 circle_bounds{
      sizeof(circle_bounds),
      widget->bounds.x + (widget->bounds.width - diameter) * 0.5F,
      widget->bounds.y + (widget->bounds.height - diameter) * 0.5F,
      diameter, diameter};
  const float stroke_width = wavy
                                 ? std::min(8.0F, diameter * 0.25F)
                                 : std::min(
                                       std::clamp(diameter * 0.09F, 3.0F,
                                                  4.0F),
                                       diameter * 0.5F);
  const float wave_amplitude = wavy ? std::min(2.0F, diameter * 0.05F) : 0.0F;
  if (!emit_status_arc(context, commands, circle_bounds, 0.75F, 1.0F,
                       stroke_width,
                       PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGHEST_V3,
                       wave_amplitude, wavy ? 20.0F : 0.0F, phase))
    return false;
  const float start_turn = widget->progress_determinate
                               ? 0.75F
                               : std::fmod(0.75F + phase, 1.0F);
  const float sweep_turn = widget->progress_determinate
                               ? widget->progress_value
                               : 0.25F;
  return emit_status_arc(context, commands, circle_bounds, start_turn,
                         sweep_turn, stroke_width, PLAINROOT_UI_COLOR_PRIMARY_V3,
                         wave_amplitude, wavy ? 20.0F : 0.0F, phase);
}

bool emit_badge_internal(plainroot_ui_context *context,
                         plainroot_ui_widget *widget,
                         plainroot_render_command_list_v2 *commands) {
  if (widget->badge_variant == 0U) return true;

  constexpr float badge_height = 16.0F;
  constexpr float badge_minimum_width = 16.0F;
  constexpr float badge_maximum_width = 40.0F;
  constexpr float badge_horizontal_padding = 4.0F;
  const bool has_label = widget->badge_variant == PLAINROOT_UI_BADGE_LABEL;
  float badge_width = 6.0F;

  if (has_label) {
    const float font_size = std::clamp(context->theme.font_size * 0.75F,
                                       9.0F, 12.0F);
    const uint32_t direction = text_direction_internal(widget);
    const std::string& language = context->language;
    if (widget->badge_layout == nullptr ||
        widget->badge_layout_font_size != font_size ||
        widget->badge_layout_direction != direction ||
        widget->badge_layout_language != language) {
      plainroot_render_text_layout_options_v1 options{};
      options.struct_size = sizeof(options);
      options.utf8 = widget->badge_label.data();
      options.utf8_length = static_cast<uint32_t>(widget->badge_label.size());
      options.font_size = font_size;
      options.direction = direction == PLAINROOT_UI_TEXT_RTL
          ? PLAINROOT_RENDER_TEXT_RTL : PLAINROOT_RENDER_TEXT_LTR;
      options.language = language.empty() ? nullptr : language.c_str();
      auto *layout = plainroot_render_text_layout_create_v1(
          context->text_context, &options);
      if (layout == nullptr) return false;
      plainroot_render_text_metrics_v1 metrics{};
      metrics.struct_size = sizeof(metrics);
      if (!plainroot_render_text_layout_metrics_v1(layout, &metrics)) {
        plainroot_render_text_layout_destroy(layout);
        return false;
      }
      try {
        widget->badge_layout_language = language;
      } catch (...) {
        plainroot_render_text_layout_destroy(layout);
        return false;
      }
      metrics.advance_x = std::abs(metrics.advance_x);
      plainroot_render_text_layout_destroy(widget->badge_layout);
      widget->badge_layout = layout;
      widget->badge_metrics = metrics;
      widget->badge_layout_font_size = font_size;
      widget->badge_layout_direction = direction;
      widget->badge_layout_language = language;
    }
    badge_width = std::clamp(
        widget->badge_metrics.advance_x + badge_horizontal_padding * 2.0F,
        badge_minimum_width, badge_maximum_width);
  }

  const bool rtl = text_direction_internal(widget) ==
                   PLAINROOT_UI_TEXT_RTL;
  const float visual_height = has_label ? badge_height : 6.0F;
  const float attached_edge = rtl ? widget->bounds.x
                                  : widget->bounds.x + widget->bounds.width;
  float badge_x = attached_edge - badge_width * 0.5F;
  float badge_y = widget->bounds.y - visual_height * 0.5F;
  const auto& viewport = context->has_active_clip ? context->active_clip : context->root->bounds;
  // Keep the badge inside the view when the corner itself is visible.
  if (viewport.width >= badge_width && attached_edge >= viewport.x && attached_edge <= viewport.x + viewport.width)
    badge_x = std::clamp(badge_x, viewport.x, viewport.x + viewport.width - badge_width);
  if (viewport.height >= visual_height && widget->bounds.y >= viewport.y &&
      widget->bounds.y < viewport.y + viewport.height)
    badge_y = std::clamp(badge_y, viewport.y, viewport.y + viewport.height - visual_height);
  const plainroot_ui_rect_v1 badge_bounds{
      sizeof(plainroot_ui_rect_v1), badge_x, badge_y, badge_width,
      visual_height};
  const float corner_radius = badge_bounds.height * 0.5F;
  if (!emit_status_rectangle(context, commands, PLAINROOT_UI_COLOR_TERTIARY_V3,
                              badge_bounds, corner_radius))
    return false;
  if (!has_label || widget->badge_layout == nullptr) return true;

  const float text_top = badge_bounds.y +
      (badge_bounds.height - widget->badge_metrics.ascent -
       widget->badge_metrics.descent) * 0.5F;
  const float text_x = badge_bounds.x +
      (badge_bounds.width - widget->badge_metrics.advance_x) * 0.5F;
  plainroot_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = PLAINROOT_RENDER_COMMAND_TEXT_LAYOUT;
  const auto& color = context->semantic_colors[PLAINROOT_UI_COLOR_ON_TERTIARY_V3];
  std::copy(color.begin(), color.end(), command.base.color);
  command.base.x = text_x;
  command.base.y = text_top + widget->badge_metrics.ascent;
  command.layout = widget->badge_layout;

  plainroot_ui_rect_v1 clip{
      sizeof(plainroot_ui_rect_v1), badge_bounds.x + 2.0F, badge_bounds.y,
      std::max(0.0F, badge_bounds.width - 4.0F), badge_bounds.height};
  if (context->has_active_clip) {
    const float right = std::min(clip.x + clip.width,
                                 context->active_clip.x +
                                     context->active_clip.width);
    const float bottom = std::min(clip.y + clip.height,
                                  context->active_clip.y +
                                      context->active_clip.height);
    clip.x = std::max(clip.x, context->active_clip.x);
    clip.y = std::max(clip.y, context->active_clip.y);
    clip.width = std::max(0.0F, right - clip.x);
    clip.height = std::max(0.0F, bottom - clip.y);
  }
  if (clip.width <= 0.0F || clip.height <= 0.0F) return true;
  command.base.has_clip = 1;
  command.base.clip_x = clip.x;
  command.base.clip_y = clip.y;
  command.base.clip_width = clip.width;
  command.base.clip_height = clip.height;
  return plainroot_render_command_list_v2_emit(commands, &command) != 0;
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
    uint32_t changes = PLAINROOT_UI_ACCESSIBILITY_CHANGE_VALUE;
    if (!indicator->progress_determinate) changes |= PLAINROOT_UI_ACCESSIBILITY_CHANGE_STATE;
    indicator->progress_value = value;
    indicator->progress_determinate = true;
    indicator->progress_paused = false;
    indicator->progress_phase_offset = 0.0F;
    indicator->progress_phase_at_pause = 0.0F;
    plainroot::ui::widgets::queue_accessibility_change_internal(
        indicator->owner, indicator->accessibility_id, changes);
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
    indicator->progress_paused = false;
    indicator->progress_phase_offset = 0.0F;
    indicator->progress_phase_at_pause = 0.0F;
    if (!determinate)
      set_progress_animation_state(indicator->owner);
    plainroot::ui::widgets::queue_accessibility_change_internal(
        indicator->owner, indicator->accessibility_id,
        PLAINROOT_UI_ACCESSIBILITY_CHANGE_STATE | PLAINROOT_UI_ACCESSIBILITY_CHANGE_VALUE);
    plainroot::ui::widgets::mark_dirty(indicator->owner);
  }
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_progress_indicator_set_running_v1(plainroot_ui_widget *indicator,
                                               uint32_t running) {
  if (!valid_progress(indicator) || running > 1U ||
      indicator->progress_determinate)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool is_running = running != 0U;
  if (is_running == !indicator->progress_paused) return PLAINROOT_UI_RESULT_OK;
  if (is_running) {
    const float phase = std::fmod(
        indicator->owner->progress_phase + indicator->progress_phase_offset,
        1.0F);
    indicator->progress_phase_offset = std::fmod(
        indicator->progress_phase_at_pause - phase + 1.0F, 1.0F);
    indicator->progress_paused = false;
    set_progress_animation_state(indicator->owner);
  } else {
    indicator->progress_phase_at_pause = std::fmod(
        indicator->owner->progress_phase + indicator->progress_phase_offset,
        1.0F);
    indicator->progress_paused = true;
  }
  plainroot::ui::widgets::mark_dirty(indicator->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_progress_indicator_set_style_v1(plainroot_ui_widget *indicator,
                                             uint32_t style) {
  if (!valid_progress(indicator) ||
      (style != PLAINROOT_UI_PROGRESS_STYLE_STANDARD &&
       style != PLAINROOT_UI_PROGRESS_STYLE_WAVY))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (indicator->progress_style != style) {
    indicator->progress_style = style;
    plainroot::ui::widgets::mark_dirty(indicator->owner);
  }
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_progress_indicator_get_style_v1(
    const plainroot_ui_widget *indicator, uint32_t *style) {
  if (!valid_progress(indicator) || style == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *style = indicator->progress_style;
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

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_badge_v1(
    plainroot_ui_widget *widget, uint32_t variant,
    const char *label_utf8, uint32_t label_length,
    const char *accessible_description_utf8,
    uint32_t accessible_description_length) {
  if (!valid_badge_target(widget) ||
      (variant != PLAINROOT_UI_BADGE_DOT &&
       variant != PLAINROOT_UI_BADGE_LABEL) ||
      (variant == PLAINROOT_UI_BADGE_DOT && label_length != 0U) ||
      (variant == PLAINROOT_UI_BADGE_LABEL &&
       (label_utf8 == nullptr || label_length == 0U)) ||
      accessible_description_utf8 == nullptr ||
      accessible_description_length == 0U ||
      (label_length != 0U && label_utf8 == nullptr))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::string label(label_utf8 == nullptr ? "" : label_utf8, label_length);
    std::string description(accessible_description_utf8,
                            accessible_description_length);
    widget->badge_variant = variant;
    widget->badge_label = std::move(label);
    widget->badge_accessible_description = std::move(description);
    plainroot_render_text_layout_destroy(widget->badge_layout);
    widget->badge_layout = nullptr;
    widget->badge_layout_language.clear();
    widget->badge_layout_font_size = 0.0F;
    widget->badge_layout_direction = PLAINROOT_UI_TEXT_DIRECTION_INHERIT;
    plainroot::ui::widgets::mark_dirty(widget->owner);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc &) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" plainroot_ui_result_v1
plainroot_ui_widget_clear_badge_v1(plainroot_ui_widget *widget) {
  if (!valid_badge_target(widget)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (widget->badge_variant != 0U) {
    widget->badge_variant = 0U;
    widget->badge_label.clear();
    widget->badge_accessible_description.clear();
    plainroot_render_text_layout_destroy(widget->badge_layout);
    widget->badge_layout = nullptr;
    plainroot::ui::widgets::mark_dirty(widget->owner);
  }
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
    plainroot_ui_accessibility_info_v1 information{};
    information.struct_size = sizeof(information);
    if (plainroot_ui_widget_accessibility_v1(snackbar, &information) ==
            PLAINROOT_UI_RESULT_OK &&
        information.name_utf8 != nullptr && information.name_length != 0U) {
      (void)plainroot_ui_context_announce_accessibility_v1(
          context, snackbar, information.name_utf8, information.name_length,
          PLAINROOT_UI_ACCESSIBILITY_ANNOUNCEMENT_POLITE);
    }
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
