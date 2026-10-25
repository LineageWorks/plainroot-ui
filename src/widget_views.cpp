#include "widgets_internal.hpp"
#include "material_metrics.hpp"

#include <algorithm>
#include <cmath>

namespace {

bool is_view_switcher(const plainroot_ui_widget* widget) {
  return widget != nullptr &&
      (widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
       widget->role == PLAINROOT_UI_WIDGET_TABS);
}

bool contains_descendant(const plainroot_ui_widget* root,
                         const plainroot_ui_widget* candidate) {
  if (root == nullptr || candidate == nullptr) return false;
  if (root == candidate) return true;
  for (const auto* child : root->children)
    if (contains_descendant(child, candidate)) return true;
  return false;
}

bool contains_indeterminate_progress(const plainroot_ui_widget* root) {
  if (root == nullptr) return false;
  if (root->role == PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR &&
      !root->progress_determinate && !root->progress_paused)
    return true;
  for (const auto* child : root->children)
    if (contains_indeterminate_progress(child)) return true;
  return false;
}

plainroot_ui_result_v1 set_active_transition(
    plainroot_ui_widget* switcher, uint32_t index,
    const plainroot_ui_transition_options_v1* options) {
  if (index >= switcher->children.size() || options == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (switcher->active_index == index) return PLAINROOT_UI_RESULT_OK;

  auto state = plainroot_ui_transition_state_v1{};
  state.struct_size = sizeof(state);
  state.progress = 0.0F;
  plainroot_ui_motion_policy_v1 policy{};
  policy.struct_size = sizeof(policy);
  policy.motion_scale = switcher->owner->theme.motion_scale;
  policy.reduced_motion = switcher->owner->theme.reduced_motion;
  const auto transition_result = plainroot_ui_transition_begin_v1(
      options, &policy, &state);
  if (transition_result != PLAINROOT_UI_RESULT_OK) return transition_result;

  const uint32_t previous_index = switcher->active_index;
  plainroot::ui::widgets::view_switch_set_active_internal(switcher, index);
  switcher->outgoing_view_index = previous_index;
  switcher->view_transition = state;
  switcher->view_transition_uses_spring =
      options->duration_seconds == 0.0F &&
      state.status == PLAINROOT_UI_TRANSITION_RUNNING;
  switcher->view_transition_motion = {};
  switcher->view_transition_motion.struct_size =
      sizeof(switcher->view_transition_motion);
  switcher->view_transition_motion.value = state.progress;
  switcher->view_transition_motion.velocity = 0.0F;
  switcher->view_transition_animating =
      state.status == PLAINROOT_UI_TRANSITION_RUNNING;
  switcher->has_outgoing_view = switcher->view_transition_animating;
  switcher->owner->has_active_animations =
      switcher->owner->has_active_animations ||
      switcher->view_transition_animating;
  plainroot::ui::widgets::mark_dirty(switcher->owner);
  return PLAINROOT_UI_RESULT_OK;
}

}  // namespace

namespace plainroot::ui::widgets {

float tabs_header_height_internal(const plainroot_ui_widget* tabs) {
  if (tabs == nullptr || tabs->owner == nullptr) return 0.0F;
  const float label_height = tabs->owner->theme.font_size * 1.25F;
  return std::max(plainroot::ui::material::kTabHeight,
      label_height + plainroot::ui::widgets::spacing_token_internal(
          tabs->owner, PLAINROOT_UI_SPACE_6));
}

bool tabs_header_contains_internal(const plainroot_ui_widget* tabs,
                                   float x, float y) {
  return tabs != nullptr && tabs->role == PLAINROOT_UI_WIDGET_TABS &&
      !tabs->children.empty() && x >= tabs->bounds.x &&
      x < tabs->bounds.x + tabs->bounds.width && y >= tabs->bounds.y &&
      y < tabs->bounds.y + tabs_header_height_internal(tabs);
}

void view_switch_set_active_internal(plainroot_ui_widget* switcher,
                                     uint32_t index) {
  if (!is_view_switcher(switcher) || index >= switcher->children.size() ||
      switcher->active_index == index)
    return;
  if (switcher->has_outgoing_view || switcher->view_transition_animating) {
    (void)plainroot_ui_transition_cancel_v1(&switcher->view_transition);
    switcher->has_outgoing_view = false;
    switcher->view_transition_animating = false;
    switcher->view_transition_uses_spring = false;
    mark_dirty(switcher->owner);
  }
  auto* old_view = switcher->children[switcher->active_index];
  if (switcher->role == PLAINROOT_UI_WIDGET_TABS) {
    if (!switcher->tab_indicator_initialized) {
      switcher->tab_indicator_motion.struct_size =
          sizeof(switcher->tab_indicator_motion);
      switcher->tab_indicator_motion.value =
          static_cast<float>(switcher->active_index);
      switcher->tab_indicator_motion.velocity = 0.0F;
      switcher->tab_indicator_initialized = true;
    }
    switcher->tab_indicator_target = static_cast<float>(index);
    switcher->tab_indicator_animating =
        switcher->tab_indicator_motion.value != switcher->tab_indicator_target ||
        switcher->tab_indicator_motion.velocity != 0.0F;
    switcher->owner->has_active_animations =
        switcher->owner->has_active_animations ||
        switcher->tab_indicator_animating;
  }
  switcher->active_index = index;
  if (contains_indeterminate_progress(switcher->children[index]))
    switcher->owner->has_active_animations = true;
  if (switcher->role == PLAINROOT_UI_WIDGET_TABS &&
      switcher->owner->focused != switcher &&
      contains_descendant(old_view, switcher->owner->focused))
    switcher->owner->focused = switcher;
  else if (switcher->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER &&
           contains_descendant(old_view, switcher->owner->focused))
    switcher->owner->focused = nullptr;
  mark_dirty(switcher->owner);
}

void tabs_select_pointer_internal(plainroot_ui_widget* tabs, float x) {
  if (tabs == nullptr || tabs->role != PLAINROOT_UI_WIDGET_TABS ||
      tabs->children.empty() || tabs->bounds.width <= 0.0F)
    return;
  const float offset = std::clamp(x - tabs->bounds.x, 0.0F,
                                  std::nextafter(tabs->bounds.width, 0.0F));
  size_t index = static_cast<size_t>(offset / tabs->bounds.width *
      static_cast<float>(tabs->children.size()));
  if (plainroot::ui::widgets::text_direction_internal(tabs) ==
      PLAINROOT_UI_TEXT_RTL)
    index = tabs->children.size() - index - 1;
  view_switch_set_active_internal(tabs, static_cast<uint32_t>(
      std::min(index, tabs->children.size() - 1)));
}

}  // namespace plainroot::ui::widgets

extern "C" plainroot_ui_widget* plainroot_ui_view_switcher_create_v1(
    plainroot_ui_context* context, float flex_weight) {
  return plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_VIEW_SWITCHER, flex_weight);
}

