#include <plainroot/ui/motion.h>

#include "test_support.hpp"

#include <limits>

using ui_test::near;
using ui_test::require;

namespace {

plainroot_ui_motion_policy_v1 policy(float scale = 1.0F,
                                     uint32_t reduced_motion = 0U) {
  return {sizeof(plainroot_ui_motion_policy_v1), scale, reduced_motion};
}

plainroot_ui_transition_state_v1 state(float progress = 0.0F) {
  plainroot_ui_transition_state_v1 result{};
  result.struct_size = sizeof(result);
  result.progress = progress;
  return result;
}

plainroot_ui_transition_options_v1 options(
    uint32_t pattern = PLAINROOT_UI_TRANSITION_FADE,
    uint32_t axis = PLAINROOT_UI_TRANSITION_AXIS_NONE,
    uint32_t direction = PLAINROOT_UI_TRANSITION_FORWARD,
    uint32_t entering = 1U,
    uint32_t easing = PLAINROOT_UI_TRANSITION_EASING_LINEAR,
    float duration = 1.0F) {
  return {sizeof(plainroot_ui_transition_options_v1), pattern, axis,
          direction, entering, easing, duration};
}

bool same_state(const plainroot_ui_transition_state_v1& lhs,
                const plainroot_ui_transition_state_v1& rhs) {
  return lhs.struct_size == rhs.struct_size &&
         lhs.progress == rhs.progress &&
         lhs.from_progress == rhs.from_progress &&
         lhs.to_progress == rhs.to_progress &&
         lhs.elapsed_seconds == rhs.elapsed_seconds &&
         lhs.duration_seconds == rhs.duration_seconds &&
         lhs.status == rhs.status && lhs.pattern == rhs.pattern &&
         lhs.axis == rhs.axis && lhs.direction == rhs.direction &&
         lhs.easing == rhs.easing;
}

bool begin(plainroot_ui_transition_state_v1* transition,
           const plainroot_ui_transition_options_v1* request,
           const plainroot_ui_motion_policy_v1* motion_policy) {
  return plainroot_ui_transition_begin_v1(request, motion_policy, transition) ==
         PLAINROOT_UI_RESULT_OK;
}

bool advance(plainroot_ui_transition_state_v1* transition,
             const plainroot_ui_motion_policy_v1* motion_policy,
             float delta_seconds, uint32_t* finished) {
  return plainroot_ui_transition_advance_v1(motion_policy, delta_seconds,
                                             transition, finished) ==
         PLAINROOT_UI_RESULT_OK;
}

bool deterministic_timeline_and_endpoints() {
  auto transition = state(0.2F);
  const auto request = options();
  const auto motion_policy = policy();
  if (!require(begin(&transition, &request, &motion_policy) &&
                   transition.status == PLAINROOT_UI_TRANSITION_RUNNING &&
                   near(transition.progress, 0.2F) &&
                   near(transition.from_progress, 0.2F) &&
                   near(transition.to_progress, 1.0F) &&
                   near(transition.elapsed_seconds, 0.0F) &&
                   near(transition.duration_seconds, 1.0F),
               "begin records the normalized timeline and target endpoint"))
    return false;

  uint32_t finished = 77U;
  if (!require(advance(&transition, &motion_policy, 0.0F, &finished) &&
                   finished == 0U &&
                   transition.status == PLAINROOT_UI_TRANSITION_RUNNING &&
                   near(transition.progress, 0.2F) &&
                   near(transition.elapsed_seconds, 0.0F),
               "zero elapsed time leaves a running transition unchanged"))
    return false;

  if (!require(advance(&transition, &motion_policy, 0.25F, &finished) &&
                   finished == 0U && near(transition.progress, 0.4F) &&
                   near(transition.elapsed_seconds, 0.25F),
               "linear easing advances from the current progress"))
    return false;

  if (!require(advance(&transition, &motion_policy, 0.75F, &finished) &&
                   finished == 1U &&
                   transition.status == PLAINROOT_UI_TRANSITION_COMPLETED &&
                   near(transition.progress, 1.0F) &&
                   near(transition.elapsed_seconds, 1.0F),
               "the terminal step clamps to the exact destination"))
    return false;

  const auto completed = transition;
  return require(advance(&transition, &motion_policy, 0.5F, &finished) &&
                     finished == 0U && same_state(transition, completed),
                 "advancing a completed transition is idempotent");
}

bool reversal_and_cancellation() {
  const auto motion_policy = policy();
  auto transition = state(0.4F);
  const auto exit = options(PLAINROOT_UI_TRANSITION_FADE,
                            PLAINROOT_UI_TRANSITION_AXIS_NONE,
                            PLAINROOT_UI_TRANSITION_BACKWARD, 0U);
  uint32_t finished = 0U;
  if (!require(begin(&transition, &exit, &motion_policy) &&
                   advance(&transition, &motion_policy, 0.25F, &finished) &&
                   finished == 0U && near(transition.progress, 0.3F),
               "an exit transition moves toward the hidden endpoint"))
    return false;

  const float interrupted_progress = transition.progress;
  const auto enter = options(PLAINROOT_UI_TRANSITION_FADE,
                             PLAINROOT_UI_TRANSITION_AXIS_NONE,
                             PLAINROOT_UI_TRANSITION_FORWARD, 1U);
  if (!require(begin(&transition, &enter, &motion_policy) &&
                   transition.status == PLAINROOT_UI_TRANSITION_RUNNING &&
                   near(transition.progress, interrupted_progress) &&
                   near(transition.from_progress, interrupted_progress) &&
                   near(transition.to_progress, 1.0F) &&
                   advance(&transition, &motion_policy, 0.5F, &finished) &&
                   finished == 0U && near(transition.progress, 0.65F),
               "reversal starts continuously from the interrupted progress"))
    return false;

  if (!require(plainroot_ui_transition_cancel_v1(&transition) ==
                   PLAINROOT_UI_RESULT_OK &&
                   transition.status == PLAINROOT_UI_TRANSITION_CANCELLED &&
                   near(transition.progress, 0.65F),
               "cancellation preserves the current visual progress"))
    return false;
  const auto cancelled = transition;
  if (!require(plainroot_ui_transition_cancel_v1(&transition) ==
                   PLAINROOT_UI_RESULT_OK &&
                   same_state(transition, cancelled) &&
                   advance(&transition, &motion_policy, 0.5F, &finished) &&
                   finished == 0U && same_state(transition, cancelled),
               "cancellation is idempotent and prevents further advancement"))
    return false;

  const auto restart_exit = options(PLAINROOT_UI_TRANSITION_FADE,
                                    PLAINROOT_UI_TRANSITION_AXIS_NONE,
                                    PLAINROOT_UI_TRANSITION_BACKWARD, 0U);
  return require(begin(&transition, &restart_exit, &motion_policy) &&
                     near(transition.progress, 0.65F) &&
                     near(transition.from_progress, 0.65F) &&
                     near(transition.to_progress, 0.0F),
                 "a new request starts from the cancelled visual position");
}

bool durations_and_motion_policy() {
  auto slow_fade = state();
  const auto default_fade = options(
      PLAINROOT_UI_TRANSITION_FADE, PLAINROOT_UI_TRANSITION_AXIS_NONE,
      PLAINROOT_UI_TRANSITION_FORWARD, 1U,
      PLAINROOT_UI_TRANSITION_EASING_LINEAR, 0.0F);
  const auto double_duration = policy(2.0F);
  uint32_t finished = 0U;
  if (!require(begin(&slow_fade, &default_fade, &double_duration) &&
                   near(slow_fade.duration_seconds, 0.3F) &&
                   advance(&slow_fade, &double_duration, 0.15F, &finished) &&
                   finished == 0U && near(slow_fade.progress, 0.5F),
               "default fade timing scales as a duration multiplier"))
    return false;

  auto scaled_fade_through = state();
  const auto default_fade_through = options(
      PLAINROOT_UI_TRANSITION_FADE_THROUGH,
      PLAINROOT_UI_TRANSITION_AXIS_NONE, PLAINROOT_UI_TRANSITION_FORWARD,
      1U, PLAINROOT_UI_TRANSITION_EASING_LINEAR, 0.0F);
  const auto half_duration = policy(0.5F);
  if (!require(begin(&scaled_fade_through, &default_fade_through,
                    &half_duration) &&
                   near(scaled_fade_through.duration_seconds, 0.15F),
               "non-fade patterns use the shared default duration"))
    return false;

  auto large_delta = state(0.25F);
  const auto short_transition = options(
      PLAINROOT_UI_TRANSITION_CROSSFADE,
      PLAINROOT_UI_TRANSITION_AXIS_NONE, PLAINROOT_UI_TRANSITION_FORWARD,
      1U, PLAINROOT_UI_TRANSITION_EASING_LINEAR, 0.2F);
  const auto normal_policy = policy();
  if (!require(begin(&large_delta, &short_transition, &normal_policy) &&
                   advance(&large_delta, &normal_policy, 1.0F, &finished) &&
                   finished == 1U &&
                   large_delta.status == PLAINROOT_UI_TRANSITION_COMPLETED &&
                   near(large_delta.progress, 1.0F) &&
                   near(large_delta.elapsed_seconds, 0.2F),
               "a large accepted frame delta clamps to the phase boundary"))
    return false;

  auto reduced_at_begin = state();
  const auto reduced_policy = policy(1.0F, 1U);
  if (!require(begin(&reduced_at_begin, &short_transition, &reduced_policy) &&
                   reduced_at_begin.status ==
                       PLAINROOT_UI_TRANSITION_COMPLETED &&
                   near(reduced_at_begin.progress, 1.0F),
               "reduced motion completes new transitions immediately"))
    return false;

  auto zero_scale = state(0.35F);
  const auto zero_policy = policy(0.0F);
  if (!require(begin(&zero_scale, &short_transition, &zero_policy) &&
                   zero_scale.status == PLAINROOT_UI_TRANSITION_COMPLETED &&
                   near(zero_scale.progress, 1.0F),
               "zero motion scale completes new transitions immediately"))
    return false;

  auto disabled_mid_transition = state();
  if (!require(begin(&disabled_mid_transition, &short_transition,
                     &normal_policy) &&
                   advance(&disabled_mid_transition, &normal_policy, 0.05F,
                           &finished) &&
                   finished == 0U &&
                   plainroot_ui_transition_advance_v1(
                       &reduced_policy, 0.0F, &disabled_mid_transition,
                       &finished) == PLAINROOT_UI_RESULT_OK &&
                   finished == 1U &&
                   disabled_mid_transition.status ==
                       PLAINROOT_UI_TRANSITION_COMPLETED &&
                   near(disabled_mid_transition.progress, 1.0F),
               "enabling reduced motion mid-transition settles immediately"))
    return false;

  const uint32_t easings[] = {
      PLAINROOT_UI_TRANSITION_EASING_STANDARD,
      PLAINROOT_UI_TRANSITION_EASING_STANDARD_DECELERATE,
      PLAINROOT_UI_TRANSITION_EASING_STANDARD_ACCELERATE,
      PLAINROOT_UI_TRANSITION_EASING_LINEAR,
  };
  for (const auto easing : easings) {
    auto eased = state();
    auto eased_request = short_transition;
    eased_request.easing = easing;
    if (!require(begin(&eased, &eased_request, &normal_policy),
                 "each documented easing starts successfully"))
      return false;
    float previous = eased.progress;
    for (uint32_t step = 0U; step < 2U; ++step) {
      const uint32_t expected_finished = step == 1U ? 1U : 0U;
      if (!require(advance(&eased, &normal_policy, 0.1F, &finished) &&
                       finished == expected_finished &&
                       eased.progress >= previous &&
                       eased.progress >= 0.0F && eased.progress <= 1.0F,
                   "easing remains monotonic and bounded between endpoints"))
        return false;
      previous = eased.progress;
    }
    if (!require(eased.status == PLAINROOT_UI_TRANSITION_COMPLETED &&
                     near(eased.progress, 1.0F),
                 "each easing reaches the exact destination at completion"))
      return false;
  }
  return true;
}

bool failures_are_atomic() {
  auto transition = state(0.25F);
  transition.from_progress = 0.1F;
  transition.to_progress = 0.9F;
  transition.elapsed_seconds = 0.2F;
  transition.duration_seconds = 0.8F;
  transition.status = PLAINROOT_UI_TRANSITION_RUNNING;
  transition.pattern = PLAINROOT_UI_TRANSITION_FADE;
  transition.axis = PLAINROOT_UI_TRANSITION_AXIS_NONE;
  transition.direction = PLAINROOT_UI_TRANSITION_FORWARD;
  transition.easing = PLAINROOT_UI_TRANSITION_EASING_LINEAR;
  const auto original = transition;
  const auto motion_policy = policy();

  auto bad_axis = options();
  bad_axis.axis = PLAINROOT_UI_TRANSITION_AXIS_INLINE;
  if (!require(plainroot_ui_transition_begin_v1(&bad_axis, &motion_policy,
                                               &transition) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
                   same_state(transition, original),
               "invalid begin options leave transition state unchanged"))
    return false;

  auto bad_duration = options();
  bad_duration.duration_seconds =
      std::numeric_limits<float>::quiet_NaN();
  if (!require(plainroot_ui_transition_begin_v1(&bad_duration, &motion_policy,
                                               &transition) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
                   same_state(transition, original),
               "non-finite duration leaves transition state unchanged"))
    return false;

  uint32_t finished = 19U;
  if (!require(plainroot_ui_transition_advance_v1(
                   &motion_policy, 1.01F, &transition, &finished) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
                   same_state(transition, original) && finished == 19U,
               "invalid frame delta preserves state and output parameters"))
    return false;

  const auto invalid_policy = policy(2.01F);
  if (!require(plainroot_ui_transition_advance_v1(
                   &invalid_policy, 0.1F, &transition, &finished) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
                   same_state(transition, original) && finished == 19U,
               "invalid motion policy preserves state and output parameters"))
    return false;

  auto invalid_state = original;
  invalid_state.progress = 1.1F;
  const auto invalid_state_before = invalid_state;
  if (!require(plainroot_ui_transition_cancel_v1(&invalid_state) ==
                   PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
                   same_state(invalid_state, invalid_state_before),
               "invalid cancellation input remains unchanged"))
    return false;

  return true;
}

}  // namespace

int main() {
  if (!deterministic_timeline_and_endpoints() ||
      !reversal_and_cancellation() || !durations_and_motion_policy() ||
      !failures_are_atomic())
    return 1;
  return 0;
}
