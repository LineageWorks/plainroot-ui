#include "widgets_internal.hpp"

#include <cmath>
#include <new>

namespace {

lattice_ui_widget* first_button(lattice_ui_widget* widget) {
  if (widget->role == LATTICE_UI_WIDGET_BUTTON) return widget;
  for (auto* child : widget->children)
    if (auto* button = first_button(child)) return button;
  return nullptr;
}

bool contains_widget(const lattice_ui_widget* root,
                    const lattice_ui_widget* candidate) {
  if (root == candidate) return true;
  for (const auto* child : root->children)
    if (contains_widget(child, candidate)) return true;
  return false;
}

}  // namespace

namespace lattice::ui::widgets {

lattice_ui_result_v1 dismiss_modal(lattice_ui_context* context,
                                   uint32_t reason) {
  if (context == nullptr) return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  if (context->modal_root == nullptr) return LATTICE_UI_RESULT_OK;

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
  return LATTICE_UI_RESULT_OK;
}

}  // namespace lattice::ui::widgets

extern "C" lattice_ui_result_v1 lattice_ui_context_show_modal_v1(
    lattice_ui_context* context, lattice_ui_widget* content,
    const lattice_ui_modal_options_v1* options,
    lattice_ui_modal_dismissed_fn dismissed, void* user_data) {
  if (context == nullptr || options == nullptr ||
      options->struct_size < sizeof(*options) ||
      (options->dismiss_on_escape != 0 && options->dismiss_on_escape != 1) ||
      (options->dismiss_on_backdrop != 0 &&
       options->dismiss_on_backdrop != 1) || !std::isfinite(options->width) ||
      !std::isfinite(options->height) || options->width < 0.0F ||
      options->height < 0.0F ||
      context->root == nullptr ||
      !lattice::ui::widgets::owns_widget(context, content) ||
      !lattice::ui::widgets::is_container(content) || content->parent != nullptr ||
      content == context->root || context->modal_root != nullptr)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;

  if (context->open_dropdown != nullptr)
    (void)lattice_ui_dropdown_set_open_v1(context->open_dropdown, 0);
  context->focus_before_modal = context->focused;
  context->modal_root = content;
  context->modal_options = *options;
  context->modal_dismissed = dismissed;
  context->modal_user_data = user_data;
  context->pressed = nullptr;
  context->focused = first_button(content);
  lattice::ui::widgets::mark_dirty(context);
  return LATTICE_UI_RESULT_OK;
}

extern "C" lattice_ui_result_v1 lattice_ui_context_dismiss_modal_v1(
    lattice_ui_context* context) {
  return lattice::ui::widgets::dismiss_modal(
      context, LATTICE_UI_MODAL_DISMISS_PROGRAMMATIC);
}
