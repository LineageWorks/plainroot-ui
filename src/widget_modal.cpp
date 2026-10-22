#include "widgets_internal.hpp"

#include <cmath>
#include <new>

namespace {

plainroot_ui_widget* first_button(plainroot_ui_widget* widget) {
  if (widget->role == PLAINROOT_UI_WIDGET_BUTTON) return widget;
  for (auto* child : widget->children)
    if (auto* button = first_button(child)) return button;
  return nullptr;
}

bool contains_widget(const plainroot_ui_widget* root,
                    const plainroot_ui_widget* candidate) {
  if (root == candidate) return true;
  for (const auto* child : root->children)
    if (contains_widget(child, candidate)) return true;
  return false;
}

bool contains_pending_widget(const plainroot_ui_widget* root) {
  if (root->pending_destroy) return true;
  for (const auto* child : root->children)
    if (contains_pending_widget(child)) return true;
  return false;
}

void close_modal_dropdown(plainroot_ui_context* context) {
  if (context != nullptr && context->modal_root != nullptr &&
      context->open_dropdown != nullptr &&
      contains_widget(context->modal_root, context->open_dropdown))
    (void)plainroot_ui_dropdown_set_open_v1(context->open_dropdown, 0);
}

bool sheet_motion_enabled(const plainroot_ui_context* context) {
  return context != nullptr && context->theme.reduced_motion == 0U &&
         context->theme.motion_scale > 0.0F;
}

plainroot_ui_result_v1 show_modal_internal(
    plainroot_ui_context* context, plainroot_ui_widget* content,
    const plainroot_ui_modal_options_v1* options,
    plainroot_ui_modal_dismissed_fn dismissed, void* user_data) {
  if (context == nullptr || options == nullptr ||
      options->struct_size < sizeof(*options) ||
      (options->dismiss_on_escape != 0 && options->dismiss_on_escape != 1) ||
      (options->dismiss_on_backdrop != 0 &&
       options->dismiss_on_backdrop != 1) || !std::isfinite(options->width) ||
      !std::isfinite(options->height) || options->width < 0.0F ||
      options->height < 0.0F || context->root == nullptr ||
      !plainroot::ui::widgets::owns_widget(context, content) ||
      !plainroot::ui::widgets::is_container(content) || content->parent != nullptr ||
      content == context->root || context->modal_root != nullptr ||
      contains_pending_widget(content))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  if (context->open_dropdown != nullptr)
    (void)plainroot_ui_dropdown_set_open_v1(context->open_dropdown, 0);
  if (context->open_menu != nullptr)
    plainroot::ui::widgets::menu_close_internal(context, true);
  if (context->snackbar_widget != nullptr)
    (void)plainroot_ui_context_dismiss_current_snackbar_v1(context);
  context->focus_before_modal = context->focused;
  context->modal_root = content;
  context->modal_options = *options;
  context->modal_sheet_edge = 0;
  context->modal_sheet_drag_enabled = false;
  context->modal_sheet_dragging = false;
  context->modal_sheet_handle_bounds = {};
  context->modal_sheet_motion = {};
  context->modal_sheet_target = 1.0F;
  context->modal_sheet_pending_dismiss_reason = 0;
  context->modal_sheet_animating = false;
  context->modal_sheet_dismissing = false;
  context->modal_dismissed = dismissed;
  context->modal_user_data = user_data;
  context->pressed = nullptr;
  context->focused = first_button(content);
  plainroot::ui::widgets::mark_dirty(context);
  return PLAINROOT_UI_RESULT_OK;
}

}  // namespace

