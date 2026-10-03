#include "widgets_internal.hpp"

#include <new>
#include <string>

extern "C" lattice_ui_widget* lattice_ui_link_create_v1(
    lattice_ui_context* context, const char* label_utf8,
    uint32_t label_length, const char* uri_utf8, uint32_t uri_length,
    float flex_weight, lattice_ui_link_activated_fn activated,
    void* user_data) {
  if (context == nullptr || (label_length != 0 && label_utf8 == nullptr) ||
      uri_utf8 == nullptr || uri_length == 0 || activated == nullptr)
    return nullptr;
  try {
    std::string label(label_utf8 == nullptr ? "" : label_utf8, label_length);
    lattice_render_text_layout* layout = nullptr;
    lattice_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    const auto result = lattice::ui::widgets::make_text_layout(
        context, label, context->text_context, &layout, &metrics);
    if (result != LATTICE_UI_RESULT_OK) return nullptr;
    auto* widget = lattice::ui::widgets::create_widget_internal(
        context, LATTICE_UI_WIDGET_LINK, flex_weight);
    if (widget == nullptr) {
      lattice_render_text_layout_destroy(layout);
      return nullptr;
    }
    widget->text = std::move(label);
    widget->text_layout = layout;
    widget->text_metrics = metrics;
    widget->link_uri.assign(uri_utf8, uri_length);
    widget->link_activated = activated;
    widget->callback_data = user_data;
    return widget;
  } catch (...) {
    return nullptr;
  }
}