extern "C" plainroot_ui_result_v1 plainroot_ui_view_switcher_get_active_v1(
    const plainroot_ui_widget* switcher, uint32_t* index) {
  if (switcher == nullptr || index == nullptr ||
      switcher->role != PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
      !plainroot::ui::widgets::owns_widget(switcher->owner, switcher))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *index = switcher->active_index;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_view_switcher_set_active_v1(
    plainroot_ui_widget* switcher, uint32_t index) {
  if (switcher == nullptr ||
      switcher->role != PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
      !plainroot::ui::widgets::owns_widget(switcher->owner, switcher) ||
      index >= switcher->children.size())
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool cancelled_transition = switcher->has_outgoing_view ||
                                   switcher->view_transition_animating;
  switcher->has_outgoing_view = false;
  switcher->view_transition_animating = false;
  switcher->view_transition_uses_spring = false;
  plainroot::ui::widgets::view_switch_set_active_internal(switcher, index);
  if (cancelled_transition)
    plainroot::ui::widgets::mark_dirty(switcher->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_view_switcher_set_active_transition_v1(
    plainroot_ui_widget* switcher, uint32_t index,
    const plainroot_ui_transition_options_v1* options) {
  if (switcher == nullptr || switcher->role != PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
      !plainroot::ui::widgets::owns_widget(switcher->owner, switcher) ||
      index >= switcher->children.size() || options == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return set_active_transition(switcher, index, options);
}

extern "C" plainroot_ui_result_v1 plainroot_ui_tabs_set_active_transition_v1(
    plainroot_ui_widget* tabs, uint32_t index,
    const plainroot_ui_transition_options_v1* options) {
  if (tabs == nullptr || tabs->role != PLAINROOT_UI_WIDGET_TABS ||
      !plainroot::ui::widgets::owns_widget(tabs->owner, tabs) ||
      index >= tabs->children.size() || options == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return set_active_transition(tabs, index, options);
}

extern "C" plainroot_ui_widget* plainroot_ui_tabs_create_v1(
    plainroot_ui_context* context, float flex_weight) {
  return plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_TABS, flex_weight);
}

extern "C" plainroot_ui_widget* plainroot_ui_tab_create_v1(
    plainroot_ui_context* context, const char* label_utf8,
    uint32_t label_length) {
  if (context == nullptr || label_utf8 == nullptr || label_length == 0)
    return nullptr;
  auto* page = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_TAB, 0.0F);
  if (page == nullptr) return nullptr;
  page->label_text_scale = 14.0F / 16.0F;
  if (plainroot::ui::widgets::set_widget_text_internal(
          page, std::string(label_utf8, label_length)) !=
      PLAINROOT_UI_RESULT_OK)
    return nullptr;
  return page;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_tabs_get_active_v1(
    const plainroot_ui_widget* tabs, uint32_t* index) {
  if (tabs == nullptr || index == nullptr ||
      tabs->role != PLAINROOT_UI_WIDGET_TABS ||
      !plainroot::ui::widgets::owns_widget(tabs->owner, tabs))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *index = tabs->active_index;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_tabs_set_active_v1(
    plainroot_ui_widget* tabs, uint32_t index) {
  if (tabs == nullptr || tabs->role != PLAINROOT_UI_WIDGET_TABS ||
      !plainroot::ui::widgets::owns_widget(tabs->owner, tabs) ||
      index >= tabs->children.size())
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot::ui::widgets::view_switch_set_active_internal(tabs, index);
  return PLAINROOT_UI_RESULT_OK;
}
