#include "widgets_internal.hpp"

#include <algorithm>
#include <cmath>
#include <new>
#include <string_view>

namespace plainroot::ui::widgets {

float effective_label_text_scale_internal(
    const plainroot_ui_widget* widget) {
  if (widget == nullptr) return 1.0F;
  const uint32_t typography = widget->css_label_typography != 0U
      ? widget->css_label_typography : widget->label_typography;
  const auto metrics = label_typography_metrics_for_role_internal(typography);
  const float authored_scale = widget->css_label_typography != 0U
      ? metrics.size / 16.0F : widget->label_text_scale;
  if (widget->role != PLAINROOT_UI_WIDGET_LABEL || widget->owner == nullptr ||
      !widget->owner->compact_typography ||
      widget->owner->theme.font_size > 16.0F)
    return authored_scale;

  const float base_size = widget->owner->theme.font_size * authored_scale;
  if (base_size < 16.0F) return authored_scale;
  float compact_scale = 14.0F / 16.0F;
  switch (typography) {
    case PLAINROOT_UI_LABEL_DISPLAY_LARGE:
    case PLAINROOT_UI_LABEL_DISPLAY_MEDIUM:
    case PLAINROOT_UI_LABEL_DISPLAY_SMALL:
      compact_scale = 0.8F;
      break;
    case PLAINROOT_UI_LABEL_HEADLINE_LARGE:
    case PLAINROOT_UI_LABEL_HEADLINE_MEDIUM:
    case PLAINROOT_UI_LABEL_HEADLINE_SMALL:
      compact_scale = 0.85F;
      break;
    default:
      break;
  }
  const float compact_size = std::max(base_size * compact_scale, 14.0F);
  return compact_size / widget->owner->theme.font_size;
}

float effective_label_font_weight_internal(
    const plainroot_ui_widget* widget) {
  if (widget == nullptr) return 400.0F;
  if (widget->css_label_typography != 0U)
    return label_typography_metrics_for_role_internal(
        widget->css_label_typography).weight;
  return widget->label_font_weight;
}

float effective_label_letter_spacing_internal(
    const plainroot_ui_widget* widget) {
  if (widget == nullptr) return 0.0F;
  const float base = widget->css_label_typography != 0U
      ? label_typography_metrics_for_role_internal(
            widget->css_label_typography).size / 16.0F
      : widget->label_text_scale;
  const float effective = effective_label_text_scale_internal(widget);
  return base > 0.0F
      ? (widget->css_label_typography != 0U
             ? label_typography_metrics_for_role_internal(
                   widget->css_label_typography).tracking
             : widget->label_letter_spacing) * effective / base
      : widget->label_letter_spacing;
}

float effective_label_line_height_internal(
    const plainroot_ui_widget* widget) {
  if (widget == nullptr) return 0.0F;
  const float base = widget->css_label_typography != 0U
      ? label_typography_metrics_for_role_internal(
            widget->css_label_typography).size / 16.0F
      : widget->label_text_scale;
  const float effective = effective_label_text_scale_internal(widget);
  return base > 0.0F
      ? (widget->css_label_typography != 0U
             ? label_typography_metrics_for_role_internal(
                   widget->css_label_typography).line_height
             : widget->label_line_height) * effective / base
      : widget->label_line_height;
}

float effective_rich_text_font_size_internal(
    const plainroot_ui_context* context) {
  if (context == nullptr || !context->compact_typography ||
      context->theme.font_size != 16.0F)
    return context == nullptr ? 0.0F : context->theme.font_size;
  return std::max(context->theme.font_size * (14.0F / 16.0F), 14.0F);
}

namespace {

bool is_arabic_script_codepoint(uint32_t codepoint) {
  return (codepoint >= 0x0600 && codepoint <= 0x06ff) ||
         (codepoint >= 0x0750 && codepoint <= 0x077f) ||
         (codepoint >= 0x0870 && codepoint <= 0x089f) ||
         (codepoint >= 0x08a0 && codepoint <= 0x08ff) ||
         (codepoint >= 0xfb50 && codepoint <= 0xfdff) ||
         (codepoint >= 0xfe70 && codepoint <= 0xfeff) ||
         (codepoint >= 0x1ee00 && codepoint <= 0x1eeff);
}

bool contains_arabic_script(std::string_view text) {
  for (size_t offset = 0; offset < text.size();) {
    const auto first = static_cast<unsigned char>(text[offset++]);
    uint32_t codepoint = first;
    size_t continuation_count = 0;
    if ((first & 0xe0) == 0xc0) {
      codepoint = first & 0x1f;
      continuation_count = 1;
    } else if ((first & 0xf0) == 0xe0) {
      codepoint = first & 0x0f;
      continuation_count = 2;
    } else if ((first & 0xf8) == 0xf0) {
      codepoint = first & 0x07;
      continuation_count = 3;
    }
    if (continuation_count > text.size() - offset) return false;
    for (size_t index = 0; index < continuation_count; ++index) {
      const auto next = static_cast<unsigned char>(text[offset++]);
      if ((next & 0xc0) != 0x80) return false;
      codepoint = (codepoint << 6) | (next & 0x3f);
    }
    if (is_arabic_script_codepoint(codepoint)) return true;
  }
  return false;
}

}  // namespace

plainroot_ui_result_v1 make_text_layout(
    const plainroot_ui_context* context, std::string_view text,
    plainroot_render_text_context* text_context,
    plainroot_render_text_layout** layout,
    plainroot_render_text_metrics_v1* metrics, uint32_t text_direction,
    float text_scale, float font_weight, float letter_spacing,
    float line_height,
    const plainroot_render_text_ascii_summary_v1* ascii_summary,
    const plainroot_render_text_uniform_paragraph_summary_v1*
        uniform_summary,
    const char* shaping_context_utf8,
    uint32_t shaping_context_utf8_length,
    uint32_t shaping_context_item_offset,
    bool shaping_context_is_complete_paragraph,
    bool use_shaping_context_for_bidi) {
  if (context == nullptr || text_context == nullptr || layout == nullptr ||
      metrics == nullptr || text.size() > UINT32_MAX ||
      (ascii_summary != nullptr && uniform_summary != nullptr))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  plainroot_render_text_layout_options_v2 options{};
  options.struct_size = sizeof(options);
  options.base.struct_size = sizeof(options.base);
  options.base.utf8 = text.data();
  options.base.utf8_length = static_cast<uint32_t>(text.size());
  options.base.font_size = context->theme.font_size * text_scale;
  options.font_weight = font_weight;
  const float ui_scale = context->theme.font_size / 16.0F;
  options.letter_spacing = letter_spacing * ui_scale;
  options.line_height = line_height * ui_scale;
  const uint32_t direction =
      text_direction == PLAINROOT_UI_TEXT_DIRECTION_INHERIT
          ? context->text_direction : text_direction;
  options.base.direction = direction == PLAINROOT_UI_TEXT_RTL
                          ? PLAINROOT_RENDER_TEXT_RTL
                          : PLAINROOT_RENDER_TEXT_LTR;
  // A single run can contain both a Latin product name and Arabic prose.
  // HarfBuzz's segment-property guess would otherwise treat the Arabic as
  // Latin when the run starts with that product name, preventing joining.
  if (contains_arabic_script(text))
    options.base.script_tag = PLAINROOT_RENDER_TEXT_TAG('A', 'r', 'a', 'b');
  options.base.language = context->language.empty() ? nullptr : context->language.c_str();
  plainroot_render_text_layout* value = nullptr;
  if (shaping_context_is_complete_paragraph) {
    if (shaping_context_utf8 == nullptr || ascii_summary != nullptr ||
        uniform_summary != nullptr)
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    plainroot_render_text_layout_options_v7 summarized{};
    summarized.struct_size = sizeof(summarized);
    summarized.base.struct_size = sizeof(summarized.base);
    summarized.base = options;
    summarized.paragraph_utf8 = shaping_context_utf8;
    summarized.paragraph_utf8_length = shaping_context_utf8_length;
    summarized.item_offset = shaping_context_item_offset;
    summarized.paragraph_direction = text_direction;
    value = plainroot_render_text_layout_create_v7(text_context, &summarized);
  } else if (use_shaping_context_for_bidi &&
             (shaping_context_utf8 != nullptr ||
              shaping_context_utf8_length != 0 ||
              shaping_context_item_offset != 0)) {
    plainroot_render_text_layout_options_v8 summarized{};
    summarized.struct_size = sizeof(summarized);
    summarized.base = options;
    summarized.bidi_context_utf8 = shaping_context_utf8;
    summarized.bidi_context_utf8_length = shaping_context_utf8_length;
    summarized.item_offset = shaping_context_item_offset;
    summarized.paragraph_direction =
        text_direction == PLAINROOT_UI_TEXT_RTL
            ? PLAINROOT_RENDER_TEXT_PARAGRAPH_DIRECTION_RTL
            : text_direction == PLAINROOT_UI_TEXT_LTR
                  ? PLAINROOT_RENDER_TEXT_PARAGRAPH_DIRECTION_LTR
                  : PLAINROOT_RENDER_TEXT_PARAGRAPH_DIRECTION_AUTO;
    value = plainroot_render_text_layout_create_v8(text_context, &summarized);
  } else if (uniform_summary != nullptr) {
    if (shaping_context_utf8 != nullptr ||
        shaping_context_utf8_length != 0 ||
        shaping_context_item_offset != 0) {
      plainroot_render_text_layout_options_v5 summarized{};
      summarized.struct_size = sizeof(summarized);
      summarized.base.struct_size = sizeof(summarized.base);
      summarized.base.base = options;
      summarized.base.base.base.direction = uniform_summary->direction;
      summarized.base.base.base.script_tag = uniform_summary->script_tag;
      summarized.base.paragraph_summary = *uniform_summary;
      summarized.shaping_context_utf8 = shaping_context_utf8;
      summarized.shaping_context_utf8_length = shaping_context_utf8_length;
      summarized.shaping_context_item_offset = shaping_context_item_offset;
      value = plainroot_render_text_layout_create_v5(text_context,
                                                     &summarized);
    } else {
      plainroot_render_text_layout_options_v4 summarized{};
      summarized.struct_size = sizeof(summarized);
      summarized.base = options;
      summarized.base.base.direction = uniform_summary->direction;
      summarized.base.base.script_tag = uniform_summary->script_tag;
      summarized.paragraph_summary = *uniform_summary;
      value = plainroot_render_text_layout_create_v4(text_context,
                                                     &summarized);
    }
  } else if (shaping_context_utf8 != nullptr ||
             shaping_context_utf8_length != 0 ||
             shaping_context_item_offset != 0) {
    plainroot_render_text_layout_options_v6 summarized{};
    summarized.struct_size = sizeof(summarized);
    summarized.base = options;
    summarized.shaping_context_utf8 = shaping_context_utf8;
    summarized.shaping_context_utf8_length = shaping_context_utf8_length;
    summarized.shaping_context_item_offset = shaping_context_item_offset;
    value = plainroot_render_text_layout_create_v6(text_context, &summarized);
  } else if (ascii_summary != nullptr) {
    plainroot_render_text_layout_options_v3 summarized{};
    summarized.struct_size = sizeof(summarized);
    summarized.base = options;
    summarized.paragraph_summary = *ascii_summary;
    value =
        plainroot_render_text_layout_create_v3(text_context, &summarized);
  } else {
    value = plainroot_render_text_layout_create_v2(text_context, &options);
  }
  if (value == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  plainroot_render_text_metrics_v1 measured{};
  measured.struct_size = sizeof(measured);
  if (!plainroot_render_text_layout_metrics_v1(value, &measured)) {
    plainroot_render_text_layout_destroy(value);
    return PLAINROOT_UI_RESULT_RENDER_ERROR;
  }
  // Keep widget sizing in a positive-width coordinate space for both text
  // directions; UI layout sizes describe physical widths.
  measured.advance_x = std::abs(measured.advance_x);
  *layout = value;
  *metrics = measured;
  return PLAINROOT_UI_RESULT_OK;
}

}  // namespace plainroot::ui::widgets
