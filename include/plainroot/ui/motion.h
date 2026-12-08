/**
 * @file
 * @brief Motion policy, transition configuration, and animation state for widgets.
 */

#ifndef PLAINROOT_UI_MOTION_H
#define PLAINROOT_UI_MOTION_H

#include <plainroot/ui/widgets.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Motion evaluation is deterministic and backend-neutral. Callers advance it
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

/** Advances a unit-mass spring toward `target` by `delta_seconds` (0..1 second).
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

typedef enum plainroot_ui_transition_pattern_v1 {
  PLAINROOT_UI_TRANSITION_FADE = 1,
  PLAINROOT_UI_TRANSITION_FADE_THROUGH = 2,
  PLAINROOT_UI_TRANSITION_CROSSFADE = 3,
  PLAINROOT_UI_TRANSITION_SHARED_AXIS = 4,
} plainroot_ui_transition_pattern_v1;

typedef enum plainroot_ui_transition_axis_v1 {
  PLAINROOT_UI_TRANSITION_AXIS_NONE = 0,
  PLAINROOT_UI_TRANSITION_AXIS_INLINE = 1,
  PLAINROOT_UI_TRANSITION_AXIS_BLOCK = 2,
} plainroot_ui_transition_axis_v1;

typedef enum plainroot_ui_transition_direction_v1 {
  PLAINROOT_UI_TRANSITION_FORWARD = 1,
  PLAINROOT_UI_TRANSITION_BACKWARD = 2,
} plainroot_ui_transition_direction_v1;

typedef enum plainroot_ui_transition_easing_v1 {
  PLAINROOT_UI_TRANSITION_EASING_STANDARD = 1,
  PLAINROOT_UI_TRANSITION_EASING_STANDARD_DECELERATE = 2,
  PLAINROOT_UI_TRANSITION_EASING_STANDARD_ACCELERATE = 3,
  PLAINROOT_UI_TRANSITION_EASING_LINEAR = 4,
} plainroot_ui_transition_easing_v1;

typedef enum plainroot_ui_transition_status_v1 {
  PLAINROOT_UI_TRANSITION_IDLE = 0,
  PLAINROOT_UI_TRANSITION_RUNNING = 1,
  PLAINROOT_UI_TRANSITION_COMPLETED = 2,
  PLAINROOT_UI_TRANSITION_CANCELLED = 3,
} plainroot_ui_transition_status_v1;

/** A transition is a deterministic normalized timeline. A zero duration uses
 * the semantic default for its pattern (fade: 150 ms; the other patterns:
 * 300 ms). Positive durations override that default. `entering` selects the
 * target endpoint; the state's current progress is the starting endpoint, so
 * calling begin again retargets or reverses smoothly from the current value. */
typedef struct plainroot_ui_transition_options_v1 {
  uint32_t struct_size;
  uint32_t pattern;
  uint32_t axis;
  uint32_t direction;
  uint32_t entering;
  uint32_t easing;
  float duration_seconds;
} plainroot_ui_transition_options_v1;

/** Select a view with a visual transition. The old and new pages are retained
 * for rendering until completion; only the selected page is interactive.
 * With zero duration, transitions use the theme's default spring token:
 * spatial for shared-axis movement and effects for fades. A positive duration
 * uses the deterministic timeline described by transition_begin_v1().
 * Repeated requests settle the previous visual pair before starting the
 * latest selection. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_view_switcher_set_active_transition_v1(
    plainroot_ui_widget *switcher, uint32_t index,
    const plainroot_ui_transition_options_v1 *options);
/** Tabs use the same retained-page transition behavior while keeping their
 * tab strip stationary. Only the selected page receives input and focus. An
 * immediate selection, including keyboard or pointer selection, cancels an
 * in-progress retained-page transition and shows the newly selected page. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_tabs_set_active_transition_v1(
    plainroot_ui_widget *tabs, uint32_t index,
    const plainroot_ui_transition_options_v1 *options);
/** Opts a widget subtree into a presence transition. Hidden subtrees stop
 * receiving input immediately and are removed from rendering when exit ends. */
PLAINROOT_UI_API plainroot_ui_result_v1
plainroot_ui_widget_set_visible_transition_v1(
    plainroot_ui_widget *widget, uint8_t visible,
    const plainroot_ui_transition_options_v1 *options);

typedef struct plainroot_ui_transition_state_v1 {
  uint32_t struct_size;
  float progress;
  float from_progress;
  float to_progress;
  float elapsed_seconds;
  float duration_seconds;
  uint32_t status;
  uint32_t pattern;
  uint32_t axis;
  uint32_t direction;
  uint32_t easing;
} plainroot_ui_transition_state_v1;

/** Begin uses the theme motion policy. Reduced motion or a zero scale completes
 * immediately. The caller initializes state->struct_size and progress (0..1).
 * State is unchanged on failure. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_transition_begin_v1(
    const plainroot_ui_transition_options_v1 *options,
    const plainroot_ui_motion_policy_v1 *policy,
    plainroot_ui_transition_state_v1 *state);

/** Advances by elapsed wall time. Scale is a duration multiplier: larger
 * values run slower. `finished` is one only on the step that completes the
 * transition, including when reduced motion is enabled mid-transition. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_transition_advance_v1(
    const plainroot_ui_motion_policy_v1 *policy, float delta_seconds,
    plainroot_ui_transition_state_v1 *state, uint32_t *finished);

/** Cancellation preserves the current progress and is idempotent for terminal
 * states. A subsequent begin starts a new request from that progress. */
PLAINROOT_UI_API plainroot_ui_result_v1 plainroot_ui_transition_cancel_v1(
    plainroot_ui_transition_state_v1 *state);

/** Advances built-in widget animations. `needs_redraw` is set when the visual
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
