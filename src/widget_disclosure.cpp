#include "widgets_internal.hpp"

#include <cmath>
#include <new>
#include <string>

extern "C" lattice_ui_widget* lattice_ui_disclosure_create_v1(
    lattice_ui_context* context, const char* title_utf8,
    uint32_t title_length, uint32_t expanded, float flex_weight,
    lattice_ui_value_changed_fn changed, void* user_data) {
  if (context == nullptr || (title_length != 0 && title_utf8 == nullptr) ||
      expanded > 1)
    return nullptr;
  try {
    std::string title(title_utf8 == nullptr ? "" : title_utf8, title_length);
    lattice_render_text_layout* layout = nullptr;
    lattice_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    const auto result = lattice::ui::widgets::make_text_layout(
        context, title, context->text_context, &layout, &metrics);
    if (result != LATTICE_UI_RESULT_OK) return nullptr;
    auto* widget = lattice::ui::widgets::create_widget_internal(
        context, LATTICE_UI_WIDGET_DISCLOSURE, flex_weight);
    if (widget == nullptr) {
      lattice_render_text_layout_destroy(layout);
      return nullptr;
    }
    widget->axis = LATTICE_UI_AXIS_VERTICAL;
    widget->spacing = lattice::ui::widgets::spacing_token_internal(
        context, LATTICE_UI_SPACE_2);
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

extern "C" lattice_ui_result_v1 lattice_ui_disclosure_get_expanded_v1(
    const lattice_ui_widget* disclosure, uint32_t* expanded) {
  if (disclosure == nullptr || expanded == nullptr ||
      disclosure->role != LATTICE_UI_WIDGET_DISCLOSURE ||
      !lattice::ui::widgets::owns_widget(disclosure->owner, disclosure))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *expanded = disclosure->expanded ? 1u : 0u;
  return LATTICE_UI_RESULT_OK;
}

extern "C" lattice_ui_result_v1 lattice_ui_disclosure_set_expanded_v1(
    lattice_ui_widget* disclosure, uint32_t expanded) {
  if (disclosure == nullptr || expanded > 1 ||
      disclosure->role != LATTICE_UI_WIDGET_DISCLOSURE ||
      !lattice::ui::widgets::owns_widget(disclosure->owner, disclosure))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  const bool next = expanded != 0;
  if (disclosure->expanded == next) return LATTICE_UI_RESULT_OK;
  disclosure->expanded = next;
  lattice::ui::widgets::mark_dirty(disclosure->owner);
  if (disclosure->value_changed != nullptr)
    disclosure->value_changed(disclosure->callback_data, disclosure);
  return LATTICE_UI_RESULT_OK;
}
