#include "widgets_internal.hpp"
#include "material_metrics.hpp"
#include "responsive_breakpoints.hpp"

#include <algorithm>
#include <cmath>

namespace {

constexpr uint32_t kMaximumResponsiveRules = 64;
constexpr uint32_t kResponsiveConstraintMask =
    PLAINROOT_UI_RESPONSIVE_MIN_WIDTH |
    PLAINROOT_UI_RESPONSIVE_MAX_WIDTH |
    PLAINROOT_UI_RESPONSIVE_MIN_HEIGHT |
    PLAINROOT_UI_RESPONSIVE_MAX_HEIGHT;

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

uint32_t responsive_branch_index(const plainroot_ui_widget* responsive_view,
                                 const plainroot_ui_widget* branch) {
  if (responsive_view == nullptr || branch == nullptr) return UINT32_MAX;
  const auto found = std::find(responsive_view->children.begin(),
                               responsive_view->children.end(), branch);
  return found == responsive_view->children.end()
      ? UINT32_MAX
      : static_cast<uint32_t>(found - responsive_view->children.begin());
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
  plainroot::ui::widgets::view_switch_set_active_internal(switcher, index, false);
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
  if (switcher->tabs_changed != nullptr)
    switcher->tabs_changed(switcher->tabs_changed_data, switcher);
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

plainroot_ui_rect_v1 tab_header_bounds_internal(const plainroot_ui_widget* tabs, size_t index) {
  if (index >= tabs->children.size()) return {};
  const float width = tabs->bounds.width / static_cast<float>(tabs->children.size());
  const size_t visual = text_direction_internal(tabs) == PLAINROOT_UI_TEXT_RTL
      ? tabs->children.size() - index - 1 : index;
  const float x = tabs->bounds.x + width * static_cast<float>(visual);
  return {sizeof(plainroot_ui_rect_v1), x, tabs->bounds.y,
      visual + 1 == tabs->children.size() ? tabs->bounds.x + tabs->bounds.width - x : width,
      std::min(tabs->bounds.height, tabs_header_height_internal(tabs))};
}

bool tabs_header_contains_internal(const plainroot_ui_widget* tabs,
                                   float x, float y) {
  return tabs != nullptr && tabs->role == PLAINROOT_UI_WIDGET_TABS &&
      !tabs->children.empty() && x >= tabs->bounds.x &&
      x < tabs->bounds.x + tabs->bounds.width && y >= tabs->bounds.y &&
      y < tabs->bounds.y + tabs_header_height_internal(tabs);
}

void view_switch_set_active_internal(plainroot_ui_widget* switcher,
                                     uint32_t index, bool notify) {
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
  if (switcher->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER)
    switcher->owner->accessibility_tree_changed = true;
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
  if (notify && switcher->tabs_changed != nullptr)
    switcher->tabs_changed(switcher->tabs_changed_data, switcher);
}

namespace {

void resolve_responsive_tree(plainroot_ui_context* context,
                             plainroot_ui_widget* widget, float width,
                             float height) {
  if (widget == nullptr || !widget->presence_visible || widget->pending_destroy)
    return;

  if (widget->responsive_view_enabled) {
    uint32_t selected = UINT32_MAX;
    for (const auto& entry : widget->responsive_rules) {
      if (!viewport_condition_matches_internal(entry.rule, width, height))
        continue;
      selected = responsive_branch_index(widget, entry.branch);
      if (selected != UINT32_MAX) break;
    }
    if (selected == UINT32_MAX && widget->responsive_default_branch != nullptr)
      selected = responsive_branch_index(widget,
                                         widget->responsive_default_branch);
    if (selected != widget->active_index) {
      auto* old_branch = widget->active_index < widget->children.size()
          ? widget->children[widget->active_index] : nullptr;
      auto* new_branch = selected < widget->children.size()
          ? widget->children[selected] : nullptr;
      // Resolve nested alternatives before choosing focus in the new branch.
      resolve_responsive_tree(context, new_branch, width, height);
      responsive_branch_changed_internal(context, widget, old_branch,
                                          new_branch);
      widget->active_index = selected;
      widget->has_outgoing_view = false;
      widget->view_transition_animating = false;
      widget->view_transition_uses_spring = false;
      if (new_branch != nullptr && contains_indeterminate_progress(new_branch))
        context->has_active_animations = true;
      queue_accessibility_change_internal(
          context, widget->accessibility_id,
          PLAINROOT_UI_ACCESSIBILITY_CHANGE_TREE);
      mark_dirty(context);
      return;
    }
  }

  if (widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
      widget->role == PLAINROOT_UI_WIDGET_TABS) {
    if (widget->active_index < widget->children.size())
      resolve_responsive_tree(context, widget->children[widget->active_index],
                              width, height);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_TAB) {
    if (!widget->children.empty())
      resolve_responsive_tree(context, widget->children.front(), width,
                              height);
    return;
  }
  if (widget->fixed_content_width > 0.0F) {
    width = widget->fixed_content_width;
    height = widget->fixed_content_height;
  }
  for (auto* child : widget->children)
    resolve_responsive_tree(context, child, width, height);
}

}  // namespace

void resolve_responsive_views_internal(plainroot_ui_context* context,
                                       plainroot_ui_widget* root,
                                       float width, float height) {
  if (context == nullptr || root == nullptr) return;
  resolve_responsive_tree(context, root, width, height);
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
      switcher->responsive_view_enabled ||
      !plainroot::ui::widgets::owns_widget(switcher->owner, switcher))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *index = switcher->active_index;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_view_switcher_set_active_v1(
    plainroot_ui_widget* switcher, uint32_t index) {
  if (switcher == nullptr ||
      switcher->role != PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
      switcher->responsive_view_enabled ||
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

extern "C" plainroot_ui_widget*
plainroot_ui_responsive_view_create_v1(plainroot_ui_context* context,
                                       float flex_weight) {
  auto* widget = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_VIEW_SWITCHER, flex_weight);
  if (widget != nullptr) {
    widget->responsive_view_enabled = true;
    widget->active_index = UINT32_MAX;
  }
  return widget;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_responsive_view_set_default_v1(
    plainroot_ui_widget* responsive_view, plainroot_ui_widget* branch) {
  if (responsive_view == nullptr ||
      !responsive_view->responsive_view_enabled ||
      !plainroot::ui::widgets::owns_widget(responsive_view->owner,
                                           responsive_view) ||
      (branch != nullptr &&
       (!plainroot::ui::widgets::owns_widget(responsive_view->owner, branch) ||
        branch->parent != responsive_view || branch->pending_destroy)))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (responsive_view->responsive_default_branch == branch)
    return PLAINROOT_UI_RESULT_OK;
  responsive_view->responsive_default_branch = branch;
  plainroot::ui::widgets::mark_dirty(responsive_view->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_responsive_view_add_rule_v1(
    plainroot_ui_widget* responsive_view, plainroot_ui_widget* branch,
    const plainroot_ui_responsive_rule_v1* rule) {
  if (responsive_view == nullptr || branch == nullptr || rule == nullptr ||
      !responsive_view->responsive_view_enabled ||
      !plainroot::ui::widgets::owns_widget(responsive_view->owner,
                                           responsive_view) ||
      !plainroot::ui::widgets::owns_widget(responsive_view->owner, branch) ||
      branch->parent != responsive_view || branch->pending_destroy ||
      rule->struct_size < sizeof(*rule) ||
      rule->width_class > PLAINROOT_UI_WINDOW_WIDTH_CLASS_EXTRA_LARGE ||
      rule->height_class > PLAINROOT_UI_WINDOW_HEIGHT_CLASS_EXPANDED ||
      (rule->constraint_flags & ~kResponsiveConstraintMask) != 0U ||
      (rule->constraint_flags == 0U &&
       rule->width_class == PLAINROOT_UI_WINDOW_WIDTH_CLASS_ANY &&
       rule->height_class == PLAINROOT_UI_WINDOW_HEIGHT_CLASS_ANY) ||
      responsive_view->responsive_rules.size() >= kMaximumResponsiveRules)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  const auto finite_nonnegative = [](float value) {
    return std::isfinite(value) && value >= 0.0F;
  };
  if (((rule->constraint_flags & PLAINROOT_UI_RESPONSIVE_MIN_WIDTH) != 0U &&
       !finite_nonnegative(rule->min_width)) ||
      ((rule->constraint_flags & PLAINROOT_UI_RESPONSIVE_MAX_WIDTH) != 0U &&
       !finite_nonnegative(rule->max_width)) ||
      ((rule->constraint_flags & PLAINROOT_UI_RESPONSIVE_MIN_HEIGHT) != 0U &&
       !finite_nonnegative(rule->min_height)) ||
      ((rule->constraint_flags & PLAINROOT_UI_RESPONSIVE_MAX_HEIGHT) != 0U &&
       !finite_nonnegative(rule->max_height)) ||
      ((rule->constraint_flags & PLAINROOT_UI_RESPONSIVE_MIN_WIDTH) != 0U &&
       (rule->constraint_flags & PLAINROOT_UI_RESPONSIVE_MAX_WIDTH) != 0U &&
       rule->max_width <= rule->min_width) ||
      ((rule->constraint_flags & PLAINROOT_UI_RESPONSIVE_MIN_HEIGHT) != 0U &&
       (rule->constraint_flags & PLAINROOT_UI_RESPONSIVE_MAX_HEIGHT) != 0U &&
       rule->max_height <= rule->min_height))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  try {
    plainroot_ui_responsive_rule_data entry{};
    entry.branch = branch;
    entry.rule.struct_size = sizeof(entry.rule);
    entry.rule.width_class = rule->width_class;
    entry.rule.height_class = rule->height_class;
    entry.rule.constraint_flags = rule->constraint_flags;
    if ((rule->constraint_flags & PLAINROOT_UI_RESPONSIVE_MIN_WIDTH) != 0U)
      entry.rule.min_width = rule->min_width;
    if ((rule->constraint_flags & PLAINROOT_UI_RESPONSIVE_MAX_WIDTH) != 0U)
      entry.rule.max_width = rule->max_width;
    if ((rule->constraint_flags & PLAINROOT_UI_RESPONSIVE_MIN_HEIGHT) != 0U)
      entry.rule.min_height = rule->min_height;
    if ((rule->constraint_flags & PLAINROOT_UI_RESPONSIVE_MAX_HEIGHT) != 0U)
      entry.rule.max_height = rule->max_height;
    responsive_view->responsive_rules.push_back(entry);
    plainroot::ui::widgets::mark_dirty(responsive_view->owner);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" plainroot_ui_result_v1
plainroot_ui_responsive_view_get_active_v1(
    const plainroot_ui_widget* responsive_view,
    const plainroot_ui_widget** branch) {
  if (responsive_view == nullptr || branch == nullptr ||
      !responsive_view->responsive_view_enabled ||
      !plainroot::ui::widgets::owns_widget(responsive_view->owner,
                                           responsive_view))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *branch = responsive_view->active_index < responsive_view->children.size()
      ? responsive_view->children[responsive_view->active_index] : nullptr;
  if (*branch != nullptr && (*branch)->pending_destroy) *branch = nullptr;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_view_switcher_set_active_transition_v1(
    plainroot_ui_widget* switcher, uint32_t index,
    const plainroot_ui_transition_options_v1* options) {
  if (switcher == nullptr || switcher->role != PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
      switcher->responsive_view_enabled ||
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

extern "C" plainroot_ui_result_v1 plainroot_ui_tabs_set_changed_v1(
    plainroot_ui_widget* tabs, plainroot_ui_value_changed_fn changed,
    void* user_data) {
  if (tabs == nullptr || tabs->role != PLAINROOT_UI_WIDGET_TABS ||
      !plainroot::ui::widgets::owns_widget(tabs->owner, tabs))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  tabs->tabs_changed = changed;
  tabs->tabs_changed_data = changed == nullptr ? nullptr : user_data;
  return PLAINROOT_UI_RESULT_OK;
}
