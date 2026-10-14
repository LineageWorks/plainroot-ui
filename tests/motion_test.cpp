#include <plainroot/ui/motion.h>
#include <plainroot/ui/theme.h>

#include "test_support.hpp"

using ui_test::near;
using ui_test::require;

namespace {

plainroot_ui_motion_spring_v1 default_spring() {
  plainroot_ui_motion_spring_v1 spring{};
  spring.struct_size = sizeof(spring);
  plainroot_ui_theme_motion_token_v1(PLAINROOT_UI_MOTION_SCHEME_STANDARD,
                                    PLAINROOT_UI_MOTION_DEFAULT_SPATIAL,
                                    &spring);
  return spring;
}

plainroot_ui_motion_policy_v1 policy(float scale, uint32_t reduced) {
  plainroot_ui_motion_policy_v1 result{};
  result.struct_size = sizeof(result);
  result.motion_scale = scale;
  result.reduced_motion = reduced;
  return result;
}

plainroot_ui_motion_state_v1 state(float value, float velocity = 0.0F) {
  plainroot_ui_motion_state_v1 result{};
  result.struct_size = sizeof(result);
  result.value = value;
  result.velocity = velocity;
  return result;
}

}  // namespace

int main() {
  const auto spring = default_spring();
  const auto normal = policy(1.0F, 0);
  auto normal_state = state(0.0F);
  uint32_t settled = 99;
  if (!require(plainroot_ui_motion_spring_step_v1(
                   &spring, &normal, 1.0F, 1.0F / 60.0F, &normal_state,
                   &settled) == PLAINROOT_UI_RESULT_OK &&
                   settled == 0U && normal_state.value > 0.0F &&
                   normal_state.value < 1.0F,
               "spring step advances toward its target without overshooting"))
    return 1;

  const auto slower = policy(2.0F, 0);
  auto slower_state = state(0.0F);
  if (!require(plainroot_ui_motion_spring_step_v1(
                   &spring, &slower, 1.0F, 1.0F / 60.0F, &slower_state,
                   &settled) == PLAINROOT_UI_RESULT_OK &&
                   slower_state.value < normal_state.value,
               "larger motion scale advances more slowly"))
    return 1;

  auto reduced_state = state(0.0F, 4.0F);
  const auto reduced = policy(1.0F, 1);
  if (!require(plainroot_ui_motion_spring_step_v1(
                   &spring, &reduced, 1.0F, 1.0F / 60.0F, &reduced_state,
                   &settled) == PLAINROOT_UI_RESULT_OK &&
                   settled == 1U && near(reduced_state.value, 1.0F) &&
                   near(reduced_state.velocity, 0.0F),
               "reduced motion snaps to target and clears velocity"))
    return 1;

  auto zero_scale_state = state(-3.0F);
  const auto zero_scale = policy(0.0F, 0);
  if (!require(plainroot_ui_motion_spring_step_v1(
                   &spring, &zero_scale, 2.0F, 0.0F, &zero_scale_state,
                   &settled) == PLAINROOT_UI_RESULT_OK &&
                   settled == 1U && near(zero_scale_state.value, 2.0F),
               "zero motion scale snaps to target"))
    return 1;

  auto completing = state(0.0F);
  bool did_settle = false;
  for (uint32_t frame = 0; frame < 240U; ++frame) {
    if (plainroot_ui_motion_spring_step_v1(
            &spring, &normal, 1.0F, 1.0F / 60.0F, &completing,
            &settled) != PLAINROOT_UI_RESULT_OK) {
      require(false, "spring completes without evaluation errors");
      return 1;
    }
    if (settled != 0U) {
      did_settle = true;
      break;
    }
  }
  if (!require(did_settle && near(completing.value, 1.0F) &&
                   near(completing.velocity, 0.0F),
               "spring eventually settles exactly at target"))
    return 1;

  auto unchanged = state(3.0F, 2.0F);
  const auto bad_policy = policy(2.1F, 0);
  settled = 77U;
  return require(plainroot_ui_motion_spring_step_v1(
                     &spring, &bad_policy, 5.0F, 0.016F, &unchanged,
                     &settled) == PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
                     near(unchanged.value, 3.0F) &&
                     near(unchanged.velocity, 2.0F) && settled == 77U,
                 "invalid policy leaves state and settled output unchanged")
             ? 0
             : 1;
}
