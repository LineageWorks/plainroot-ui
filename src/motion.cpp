#include <plainroot/ui/motion.h>

#include "widgets_internal.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {

bool finite(float value) { return std::isfinite(value); }

bool valid_policy(const plainroot_ui_motion_policy_v1* policy) {
  return policy != nullptr && policy->struct_size >= sizeof(*policy) &&
         finite(policy->motion_scale) && policy->motion_scale >= 0.0F &&
         policy->motion_scale <= 2.0F && policy->reduced_motion <= 1U;
}

double cubic(double t, double p1, double p2) {
  const double inverse = 1.0 - t;
  return 3.0 * inverse * inverse * t * p1 +
         3.0 * inverse * t * t * p2 + t * t * t;
}

double ease(uint32_t easing, double progress) {
  if (easing == PLAINROOT_UI_TRANSITION_EASING_LINEAR) return progress;
  const double x1 = easing == PLAINROOT_UI_TRANSITION_EASING_STANDARD ? 0.2 :
                    easing == PLAINROOT_UI_TRANSITION_EASING_STANDARD_DECELERATE ? 0.0 : 0.3;
  const double x2 = easing == PLAINROOT_UI_TRANSITION_EASING_STANDARD ? 0.0 :
                    easing == PLAINROOT_UI_TRANSITION_EASING_STANDARD_DECELERATE ? 0.0 : 1.0;
  const double y1 = 0.0;
  const double y2 = 1.0;
  double low = 0.0;
  double high = 1.0;
  for (uint32_t iteration = 0; iteration < 24U; ++iteration) {
    const double middle = (low + high) * 0.5;
    if (cubic(middle, x1, x2) < progress) low = middle;
    else high = middle;
  }
  return cubic((low + high) * 0.5, y1, y2);
}

bool valid_transition_state(const plainroot_ui_transition_state_v1* state) {
  return state != nullptr && state->struct_size >= sizeof(*state) &&
         finite(state->progress) && state->progress >= 0.0F &&
         state->progress <= 1.0F && finite(state->from_progress) &&
         state->from_progress >= 0.0F && state->from_progress <= 1.0F &&
         finite(state->to_progress) && state->to_progress >= 0.0F &&
         state->to_progress <= 1.0F && finite(state->elapsed_seconds) &&
         state->elapsed_seconds >= 0.0F && finite(state->duration_seconds) &&
         state->duration_seconds >= 0.0F &&
         state->status <= PLAINROOT_UI_TRANSITION_CANCELLED;
}

bool is_within(const plainroot_ui_widget* widget,
               const plainroot_ui_widget* ancestor) {
  for (auto* current = widget; current != nullptr; current = current->parent)
    if (current == ancestor) return true;
  return false;
}

}  // namespace

