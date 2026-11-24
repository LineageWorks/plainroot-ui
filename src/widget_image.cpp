#include "widgets_internal.hpp"

#include <cmath>

extern "C" plainroot_ui_widget* plainroot_ui_image_create_v1(
    plainroot_ui_context* context, plainroot_render_image_id image_id,
    uint32_t source_width, uint32_t source_height, float viewport_width,
    float viewport_height, uint32_t fit, const char* accessible_name_utf8,
    uint32_t accessible_name_length, float flex_weight) {
  if (context == nullptr || source_width == 0 || source_height == 0 ||
      !std::isfinite(viewport_width) || viewport_width <= 0.0F ||
      !std::isfinite(viewport_height) || viewport_height <= 0.0F ||
      fit < PLAINROOT_UI_IMAGE_FIT_CONTAIN ||
      fit > PLAINROOT_UI_IMAGE_FIT_STRETCH ||
      (accessible_name_length != 0 && accessible_name_utf8 == nullptr))
    return nullptr;
  try {
    auto* widget = plainroot::ui::widgets::create_widget_internal(
        context, PLAINROOT_UI_WIDGET_IMAGE, flex_weight);
    if (widget == nullptr) return nullptr;
    widget->image_id = image_id;
    widget->image_source_width = source_width;
    widget->image_source_height = source_height;
    widget->preferred_image_width = viewport_width;
    widget->preferred_image_height = viewport_height;
    widget->image_fit = fit;
    widget->accessible_name.assign(
        accessible_name_utf8 == nullptr ? "" : accessible_name_utf8,
        accessible_name_length);
    return widget;
  } catch (...) {
    return nullptr;
  }
}

extern "C" plainroot_ui_widget* plainroot_ui_image_create_v2(
    plainroot_ui_context* context, plainroot_render_image_id image_id,
    uint32_t source_width, uint32_t source_height, float viewport_width,
    float viewport_height, uint32_t fit, const char* accessible_name_utf8,
    uint32_t accessible_name_length, uint32_t decorative, float flex_weight) {
  if (decorative > 1 ||
      (decorative && (accessible_name_utf8 != nullptr || accessible_name_length != 0)) ||
      (!decorative && (accessible_name_utf8 == nullptr || accessible_name_length == 0)))
    return nullptr;
  auto* widget = plainroot_ui_image_create_v1(context, image_id, source_width, source_height,
      viewport_width, viewport_height, fit, accessible_name_utf8, accessible_name_length, flex_weight);
  if (widget) widget->accessibility_decorative = decorative != 0;
  return widget;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_image_set_resource_v1(
    plainroot_ui_widget* image, plainroot_render_image_id image_id,
    uint32_t source_width, uint32_t source_height) {
  if (image == nullptr || image->role != PLAINROOT_UI_WIDGET_IMAGE ||
      !plainroot::ui::widgets::owns_widget(image->owner, image) ||
      source_width == 0 || source_height == 0)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (image->image_id != image_id ||
      image->image_source_width != source_width ||
      image->image_source_height != source_height) {
    image->image_id = image_id;
    image->image_source_width = source_width;
    image->image_source_height = source_height;
    plainroot::ui::widgets::mark_dirty(image->owner);
  }
  return PLAINROOT_UI_RESULT_OK;
}
