#include "widgets_internal.hpp"

#include <algorithm>
#include <cmath>
#include <new>
#include <string>

namespace {

bool valid_card_variant(uint32_t variant) {
  return variant >= PLAINROOT_UI_CARD_ELEVATED &&
         variant <= PLAINROOT_UI_CARD_OUTLINED;
}

bool is_valid_card(const plainroot_ui_widget* card) {
  return card != nullptr && card->role == PLAINROOT_UI_WIDGET_CARD &&
         plainroot::ui::widgets::owns_widget(card->owner, card);
}

}  // namespace

extern "C" plainroot_ui_widget* plainroot_ui_card_create_v1(
    plainroot_ui_context* context, uint32_t variant, float flex_weight) {
  if (context == nullptr || !valid_card_variant(variant)) return nullptr;
  auto* widget = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_CARD, flex_weight);
  if (widget == nullptr) return nullptr;
  widget->axis = PLAINROOT_UI_AXIS_VERTICAL;
  widget->spacing = plainroot::ui::widgets::spacing_token_internal(
      context, PLAINROOT_UI_SPACE_3);
  widget->padding_left = plainroot::ui::widgets::spacing_token_internal(
      context, PLAINROOT_UI_SPACE_4);
  widget->padding_top = widget->padding_left;
  widget->padding_right = widget->padding_left;
  widget->padding_bottom = widget->padding_left;
  widget->corner_radius_override = 12.0F;
  widget->card_variant = variant;
  return widget;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_card_get_variant_v1(
    const plainroot_ui_widget* card, uint32_t* variant) {
  if (!is_valid_card(card) || variant == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *variant = card->card_variant;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_card_set_variant_v1(
    plainroot_ui_widget* card, uint32_t variant) {
  if (!is_valid_card(card) || !valid_card_variant(variant))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (card->card_variant == variant) return PLAINROOT_UI_RESULT_OK;
  card->card_variant = variant;
  plainroot::ui::widgets::mark_dirty(card->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_widget* plainroot_ui_callout_create_v1(
    plainroot_ui_context* context, uint32_t accent_color_role,
    float flex_weight) {
  if (context == nullptr ||
      accent_color_role >= PLAINROOT_UI_COLOR_ROLE_COUNT_V3)
    return nullptr;
  auto* widget = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_CALLOUT, flex_weight);
  if (widget == nullptr) return nullptr;
  widget->axis = PLAINROOT_UI_AXIS_VERTICAL;
  widget->spacing = plainroot::ui::widgets::spacing_token_internal(
      context, PLAINROOT_UI_SPACE_3);
  widget->padding_left = plainroot::ui::widgets::spacing_token_internal(
      context, PLAINROOT_UI_SPACE_4);
  widget->padding_top = plainroot::ui::widgets::spacing_token_internal(
      context, PLAINROOT_UI_SPACE_2);
  widget->padding_right = widget->padding_left;
  widget->padding_bottom = widget->padding_top;
  widget->color_role = accent_color_role;
  return widget;
}

extern "C" plainroot_ui_widget* plainroot_ui_divider_create_v1(
    plainroot_ui_context* context, uint32_t axis, uint32_t color_role,
    float flex_weight) {
  if (context == nullptr ||
      (axis != PLAINROOT_UI_AXIS_HORIZONTAL &&
       axis != PLAINROOT_UI_AXIS_VERTICAL) ||
      color_role >= PLAINROOT_UI_COLOR_ROLE_COUNT_V3)
    return nullptr;
  auto* widget = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_DIVIDER, flex_weight);
  if (widget != nullptr) {
    widget->axis = axis;
    widget->divider_color_role = color_role;
  }
  return widget;
}

extern "C" plainroot_ui_widget* plainroot_ui_code_block_create_v1(
    plainroot_ui_context* context, const char* utf8, uint32_t utf8_length,
    float viewport_width, uint32_t visible_lines, float flex_weight) {
  if (context == nullptr || (utf8_length != 0 && utf8 == nullptr) ||
      !std::isfinite(viewport_width) || viewport_width < 0.0F)
    return nullptr;
  try {
    const std::string text(utf8 == nullptr ? "" : utf8, utf8_length);
    plainroot_render_text_run_v1 run{};
    run.struct_size = sizeof(run);
    run.utf8 = text.data();
    run.utf8_length = static_cast<uint32_t>(text.size());
    plainroot_render_text_paragraph_options_v1 options{};
    options.struct_size = sizeof(options);
    options.font_size = context->theme.font_size;
    options.direction = context->text_direction == PLAINROOT_UI_TEXT_RTL
        ? PLAINROOT_RENDER_TEXT_RTL : PLAINROOT_RENDER_TEXT_LTR;
    options.language = context->language.empty()
        ? nullptr : context->language.c_str();
    auto* layout = plainroot_render_text_paragraph_layout_create_v1(
        context->text_context, &options, &run, 1);
    if (layout == nullptr) return nullptr;
    plainroot_render_text_paragraph_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    const bool measured =
        plainroot_render_text_paragraph_layout_metrics_v1(layout, &metrics) != 0;
    plainroot_render_text_paragraph_layout_destroy(layout);
    if (!measured) return nullptr;

    const float width = viewport_width > 0.0F ? viewport_width : 640.0F;
    const uint32_t rows = visible_lines > 0 ? visible_lines : 6;
    const float line_height = context->theme.font_size *
                              context->theme.line_height;
    const float height = static_cast<float>(rows) * line_height +
        2.0F * plainroot::ui::widgets::spacing_token_internal(
            context, PLAINROOT_UI_SPACE_2);
    auto* scroll = plainroot_ui_scroll_area_create_v1(
        context, width, height, flex_weight);
    if (scroll == nullptr) return nullptr;
    scroll->accessible_name = "Code block";
    const float text_width = std::max(width, metrics.width);
    auto* rich_text = plainroot_ui_rich_text_create_v1(context, text_width, 0.0F);
    if (rich_text == nullptr ||
        plainroot_ui_widget_add_child_v1(scroll, rich_text) !=
            PLAINROOT_UI_RESULT_OK ||
        plainroot_ui_rich_text_append_v1(
            rich_text, text.data(), static_cast<uint32_t>(text.size()),
            PLAINROOT_UI_COLOR_ON_SURFACE_V3, PLAINROOT_UI_RICH_TEXT_CODE,
            nullptr, 0, nullptr, nullptr) != PLAINROOT_UI_RESULT_OK)
      return nullptr;
    return scroll;
  } catch (...) {
    return nullptr;
  }
}

extern "C" plainroot_ui_result_v1 plainroot_ui_code_block_get_text_widget_v1(
    const plainroot_ui_widget* code_block, plainroot_ui_widget** text_widget) {
  if (code_block == nullptr || text_widget == nullptr ||
      code_block->role != PLAINROOT_UI_WIDGET_SCROLL_AREA ||
      code_block->accessible_name != "Code block" ||
      code_block->children.size() != 1 ||
      code_block->children.front()->role != PLAINROOT_UI_WIDGET_RICH_TEXT ||
      !plainroot::ui::widgets::owns_widget(code_block->owner, code_block))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *text_widget = code_block->children.front();
  return PLAINROOT_UI_RESULT_OK;
}
