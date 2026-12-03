#include "widgets_internal.hpp"

#include <plainroot/ui/content.h>

#include <algorithm>
#include <cmath>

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
      accent_color_role >= PLAINROOT_UI_COLOR_ROLE_COUNT_V5)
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
      color_role >= PLAINROOT_UI_COLOR_ROLE_COUNT_V5)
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
  const float width = viewport_width > 0.0F ? viewport_width : 640.0F;
  const uint32_t rows = visible_lines > 0 ? visible_lines : 6;
  const float height = static_cast<float>(rows) * context->theme.font_size *
      context->theme.line_height + 2.0F *
      plainroot::ui::widgets::spacing_token_internal(context, PLAINROOT_UI_SPACE_2);
  auto* scroll = plainroot_ui_scroll_area_create_v1(context, width, height, flex_weight);
  if (scroll == nullptr) return nullptr;
  scroll->code_block = true;
  scroll->text_direction = PLAINROOT_UI_TEXT_LTR;
  auto* rich_text = plainroot_ui_rich_text_create_v1(context, 0.0F, 0.0F);
  if (rich_text == nullptr ||
      plainroot_ui_widget_add_child_v1(scroll, rich_text) != PLAINROOT_UI_RESULT_OK) {
    if (rich_text != nullptr) (void)plainroot_ui_widget_destroy_subtree_v1(rich_text);
    (void)plainroot_ui_widget_destroy_subtree_v1(scroll);
    return nullptr;
  }
  if (plainroot_ui_widget_set_accessible_name_v1(scroll, "Code block", 10) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_scroll_area_set_keyboard_navigation_v1(scroll, 1) != PLAINROOT_UI_RESULT_OK ||
      plainroot_ui_rich_text_append_v1(rich_text, utf8, utf8_length,
          PLAINROOT_UI_COLOR_ON_SURFACE_V3, PLAINROOT_UI_RICH_TEXT_CODE,
          nullptr, 0, nullptr, nullptr) != PLAINROOT_UI_RESULT_OK) {
    (void)plainroot_ui_widget_destroy_subtree_v1(scroll);
    return nullptr;
  }
  return scroll;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_code_block_get_text_widget_v1(
    const plainroot_ui_widget* code_block, plainroot_ui_widget** text_widget) {
  if (code_block == nullptr || text_widget == nullptr ||
      code_block->role != PLAINROOT_UI_WIDGET_SCROLL_AREA ||
      !code_block->code_block ||
      code_block->children.size() != 1 ||
      code_block->children.front()->role != PLAINROOT_UI_WIDGET_RICH_TEXT ||
      !plainroot::ui::widgets::owns_widget(code_block->owner, code_block))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *text_widget = code_block->children.front();
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_code_block_get_selection_v1(
    const plainroot_ui_widget* code_block, size_t* anchor, size_t* cursor) {
  plainroot_ui_widget* text = nullptr;
  if (!anchor || !cursor ||
      plainroot_ui_code_block_get_text_widget_v1(code_block, &text) != PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *anchor = text->selection_anchor;
  *cursor = text->cursor;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_code_block_select_range_v1(
    plainroot_ui_widget* code_block, size_t anchor, size_t cursor) {
  plainroot_ui_widget* text = nullptr;
  if (plainroot_ui_code_block_get_text_widget_v1(code_block, &text) != PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const auto boundary = [&](size_t offset) {
    return offset <= text->text.size() &&
        (offset == text->text.size() || (static_cast<unsigned char>(text->text[offset]) & 0xc0U) != 0x80U);
  };
  if (!boundary(anchor) || !boundary(cursor)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  const size_t start = std::min(anchor, cursor);
  size_t row = 0;
  for (size_t byte = 0; byte < start; ++byte) {
    const char ch = text->text[byte];
    if (ch == '\n' || (ch == '\r' && (byte + 1 == text->text.size() || text->text[byte + 1] != '\n'))) ++row;
  }
  float x = 0.0F;
  for (size_t index = 0; index < text->paragraph_metrics.fragment_count; ++index) {
    plainroot_render_text_paragraph_fragment_v1 fragment{};
    fragment.struct_size = sizeof(fragment);
    if (!plainroot_render_text_paragraph_layout_fragment_v1(text->paragraph_layout, index, &fragment) ||
        !fragment.layout || fragment.line_index != row || fragment.run_index >= text->rich_text_runs.size()) continue;
    const auto fragment_start = text->rich_text_runs[fragment.run_index].text_offset + fragment.source_offset;
    if (start < fragment_start || start >= fragment_start + fragment.source_length) continue;
    x = fragment.x;
    const auto stops = plainroot_render_text_layout_caret_stop_count_v1(fragment.layout);
    for (size_t position = 0; position < stops; ++position) {
      plainroot_render_text_caret_stop_v1 caret{};
      caret.struct_size = sizeof(caret);
      if (plainroot_render_text_layout_caret_stop_v1(fragment.layout, position, &caret) &&
          caret.utf8_offset == start - fragment_start) {
        x += caret.x;
        break;
      }
    }
    break;
  }
  plainroot_render_text_paragraph_line_v1 line{};
  line.struct_size = sizeof(line);
  const float y = plainroot_render_text_paragraph_layout_line_v1(text->paragraph_layout, row, &line)
      ? line.baseline - line.height : 0.0F;
  const float inset = plainroot::ui::widgets::spacing_token_internal(code_block->owner, PLAINROOT_UI_SPACE_4);
  // The layout pass clamps offsets against the next viewport, even when this
  // code block is currently hidden or has just been attached.
  code_block->scroll_x = std::max(0.0F, x - inset);
  code_block->scroll_y = std::max(0.0F, y);
  text->selection_anchor = anchor;
  text->cursor = cursor;
  plainroot::ui::widgets::mark_dirty(code_block->owner);
  return PLAINROOT_UI_RESULT_OK;
}
