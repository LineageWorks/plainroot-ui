#include "widgets_internal.hpp"

#include <cmath>
#include <new>
#include <string>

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
  plainroot::ui::widgets::mark_dirty(disclosure->owner);
  if (disclosure->value_changed != nullptr)
    disclosure->value_changed(disclosure->callback_data, disclosure);
  return PLAINROOT_UI_RESULT_OK;
}
