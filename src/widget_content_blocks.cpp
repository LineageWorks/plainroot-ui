#include "widgets_internal.hpp"

#include <algorithm>
#include <cmath>
#include <new>
#include <string>

extern "C" lattice_ui_widget* lattice_ui_callout_create_v1(
    lattice_ui_context* context, uint32_t accent_color_role,
    float flex_weight) {
  if (context == nullptr ||
      accent_color_role >= LATTICE_UI_COLOR_ROLE_COUNT_V3)
    return nullptr;
  auto* widget = lattice::ui::widgets::create_widget_internal(
      context, LATTICE_UI_WIDGET_CALLOUT, flex_weight);
  if (widget == nullptr) return nullptr;
  widget->axis = LATTICE_UI_AXIS_VERTICAL;
  widget->spacing = lattice::ui::widgets::spacing_token_internal(
      context, LATTICE_UI_SPACE_3);
  widget->padding_left = lattice::ui::widgets::spacing_token_internal(
      context, LATTICE_UI_SPACE_4);
  widget->padding_top = lattice::ui::widgets::spacing_token_internal(
      context, LATTICE_UI_SPACE_2);
  widget->padding_right = widget->padding_left;
  widget->padding_bottom = widget->padding_top;
  widget->color_role = accent_color_role;
  return widget;
}

extern "C" lattice_ui_widget* lattice_ui_divider_create_v1(
    lattice_ui_context* context, uint32_t axis, uint32_t color_role,
    float flex_weight) {
  if (context == nullptr ||
      (axis != LATTICE_UI_AXIS_HORIZONTAL &&
       axis != LATTICE_UI_AXIS_VERTICAL) ||
      color_role >= LATTICE_UI_COLOR_ROLE_COUNT_V3)
    return nullptr;
  auto* widget = lattice::ui::widgets::create_widget_internal(
      context, LATTICE_UI_WIDGET_DIVIDER, flex_weight);
  if (widget != nullptr) {
    widget->axis = axis;
    widget->divider_color_role = color_role;
  }
  return widget;
}

extern "C" lattice_ui_widget* lattice_ui_code_block_create_v1(
    lattice_ui_context* context, const char* utf8, uint32_t utf8_length,
    float viewport_width, uint32_t visible_lines, float flex_weight) {
  if (context == nullptr || (utf8_length != 0 && utf8 == nullptr) ||
      !std::isfinite(viewport_width) || viewport_width < 0.0F)
    return nullptr;
  try {
    const std::string text(utf8 == nullptr ? "" : utf8, utf8_length);
    lattice_render_text_run_v1 run{};
    run.struct_size = sizeof(run);
    run.utf8 = text.data();
    run.utf8_length = static_cast<uint32_t>(text.size());
    lattice_render_text_paragraph_options_v1 options{};
    options.struct_size = sizeof(options);
    options.font_size = context->theme.font_size;
    options.direction = context->text_direction == LATTICE_UI_TEXT_RTL
        ? LATTICE_RENDER_TEXT_RTL : LATTICE_RENDER_TEXT_LTR;
    options.language = context->language.empty()
        ? nullptr : context->language.c_str();
    auto* layout = lattice_render_text_paragraph_layout_create_v1(
        context->text_context, &options, &run, 1);
    if (layout == nullptr) return nullptr;
    lattice_render_text_paragraph_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    const bool measured =
        lattice_render_text_paragraph_layout_metrics_v1(layout, &metrics) != 0;
    lattice_render_text_paragraph_layout_destroy(layout);
    if (!measured) return nullptr;

    const float width = viewport_width > 0.0F ? viewport_width : 640.0F;
    const uint32_t rows = visible_lines > 0 ? visible_lines : 6;
    const float line_height = context->theme.font_size *
                              context->theme.line_height;
    const float height = static_cast<float>(rows) * line_height +
        2.0F * lattice::ui::widgets::spacing_token_internal(
            context, LATTICE_UI_SPACE_2);
    auto* scroll = lattice_ui_scroll_area_create_v1(
        context, width, height, flex_weight);
    if (scroll == nullptr) return nullptr;
    scroll->accessible_name = "Code block";
    const float text_width = std::max(width, metrics.width);
    auto* rich_text = lattice_ui_rich_text_create_v1(context, text_width, 0.0F);
    if (rich_text == nullptr ||
        lattice_ui_widget_add_child_v1(scroll, rich_text) !=
            LATTICE_UI_RESULT_OK ||
        lattice_ui_rich_text_append_v1(
            rich_text, text.data(), static_cast<uint32_t>(text.size()),
            LATTICE_UI_COLOR_ON_SURFACE_V3, LATTICE_UI_RICH_TEXT_CODE,
            nullptr, 0, nullptr, nullptr) != LATTICE_UI_RESULT_OK)
      return nullptr;
    return scroll;
  } catch (...) {
    return nullptr;
  }
}

extern "C" lattice_ui_result_v1 lattice_ui_code_block_get_text_widget_v1(
    const lattice_ui_widget* code_block, lattice_ui_widget** text_widget) {
  if (code_block == nullptr || text_widget == nullptr ||
      code_block->role != LATTICE_UI_WIDGET_SCROLL_AREA ||
      code_block->accessible_name != "Code block" ||
      code_block->children.size() != 1 ||
      code_block->children.front()->role != LATTICE_UI_WIDGET_RICH_TEXT ||
      !lattice::ui::widgets::owns_widget(code_block->owner, code_block))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *text_widget = code_block->children.front();
  return LATTICE_UI_RESULT_OK;
}