namespace plainroot::ui::widgets {

plainroot_ui_result_v1 finish_modal_dismiss(plainroot_ui_context* context,
                                            uint32_t reason) {
  if (context == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (context->modal_root == nullptr) return PLAINROOT_UI_RESULT_OK;

  close_modal_dropdown(context);
  const auto callback = context->modal_dismissed;
  void* const user_data = context->modal_user_data;
  context->modal_root = nullptr;
  context->focused = context->focus_before_modal != nullptr &&
                             context->root != nullptr &&
                             contains_widget(context->root,
                                             context->focus_before_modal)
                         ? context->focus_before_modal
                         : nullptr;
  context->focus_before_modal = nullptr;
  context->pressed = nullptr;
  context->modal_dismissed = nullptr;
  context->modal_user_data = nullptr;
  context->modal_panel_bounds = {};
  context->modal_sheet_edge = 0;
  context->modal_sheet_drag_enabled = false;
  context->modal_sheet_dragging = false;
  context->modal_sheet_handle_bounds = {};
  context->modal_sheet_motion = {};
  context->modal_sheet_target = 1.0F;
  context->modal_sheet_pending_dismiss_reason = 0;
  context->modal_sheet_animating = false;
  context->modal_sheet_dismissing = false;
  mark_dirty(context);
  if (callback != nullptr) callback(user_data, reason);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 dismiss_modal(plainroot_ui_context* context,
                                   uint32_t reason) {
  if (context == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (context->modal_root == nullptr) return PLAINROOT_UI_RESULT_OK;
  if (context->modal_sheet_dismissing) return PLAINROOT_UI_RESULT_OK;
  close_modal_dropdown(context);
  if (context->modal_sheet_edge != 0 &&
      !context->modal_sheet_dismissing && sheet_motion_enabled(context) &&
      context->modal_sheet_motion.value > 0.001F) {
    context->modal_sheet_target = 0.0F;
    context->modal_sheet_pending_dismiss_reason = reason;
    context->modal_sheet_dismissing = true;
    context->modal_sheet_animating = true;
    context->has_active_animations = true;
    mark_dirty(context);
    return PLAINROOT_UI_RESULT_OK;
  }
  return finish_modal_dismiss(context, reason);
}

}  // namespace plainroot::ui::widgets

extern "C" plainroot_ui_result_v1 plainroot_ui_context_show_modal_v1(
    plainroot_ui_context* context, plainroot_ui_widget* content,
    const plainroot_ui_modal_options_v1* options,
    plainroot_ui_modal_dismissed_fn dismissed, void* user_data) {
  return show_modal_internal(context, content, options, dismissed, user_data);
}

extern "C" plainroot_ui_result_v1 plainroot_ui_context_show_sheet_v1(
    plainroot_ui_context* context, plainroot_ui_widget* content, uint32_t edge,
    const plainroot_ui_modal_options_v1* options,
    plainroot_ui_modal_dismissed_fn dismissed, void* user_data) {
  if (edge != PLAINROOT_UI_SHEET_BOTTOM && edge != PLAINROOT_UI_SHEET_END &&
      edge != PLAINROOT_UI_SHEET_START)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const auto result =
      show_modal_internal(context, content, options, dismissed, user_data);
  if (result != PLAINROOT_UI_RESULT_OK) return result;

  context->modal_sheet_edge = edge;
  context->modal_sheet_motion.struct_size =
      sizeof(context->modal_sheet_motion);
  context->modal_sheet_motion.value = sheet_motion_enabled(context) ? 0.0F : 1.0F;
  context->modal_sheet_motion.velocity = 0.0F;
  context->modal_sheet_target = 1.0F;
  context->modal_sheet_animating = sheet_motion_enabled(context);
  context->has_active_animations = context->has_active_animations ||
                                  context->modal_sheet_animating;
  plainroot::ui::widgets::mark_dirty(context);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_context_show_sheet_v2(
    plainroot_ui_context* context, plainroot_ui_widget* content, uint32_t edge,
    const plainroot_ui_modal_options_v1* options, uint32_t dismiss_on_drag,
    plainroot_ui_modal_dismissed_fn dismissed, void* user_data) {
  if (dismiss_on_drag > 1U) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const auto result = plainroot_ui_context_show_sheet_v1(
      context, content, edge, options, dismissed, user_data);
  if (result == PLAINROOT_UI_RESULT_OK)
    context->modal_sheet_drag_enabled = dismiss_on_drag != 0U;
  return result;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_context_dismiss_modal_v1(
    plainroot_ui_context* context) {
  return plainroot::ui::widgets::dismiss_modal(
      context, PLAINROOT_UI_MODAL_DISMISS_PROGRAMMATIC);
}

extern "C" plainroot_ui_result_v1
plainroot_ui_context_dismiss_modal_immediately_v1(
    plainroot_ui_context* context) {
  return plainroot::ui::widgets::finish_modal_dismiss(
      context, PLAINROOT_UI_MODAL_DISMISS_PROGRAMMATIC);
}