plainroot_ui_result_v1 plainroot_ui_transition_begin_v1(
    const plainroot_ui_transition_options_v1* options,
    const plainroot_ui_motion_policy_v1* policy,
    plainroot_ui_transition_state_v1* state) {
  if (options == nullptr || state == nullptr ||
      options->struct_size < sizeof(*options) ||
      state->struct_size < sizeof(*state) || !valid_policy(policy) ||
      options->pattern < PLAINROOT_UI_TRANSITION_FADE ||
      options->pattern > PLAINROOT_UI_TRANSITION_SHARED_AXIS ||
      options->direction < PLAINROOT_UI_TRANSITION_FORWARD ||
      options->direction > PLAINROOT_UI_TRANSITION_BACKWARD ||
      options->entering > 1U ||
      options->easing < PLAINROOT_UI_TRANSITION_EASING_STANDARD ||
      options->easing > PLAINROOT_UI_TRANSITION_EASING_LINEAR ||
      !finite(options->duration_seconds) || options->duration_seconds < 0.0F ||
      options->duration_seconds > 60.0F || !finite(state->progress) ||
      state->progress < 0.0F || state->progress > 1.0F)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  const bool spatial = options->pattern == PLAINROOT_UI_TRANSITION_SHARED_AXIS;
  if ((spatial && (options->axis != PLAINROOT_UI_TRANSITION_AXIS_INLINE &&
                   options->axis != PLAINROOT_UI_TRANSITION_AXIS_BLOCK)) ||
      (!spatial && options->axis != PLAINROOT_UI_TRANSITION_AXIS_NONE))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  auto next = *state;
  next.from_progress = state->progress;
  next.to_progress = options->entering != 0U ? 1.0F : 0.0F;
  next.elapsed_seconds = 0.0F;
  const float default_duration =
      options->pattern == PLAINROOT_UI_TRANSITION_FADE ? 0.15F : 0.30F;
  next.duration_seconds = (options->duration_seconds == 0.0F
                               ? default_duration
                               : options->duration_seconds) *
                          policy->motion_scale;
  next.pattern = options->pattern;
  next.axis = options->axis;
  next.direction = options->direction;
  next.easing = options->easing;
  if (policy->reduced_motion != 0U || next.duration_seconds == 0.0F ||
      next.from_progress == next.to_progress) {
    next.progress = next.to_progress;
    next.status = PLAINROOT_UI_TRANSITION_COMPLETED;
  } else {
    next.status = PLAINROOT_UI_TRANSITION_RUNNING;
  }
  *state = next;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_transition_advance_v1(
    const plainroot_ui_motion_policy_v1* policy, float delta_seconds,
    plainroot_ui_transition_state_v1* state, uint32_t* finished) {
  if (!valid_policy(policy) || state == nullptr || finished == nullptr ||
      !valid_transition_state(state) || !finite(delta_seconds) ||
      delta_seconds < 0.0F || delta_seconds > 1.0F)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  auto next = *state;
  const bool was_running = next.status == PLAINROOT_UI_TRANSITION_RUNNING;
  uint32_t did_finish = 0U;
  if (was_running && (policy->reduced_motion != 0U ||
                      policy->motion_scale == 0.0F)) {
    next.progress = next.to_progress;
    next.elapsed_seconds = next.duration_seconds;
    next.status = PLAINROOT_UI_TRANSITION_COMPLETED;
    did_finish = 1U;
  } else if (was_running) {
    next.elapsed_seconds = std::min(next.duration_seconds,
                                    next.elapsed_seconds + delta_seconds);
    const double linear = next.duration_seconds == 0.0F
                              ? 1.0
                              : next.elapsed_seconds / next.duration_seconds;
    const double curved = ease(next.easing, std::clamp(linear, 0.0, 1.0));
    next.progress = static_cast<float>(next.from_progress +
        (next.to_progress - next.from_progress) * curved);
    if (next.elapsed_seconds >= next.duration_seconds) {
      next.progress = next.to_progress;
      next.status = PLAINROOT_UI_TRANSITION_COMPLETED;
      did_finish = 1U;
    }
  }
  *state = next;
  *finished = did_finish;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_transition_cancel_v1(
    plainroot_ui_transition_state_v1* state) {
  if (!valid_transition_state(state))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (state->status == PLAINROOT_UI_TRANSITION_RUNNING)
    state->status = PLAINROOT_UI_TRANSITION_CANCELLED;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_visible_v1(
    plainroot_ui_widget* widget, uint8_t visible) {
  if (widget == nullptr || widget->owner == nullptr || visible > 1U)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  widget->presence_visible = visible != 0U;
  widget->presence_transition_animating = false;
  widget->presence_transition = {};
  widget->presence_transition.struct_size = sizeof(widget->presence_transition);
  widget->presence_transition.progress = visible != 0U ? 1.0F : 0.0F;
  widget->presence_transition.status = PLAINROOT_UI_TRANSITION_COMPLETED;
  auto* context = widget->owner;
  if (visible == 0U) {
    if (is_within(context->focused, widget)) context->focused = nullptr;
    if (is_within(context->hovered, widget)) context->hovered = nullptr;
    if (is_within(context->pressed, widget)) context->pressed = nullptr;
    if (is_within(context->keyboard_pressed, widget))
      context->keyboard_pressed = nullptr;
    if (is_within(context->scroll_drag_widget, widget))
      context->scroll_drag_widget = nullptr;
    context->accessibility_tree_changed = true;
  }
  plainroot::ui::widgets::mark_dirty(context);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_get_visible_v1(
    const plainroot_ui_widget* widget, uint8_t* visible) {
  if (widget == nullptr || visible == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *visible = widget->presence_visible ? 1U : 0U;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_widget_set_visible_transition_v1(
    plainroot_ui_widget* widget, uint8_t visible,
    const plainroot_ui_transition_options_v1* options) {
  if (widget == nullptr || widget->owner == nullptr || visible > 1U ||
      options == nullptr || options->struct_size < sizeof(*options))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if ((widget->presence_visible == (visible != 0U)) &&
      !widget->presence_transition_animating)
    return PLAINROOT_UI_RESULT_OK;

  plainroot_ui_motion_policy_v1 policy{};
  policy.struct_size = sizeof(policy);
  policy.motion_scale = widget->owner->theme.motion_scale;
  policy.reduced_motion = widget->owner->theme.reduced_motion;
  auto state = widget->presence_transition;
  if (state.struct_size < sizeof(state)) {
    state = {};
    state.struct_size = sizeof(state);
    state.progress = widget->presence_visible ? 1.0F : 0.0F;
  }
  auto request = *options;
  request.entering = visible;
  const auto result = plainroot_ui_transition_begin_v1(&request, &policy, &state);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  widget->presence_visible = visible != 0U;
  if (visible == 0U) {
    auto* context = widget->owner;
    if (is_within(context->focused, widget)) context->focused = nullptr;
    if (is_within(context->hovered, widget)) context->hovered = nullptr;
    if (is_within(context->pressed, widget)) context->pressed = nullptr;
    if (is_within(context->keyboard_pressed, widget))
      context->keyboard_pressed = nullptr;
    if (is_within(context->scroll_drag_widget, widget))
      context->scroll_drag_widget = nullptr;
    context->accessibility_tree_changed = true;
  }
  widget->presence_transition = state;
  widget->presence_transition_animating =
      state.status == PLAINROOT_UI_TRANSITION_RUNNING;
  widget->owner->has_active_animations =
      widget->owner->has_active_animations ||
      widget->presence_transition_animating;
  plainroot::ui::widgets::mark_dirty(widget->owner);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_motion_spring_step_v1(
    const plainroot_ui_motion_spring_v1* spring,
    const plainroot_ui_motion_policy_v1* policy, float target,
    float delta_seconds, plainroot_ui_motion_state_v1* state,
    uint32_t* settled) {
  if (spring == nullptr || policy == nullptr || state == nullptr ||
      settled == nullptr || spring->struct_size < sizeof(*spring) ||
      policy->struct_size < sizeof(*policy) ||
      state->struct_size < sizeof(*state) || !finite(spring->stiffness) ||
      spring->stiffness <= 0.0F || spring->stiffness > 1000000.0F ||
      !finite(spring->damping_ratio) || spring->damping_ratio < 0.0F ||
      spring->damping_ratio > 1000.0F || !finite(policy->motion_scale) ||
      policy->motion_scale < 0.0F || policy->motion_scale > 2.0F ||
      policy->reduced_motion > 1U || !finite(target) ||
      !finite(delta_seconds) || delta_seconds < 0.0F ||
      delta_seconds > 1.0F || !finite(state->value) ||
      !finite(state->velocity)) {
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }

  auto next = *state;
  bool is_settled = false;
  if (policy->reduced_motion != 0U || policy->motion_scale == 0.0F) {
    next.value = target;
    next.velocity = 0.0F;
    is_settled = true;
  } else {
    const double omega = std::sqrt(static_cast<double>(spring->stiffness));
    const double zeta = static_cast<double>(spring->damping_ratio);
    const double elapsed = static_cast<double>(delta_seconds) /
                           static_cast<double>(policy->motion_scale);
    const double displacement = static_cast<double>(state->value) - target;
    const double velocity = state->velocity;
    double next_displacement = displacement;
    double next_velocity = velocity;

    if (zeta < 1.0 - 1.0e-4) {
      const double damped_omega = omega * std::sqrt(1.0 - zeta * zeta);
      const double a = displacement;
      const double b = (velocity + zeta * omega * displacement) /
                       damped_omega;
      const double angle = damped_omega * elapsed;
      const double cosine = std::cos(angle);
      const double sine = std::sin(angle);
      const double envelope = std::exp(-zeta * omega * elapsed);
      const double oscillation = a * cosine + b * sine;
      next_displacement = envelope * oscillation;
      next_velocity = envelope *
                      (-zeta * omega * oscillation - a * damped_omega * sine +
                       b * damped_omega * cosine);
    } else if (zeta <= 1.0 + 1.0e-4) {
      const double coefficient = velocity + omega * displacement;
      const double envelope = std::exp(-omega * elapsed);
      next_displacement = (displacement + coefficient * elapsed) * envelope;
      next_velocity =
          (velocity - omega * coefficient * elapsed) * envelope;
    } else {
      const double root = std::sqrt(zeta * zeta - 1.0);
      const double r1 = -omega * (zeta - root);
      const double r2 = -omega * (zeta + root);
      const double c1 = (velocity - r2 * displacement) / (r1 - r2);
      const double c2 = (r1 * displacement - velocity) / (r1 - r2);
      const double term1 = c1 * std::exp(r1 * elapsed);
      const double term2 = c2 * std::exp(r2 * elapsed);
      next_displacement = term1 + term2;
      next_velocity = r1 * term1 + r2 * term2;
    }

    const double value = static_cast<double>(target) + next_displacement;
    if (!std::isfinite(value) || !std::isfinite(next_velocity) ||
        std::abs(value) > std::numeric_limits<float>::max() ||
        std::abs(next_velocity) > std::numeric_limits<float>::max()) {
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
    next.value = static_cast<float>(value);
    next.velocity = static_cast<float>(next_velocity);

    constexpr float kPositionEpsilon = 0.001F;
    constexpr float kVelocityEpsilon = 0.001F;
    is_settled = std::abs(next.value - target) <= kPositionEpsilon &&
                 std::abs(next.velocity) <= kVelocityEpsilon;
    if (is_settled) {
      next.value = target;
      next.velocity = 0.0F;
    }
  }

  *state = next;
  *settled = is_settled ? 1U : 0U;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_context_advance_animations_v1(
    plainroot_ui_context* context, float delta_seconds,
    uint32_t* needs_redraw, uint32_t* has_active_animations) {
  if (context == nullptr || needs_redraw == nullptr ||
      has_active_animations == nullptr || !finite(delta_seconds) ||
      delta_seconds < 0.0F || delta_seconds > 1.0F)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot::ui::widgets::context_operation_scope operation(context);

  if (!context->has_active_animations) {
    *needs_redraw = 0U;
    *has_active_animations = 0U;
    return PLAINROOT_UI_RESULT_OK;
  }

  plainroot_ui_motion_spring_v1 spring{};
  spring.struct_size = sizeof(spring);
  if (plainroot_ui_theme_motion_token_v1(
          context->motion_scheme, PLAINROOT_UI_MOTION_DEFAULT_SPATIAL,
          &spring) != PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  plainroot_ui_motion_policy_v1 policy{};
  policy.struct_size = sizeof(policy);
  policy.motion_scale = context->theme.motion_scale;
  policy.reduced_motion = context->theme.reduced_motion;

  plainroot_ui_motion_spring_v1 effects_spring{};
  effects_spring.struct_size = sizeof(effects_spring);
  if (plainroot_ui_theme_motion_token_v1(
          context->motion_scheme, PLAINROOT_UI_MOTION_FAST_EFFECTS,
          &effects_spring) != PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  bool redraw = false;
  bool active = false;
  bool has_indeterminate_progress = false;
  for (const auto& owned : context->widgets) {
    if (owned->role == PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR &&
        !owned->progress_determinate && !owned->progress_paused &&
        owned->bounds.width > 0.0F &&
        owned->bounds.height > 0.0F) {
      has_indeterminate_progress = true;
      break;
    }
  }
  if (has_indeterminate_progress && context->theme.reduced_motion == 0U &&
      context->theme.motion_scale > 0.0F) {
    if (delta_seconds > 0.0F) {
      context->progress_phase = std::fmod(
          context->progress_phase + delta_seconds * context->theme.motion_scale,
          1.0F);
      redraw = true;
    }
    active = true;
  }
  if (context->modal_sheet_animating && context->modal_root != nullptr) {
    auto next = context->modal_sheet_transition;
    uint32_t finished = 0;
    const auto result = plainroot_ui_transition_advance_v1(
        &policy, delta_seconds, &next, &finished);
    if (result != PLAINROOT_UI_RESULT_OK) return result;
    redraw = redraw ||
             next.progress != context->modal_sheet_transition.progress;
    context->modal_sheet_transition = next;
    context->modal_sheet_animating = finished == 0U;
    if (finished != 0U && context->modal_sheet_dismissing) {
      const uint32_t reason = context->modal_sheet_pending_dismiss_reason;
      (void)plainroot::ui::widgets::finish_modal_dismiss(context, reason);
      redraw = true;
    }
    active = active || context->modal_sheet_animating;
  }
  for (const auto& owned : context->widgets) {
    auto* widget = owned.get();
    if (widget->presence_transition_animating) {
      uint32_t finished = 0U;
      auto next = widget->presence_transition;
      const auto result = plainroot_ui_transition_advance_v1(
          &policy, delta_seconds, &next, &finished);
      if (result != PLAINROOT_UI_RESULT_OK) return result;
      redraw = redraw || next.progress != widget->presence_transition.progress;
      widget->presence_transition = next;
      widget->presence_transition_animating = finished == 0U;
      if (finished != 0U) redraw = true;
      active = active || widget->presence_transition_animating;
    }
    if (widget->style_opacity_animating) {
      uint32_t finished = 0U;
      auto next = widget->style_opacity_transition;
      const auto result = plainroot_ui_transition_advance_v1(
          &policy, delta_seconds, &next, &finished);
      if (result != PLAINROOT_UI_RESULT_OK) return result;
      widget->style_opacity_transition = next;
      const float progress = std::clamp(next.progress, 0.0F, 1.0F);
      const float opacity = widget->style_opacity_from +
          (widget->style_opacity_to - widget->style_opacity_from) * progress;
      redraw = redraw || opacity != widget->style_opacity;
      widget->style_opacity = opacity;
      widget->style_opacity_animating = finished == 0U;
      if (finished != 0U) {
        widget->style_opacity = widget->style_opacity_to;
        redraw = true;
      }
      active = active || widget->style_opacity_animating;
    }
    const bool interaction_widget =
        widget->role == PLAINROOT_UI_WIDGET_BUTTON ||
        widget->role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON ||
        widget->role == PLAINROOT_UI_WIDGET_CHIP ||
        widget->role == PLAINROOT_UI_WIDGET_SWITCH ||
        widget->role == PLAINROOT_UI_WIDGET_CHECKBOX ||
        widget->role == PLAINROOT_UI_WIDGET_RADIO_BUTTON ||
        widget->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION ||
        widget->navigation_drawer_item;
    if (interaction_widget) {
      if (!widget->interaction_state_initialized) {
        widget->interaction_state_motion.struct_size =
            sizeof(widget->interaction_state_motion);
        widget->interaction_state_motion.value = 0.0F;
        widget->interaction_state_motion.velocity = 0.0F;
        widget->interaction_state_initialized = true;
      }
      const bool pressed = context->pressed == widget ||
                           context->keyboard_pressed == widget;
      const bool hovered = context->hovered == widget;
      const bool focused =
          (widget->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION ||
           widget->navigation_drawer_item) && context->focused == widget;
      const float target = !widget->enabled ? 0.0F
          : pressed ? 0.10F : (hovered || focused) ? 0.08F : 0.0F;
      auto next = widget->interaction_state_motion;
      uint32_t settled = 0U;
      const auto result = plainroot_ui_motion_spring_step_v1(
          &effects_spring, &policy, target, delta_seconds, &next, &settled);
      if (result != PLAINROOT_UI_RESULT_OK) return result;
      redraw = redraw || next.value !=
                             widget->interaction_state_motion.value;
      widget->interaction_state_motion = next;
      active = active || settled == 0U;
    }
    if ((widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
         widget->role == PLAINROOT_UI_WIDGET_TABS) &&
        widget->view_transition_animating) {
      uint32_t finished = 0U;
      if (widget->view_transition_uses_spring) {
        const uint32_t token =
            widget->view_transition.pattern ==
                    PLAINROOT_UI_TRANSITION_SHARED_AXIS
                ? PLAINROOT_UI_MOTION_DEFAULT_SPATIAL
                : PLAINROOT_UI_MOTION_DEFAULT_EFFECTS;
        plainroot_ui_motion_spring_v1 transition_spring{};
        transition_spring.struct_size = sizeof(transition_spring);
        if (plainroot_ui_theme_motion_token_v1(
                context->motion_scheme, token, &transition_spring) !=
            PLAINROOT_UI_RESULT_OK)
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
        auto next_motion = widget->view_transition_motion;
        const auto result = plainroot_ui_motion_spring_step_v1(
            &transition_spring, &policy,
            widget->view_transition.to_progress, delta_seconds,
            &next_motion, &finished);
        if (result != PLAINROOT_UI_RESULT_OK) return result;
        redraw = redraw || next_motion.value !=
                               widget->view_transition_motion.value;
        widget->view_transition_motion = next_motion;
        widget->view_transition.progress = next_motion.value;
        if (finished != 0U) {
          widget->view_transition.progress =
              widget->view_transition.to_progress;
          widget->view_transition.status = PLAINROOT_UI_TRANSITION_COMPLETED;
        }
      } else {
        auto next = widget->view_transition;
        const auto result = plainroot_ui_transition_advance_v1(
            &policy, delta_seconds, &next, &finished);
        if (result != PLAINROOT_UI_RESULT_OK) return result;
        redraw = redraw || next.progress != widget->view_transition.progress;
        widget->view_transition = next;
      }
      widget->view_transition_animating = finished == 0U;
      if (finished != 0U) {
        widget->has_outgoing_view = false;
        widget->view_transition_uses_spring = false;
        redraw = true;
      }
      active = active || widget->view_transition_animating;
    }
    if (widget->role != PLAINROOT_UI_WIDGET_TABS ||
        !widget->tab_indicator_animating)
      continue;

    plainroot_ui_motion_spring_v1 tab_spring{};
    tab_spring.struct_size = sizeof(tab_spring);
    if (plainroot_ui_theme_motion_token_v1(
            context->motion_scheme, PLAINROOT_UI_MOTION_FAST_SPATIAL,
            &tab_spring) != PLAINROOT_UI_RESULT_OK)
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    auto next = widget->tab_indicator_motion;
    uint32_t settled = 0;
    const auto result = plainroot_ui_motion_spring_step_v1(
        &tab_spring, &policy, widget->tab_indicator_target, delta_seconds,
        &next, &settled);
    if (result != PLAINROOT_UI_RESULT_OK) return result;
    redraw = redraw || next.value != widget->tab_indicator_motion.value;
    widget->tab_indicator_motion = next;
    widget->tab_indicator_animating = settled == 0U;
    active = active || widget->tab_indicator_animating;
  }

  const auto now = std::chrono::steady_clock::now();
  if (context->tooltip_refresh_pending) {
    auto* candidate = context->open_menu != nullptr
                          ? nullptr
                          : context->pointer_modality ? context->hovered
                                                      : context->focused;
    if (candidate == nullptr ||
        (context->modal_root != nullptr && !is_within(candidate, context->modal_root)) ||
        (!plainroot::ui::widgets::overflow_tooltip_needed(candidate) &&
         (candidate->tooltip_text.empty() || candidate->tooltip_layout == nullptr)))
      candidate = nullptr;
    if (candidate != context->tooltip_target) {
      redraw = redraw || context->tooltip_visible != nullptr;
      context->tooltip_visible = nullptr;
      context->tooltip_target = candidate;
      context->tooltip_show_at = now + std::chrono::milliseconds(500);
    }
    context->tooltip_refresh_pending = false;
  }
  if (context->tooltip_target != nullptr) {
    if (now >= context->tooltip_show_at) {
      if (context->tooltip_visible != context->tooltip_target) {
        context->tooltip_visible = context->tooltip_target;
        redraw = true;
      }
    } else if (context->tooltip_show_at != std::chrono::steady_clock::time_point::max()) {
      active = true;
    }
  } else if (context->tooltip_visible != nullptr) {
    context->tooltip_visible = nullptr;
    redraw = true;
  }

  for (;;) {
    const auto due = std::find_if(context->pending_clicks.begin(),
                                  context->pending_clicks.end(),
        [](const auto& click) {
          return std::chrono::steady_clock::now() - click.at >=
                 std::chrono::milliseconds(400);
        });
    if (due == context->pending_clicks.end()) break;
    auto* widget = due->widget;
    context->pending_clicks.erase(due);
    if (widget->enabled && widget->pointer_clicked) {
      const auto callback = widget->pointer_clicked;
      void* data = widget->pointer_click_data;
      callback(data, widget);
    }
  }
  if (redraw) plainroot::ui::widgets::mark_dirty(context);
  active = active || !context->pending_clicks.empty() || context->modal_sheet_animating;
  context->has_active_animations = active;
  *needs_redraw = redraw ? 1U : 0U;
  *has_active_animations = active ? 1U : 0U;
  return PLAINROOT_UI_RESULT_OK;
}
