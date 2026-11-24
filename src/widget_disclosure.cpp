#include "widgets_internal.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <new>
#include <string>

namespace plainroot::ui::widgets {

bool disclosure_header_action_visible_internal(
    const plainroot_ui_widget* disclosure) {
  const auto* action = disclosure == nullptr
      ? nullptr
      : disclosure->disclosure_header_action;
  return action != nullptr &&
      (action->presence_visible || action->presence_transition_animating);
}

}  // namespace plainroot::ui::widgets

extern "C" plainroot_ui_widget* plainroot_ui_disclosure_create_v1(
    plainroot_ui_context* context, const char* title_utf8,
    uint32_t title_length, uint32_t expanded, float flex_weight,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  if (context == nullptr || (title_length != 0 && title_utf8 == nullptr) ||
      expanded > 1)
    return nullptr;
  try {
    std::string title(title_utf8 == nullptr ? "" : title_utf8, title_length);
    plainroot_render_text_layout* layout = nullptr;
    plainroot_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    const auto result = plainroot::ui::widgets::make_text_layout(
        context, title, context->text_context, &layout, &metrics);
    if (result != PLAINROOT_UI_RESULT_OK) return nullptr;
    auto* widget = plainroot::ui::widgets::create_widget_internal(
        context, PLAINROOT_UI_WIDGET_DISCLOSURE, flex_weight);
    if (widget == nullptr) {
      plainroot_render_text_layout_destroy(layout);
      return nullptr;
    }
    widget->axis = PLAINROOT_UI_AXIS_VERTICAL;
    widget->spacing = plainroot::ui::widgets::spacing_token_internal(
        context, PLAINROOT_UI_SPACE_2);
    widget->text = std::move(title);
    widget->text_layout = layout;
    widget->text_metrics = metrics;
    widget->expanded = expanded != 0;
    widget->value_changed = changed;
    widget->callback_data = user_data;
    return widget;
  } catch (...) {
    return nullptr;
  }
}

extern "C" plainroot_ui_result_v1
plainroot_ui_disclosure_set_header_action_v1(
    plainroot_ui_widget* disclosure, plainroot_ui_widget* action) {
  if (disclosure == nullptr ||
      disclosure->role != PLAINROOT_UI_WIDGET_DISCLOSURE ||
      !plainroot::ui::widgets::owns_widget(disclosure->owner, disclosure) ||
      disclosure->pending_destroy)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  auto* const previous = disclosure->disclosure_header_action;
  if (previous == action) return PLAINROOT_UI_RESULT_OK;
  if (action != nullptr) {
    if (action == disclosure || action->owner != disclosure->owner ||
        !plainroot::ui::widgets::owns_widget(disclosure->owner, action) ||
        action->pending_destroy ||
        (action->parent != nullptr && action->parent != disclosure) ||
        disclosure->owner->root == action)
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    for (auto* ancestor = disclosure; ancestor != nullptr;
         ancestor = ancestor->parent) {
      if (ancestor == action) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
    if (action->parent == disclosure &&
        std::find(disclosure->children.begin(), disclosure->children.end(),
                  action) == disclosure->children.end())
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }

  bool attached_here = false;
  if (action != nullptr && action->parent == nullptr) {
    const auto result = plainroot_ui_widget_add_child_v1(disclosure, action);
    if (result != PLAINROOT_UI_RESULT_OK) return result;
    attached_here = true;
  }

  if (previous != nullptr) {
    const auto result =
        plainroot_ui_widget_remove_child_v1(disclosure, previous);
    if (result != PLAINROOT_UI_RESULT_OK) {
      if (attached_here)
        (void)plainroot_ui_widget_remove_child_v1(disclosure, action);
      return result;
    }
  }

  disclosure->disclosure_header_action = action;
  if (action != nullptr) {
    const auto found = std::find(disclosure->children.begin(),
                                 disclosure->children.end(), action);
    if (found == disclosure->children.end())
      return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
    std::rotate(disclosure->children.begin(), found, std::next(found));
  }
  plainroot::ui::widgets::queue_accessibility_change_internal(
      disclosure->owner, disclosure->accessibility_id,
      PLAINROOT_UI_ACCESSIBILITY_CHANGE_TREE);
  plainroot::ui::widgets::mark_dirty(disclosure->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_disclosure_get_expanded_v1(
    const plainroot_ui_widget* disclosure, uint32_t* expanded) {
  if (disclosure == nullptr || expanded == nullptr ||
      disclosure->role != PLAINROOT_UI_WIDGET_DISCLOSURE ||
      !plainroot::ui::widgets::owns_widget(disclosure->owner, disclosure))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *expanded = disclosure->expanded ? 1u : 0u;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_disclosure_set_expanded_v1(
    plainroot_ui_widget* disclosure, uint32_t expanded) {
  if (disclosure == nullptr || expanded > 1 ||
      disclosure->role != PLAINROOT_UI_WIDGET_DISCLOSURE ||
      !plainroot::ui::widgets::owns_widget(disclosure->owner, disclosure))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool next = expanded != 0;
  if (disclosure->expanded == next) return PLAINROOT_UI_RESULT_OK;
  disclosure->expanded = next;
  auto* const context = disclosure->owner;
  if (!next && context->focused) {
    auto* branch = context->focused;
    while (branch->parent && branch->parent != disclosure) branch = branch->parent;
    if (branch->parent == disclosure && branch != disclosure->disclosure_header_action) {
      using namespace plainroot::ui::widgets;
      queue_accessibility_change_internal(context, context->focused->accessibility_id,
                                          PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS);
      context->focused = disclosure;
      context->focused_link_run = static_cast<size_t>(-1);
      queue_accessibility_change_internal(context, disclosure->accessibility_id,
                                          PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS);
    }
  }
  plainroot::ui::widgets::queue_accessibility_change_internal(
      context, disclosure->accessibility_id, PLAINROOT_UI_ACCESSIBILITY_CHANGE_TREE);
  plainroot::ui::widgets::mark_dirty(context);
  plainroot::ui::widgets::notify_value_changed_internal(disclosure);
  return PLAINROOT_UI_RESULT_OK;
}
