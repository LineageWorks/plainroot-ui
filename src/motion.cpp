#include <plainroot/ui/motion.h>

#include "widgets_internal.hpp"

#include <cmath>
#include <limits>

namespace {

bool finite(float value) { return std::isfinite(value); }

}  // namespace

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
    auto next = context->modal_sheet_motion;
    uint32_t settled = 0;
    const auto result = plainroot_ui_motion_spring_step_v1(
        &spring, &policy, context->modal_sheet_target, delta_seconds, &next,
        &settled);
    if (result != PLAINROOT_UI_RESULT_OK) return result;
    redraw = redraw || next.value != context->modal_sheet_motion.value;
    context->modal_sheet_motion = next;
    context->modal_sheet_animating = settled == 0U;
    if (settled != 0U && context->modal_sheet_dismissing) {
      const uint32_t reason = context->modal_sheet_pending_dismiss_reason;
      (void)plainroot::ui::widgets::finish_modal_dismiss(context, reason);
      redraw = true;
    }
    active = active || context->modal_sheet_animating;
  }
  for (const auto& owned : context->widgets) {
    auto* widget = owned.get();
    if (widget->role != PLAINROOT_UI_WIDGET_TABS ||
        !widget->tab_indicator_animating)
      continue;

    auto next = widget->tab_indicator_motion;
    uint32_t settled = 0;
    const auto result = plainroot_ui_motion_spring_step_v1(
        &spring, &policy, widget->tab_indicator_target, delta_seconds, &next,
        &settled);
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
    if (candidate == nullptr || candidate->tooltip_text.empty() ||
        candidate->tooltip_layout == nullptr)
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
    } else {
      active = true;
    }
  } else if (context->tooltip_visible != nullptr) {
    context->tooltip_visible = nullptr;
    redraw = true;
  }

  if (redraw) plainroot::ui::widgets::mark_dirty(context);
  active = active || context->modal_sheet_animating;
  context->has_active_animations = active;
  *needs_redraw = redraw ? 1U : 0U;
  *has_active_animations = active ? 1U : 0U;
  return PLAINROOT_UI_RESULT_OK;
}
