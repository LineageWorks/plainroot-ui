#include "widgets_internal.hpp"

#include <new>
#include <string>

extern "C" plainroot_ui_widget* plainroot_ui_link_create_v1(
    plainroot_ui_context* context, const char* label_utf8,
    uint32_t label_length, const char* uri_utf8, uint32_t uri_length,
    float flex_weight, plainroot_ui_link_activated_fn activated,
    void* user_data) {
  if (context == nullptr || (label_length != 0 && label_utf8 == nullptr) ||
      uri_utf8 == nullptr || uri_length == 0 || activated == nullptr)
    return nullptr;
  try {
    std::string label(label_utf8 == nullptr ? "" : label_utf8, label_length);
    plainroot_render_text_layout* layout = nullptr;
    plainroot_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    const auto result = plainroot::ui::widgets::make_text_layout(
        context, label, context->text_context, &layout, &metrics);
    if (result != PLAINROOT_UI_RESULT_OK) return nullptr;
    auto* widget = plainroot::ui::widgets::create_widget_internal(
        context, PLAINROOT_UI_WIDGET_LINK, flex_weight);
    if (widget == nullptr) {
      plainroot_render_text_layout_destroy(layout);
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
