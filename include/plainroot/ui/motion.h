#ifndef PLAINROOT_UI_MOTION_H
#define PLAINROOT_UI_MOTION_H

#include <plainroot/ui/widgets.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Motion evaluation is deterministic and backend-neutral. Callers advance it
 * from their frame loop and request another frame while `settled` is zero. */
typedef struct plainroot_ui_motion_policy_v1 {
  uint32_t struct_size;
  float motion_scale;
  uint32_t reduced_motion;
} plainroot_ui_motion_policy_v1;

typedef struct plainroot_ui_motion_state_v1 {
  uint32_t struct_size;
  float value;
  float velocity;
} plainroot_ui_motion_state_v1;

/* Advances a unit-mass spring toward `target` by `delta_seconds` (0..1 second).
 * The policy accepts motion_scale from 0..2 and reduced_motion as 0 or 1. The
 * spring uses stiffness and damping ratio returned by
 * plainroot_ui_theme_motion_token_v1(). motion_scale changes the effective
 * time step; zero scale and reduced motion snap to the target. `settled` is
 * written only on success. Inputs and state are left unchanged on failure. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_motion_spring_step_v1(
    const plainroot_ui_motion_spring_v1 *spring,
    const plainroot_ui_motion_policy_v1 *policy, float target,
    float delta_seconds, plainroot_ui_motion_state_v1 *state,
    uint32_t *settled);

/* Advances built-in widget animations. `needs_redraw` is set when the visual
 * state changed; `has_active_animations` remains set while another frame is
 * needed. The context is marked dirty when redraw is required. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_context_advance_animations_v1(
    plainroot_ui_context *context, float delta_seconds,
    uint32_t *needs_redraw, uint32_t *has_active_animations);

#ifdef __cplusplus
}
#endif

#endif
