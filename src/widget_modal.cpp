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

}  // namespace

namespace plainroot::ui::widgets {

plainroot_ui_result_v1 dismiss_modal(plainroot_ui_context* context,
                                   uint32_t reason) {
  if (context == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (context->modal_root == nullptr) return PLAINROOT_UI_RESULT_OK;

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
  mark_dirty(context);
  if (callback != nullptr) callback(user_data, reason);
  return PLAINROOT_UI_RESULT_OK;
}

}  // namespace plainroot::ui::widgets

extern "C" plainroot_ui_result_v1 plainroot_ui_context_show_modal_v1(
    plainroot_ui_context* context, plainroot_ui_widget* content,
    const plainroot_ui_modal_options_v1* options,
    plainroot_ui_modal_dismissed_fn dismissed, void* user_data) {
  if (context == nullptr || options == nullptr ||
      options->struct_size < sizeof(*options) ||
      (options->dismiss_on_escape != 0 && options->dismiss_on_escape != 1) ||
      (options->dismiss_on_backdrop != 0 &&
       options->dismiss_on_backdrop != 1) || !std::isfinite(options->width) ||
      !std::isfinite(options->height) || options->width < 0.0F ||
      options->height < 0.0F ||
      context->root == nullptr ||
      !plainroot::ui::widgets::owns_widget(context, content) ||
      !plainroot::ui::widgets::is_container(content) || content->parent != nullptr ||
      content == context->root || context->modal_root != nullptr)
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
  context->modal_dismissed = dismissed;
  context->modal_user_data = user_data;
  context->pressed = nullptr;
  context->focused = first_button(content);
  plainroot::ui::widgets::mark_dirty(context);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_context_dismiss_modal_v1(
    plainroot_ui_context* context) {
  return plainroot::ui::widgets::dismiss_modal(
      context, PLAINROOT_UI_MODAL_DISMISS_PROGRAMMATIC);
}
