#include "widget_text_area_visual_paragraph_cache.hpp"

#include "widgets_internal.hpp"

#include <cmath>
#include <limits>
#include <memory>

namespace {

constexpr std::uint64_t kParagraphScratchBudgetBytes = 32u * 1024u * 1024u;
constexpr std::uint64_t kRangeOutputBudgetBytes = 4u * 1024u * 1024u;
constexpr std::uint64_t kAdditionalShapeInputBudgetBytes = 256u * 1024u;

std::uint32_t render_direction(std::uint32_t direction) {
  return direction == PLAINROOT_UI_TEXT_RTL ? PLAINROOT_RENDER_TEXT_RTL
                                            : PLAINROOT_RENDER_TEXT_LTR;
}

std::uint32_t render_paragraph_direction(std::uint32_t direction) {
  if (direction == PLAINROOT_UI_TEXT_LTR)
    return PLAINROOT_RENDER_TEXT_PARAGRAPH_DIRECTION_LTR;
  if (direction == PLAINROOT_UI_TEXT_RTL)
    return PLAINROOT_RENDER_TEXT_PARAGRAPH_DIRECTION_RTL;
  return PLAINROOT_RENDER_TEXT_PARAGRAPH_DIRECTION_AUTO;
}

bool cache_matches(
    const plainroot_ui_text_area_visual_paragraph_cache& cache,
    const plainroot_ui_text_area_paragraph_summary_data& summary,
    const plainroot_ui_context& context, std::uint32_t paragraph_direction) {
  return cache.paragraph != nullptr &&
         cache.document_id == summary.document_id &&
         cache.document_revision == summary.document_revision &&
         cache.document_byte_base == summary.paragraph_document_byte_base &&
         cache.text_context == context.text_context &&
         cache.font_size == context.theme.font_size &&
         cache.fallback_direction == render_direction(context.text_direction) &&
         cache.paragraph_direction == paragraph_direction &&
         cache.language == context.language;
}

bool create_or_reuse_paragraph(
    plainroot_ui_widget* widget,
    plainroot_ui_text_area_paragraph_summary_data* summary,
    std::shared_ptr<plainroot_ui_text_area_visual_paragraph_cache>* output) {
  if (widget == nullptr || widget->owner == nullptr || summary == nullptr ||
      output == nullptr || !summary->shaping_context_is_complete_paragraph ||
      summary->document_id == 0 || summary->document_revision == 0 ||
      summary->complete_paragraph_utf8 == nullptr ||
      summary->complete_paragraph_utf8->empty() ||
      summary->complete_paragraph_utf8->size() > UINT32_MAX)
    return false;

  try {
    auto& context = *widget->owner;
    if (context.text_context == nullptr ||
        !std::isfinite(context.theme.font_size) ||
        context.theme.font_size <= 0.0F)
      return false;

    const auto paragraph_direction = render_paragraph_direction(
        summary->summary.paragraph.direction.direction);
    auto cache = summary->visual_paragraph_cache;
    if (cache == nullptr ||
        !cache_matches(*cache, *summary, context, paragraph_direction)) {
      auto next =
          std::make_shared<plainroot_ui_text_area_visual_paragraph_cache>();
      next->source_utf8 = summary->complete_paragraph_utf8;
      next->text_context = context.text_context;
      next->document_id = summary->document_id;
      next->document_revision = summary->document_revision;
      next->document_byte_base = summary->paragraph_document_byte_base;
      next->font_size = context.theme.font_size;
      next->fallback_direction = render_direction(context.text_direction);
      next->paragraph_direction = paragraph_direction;
      next->language = context.language;

      plainroot_render_text_visual_paragraph_options_v2 options{};
      options.struct_size = sizeof(options);
      options.base.struct_size = sizeof(options.base);
      options.base.paragraph.struct_size = sizeof(options.base.paragraph);
      options.base.paragraph.utf8 = next->source_utf8->data();
      options.base.paragraph.utf8_length = static_cast<std::uint32_t>(
          next->source_utf8->size());
      options.base.paragraph.font_size = next->font_size;
      options.base.paragraph.direction = next->fallback_direction;
      options.base.paragraph.language = next->language.empty()
                                            ? nullptr
                                            : next->language.c_str();
      options.base.document_byte_base = next->document_byte_base;
      options.base.scratch_budget_bytes = kParagraphScratchBudgetBytes;
      options.paragraph_direction = paragraph_direction;
      next->paragraph = plainroot_render_text_visual_paragraph_create_v2(
          next->text_context, &options);
      if (next->paragraph != nullptr) {
        plainroot_render_text_visual_paragraph_metrics_v1 metrics{};
        metrics.struct_size = sizeof(metrics);
        if (plainroot_render_text_visual_paragraph_get_metrics_v1(
                next->paragraph, &metrics))
          next->status = metrics.status;
      }
      summary->visual_paragraph_cache = std::move(next);
      cache = summary->visual_paragraph_cache;
    }
    *output = std::move(cache);
    return (*output)->status == PLAINROOT_RENDER_TEXT_VISUAL_WINDOW_OK;
  } catch (...) {
    return false;
  }
}

}  // namespace

plainroot_ui_text_area_visual_paragraph_cache::
    ~plainroot_ui_text_area_visual_paragraph_cache() {
  plainroot_render_text_visual_paragraph_destroy_v1(paragraph);
}

namespace plainroot::ui::widgets {

bool try_create_text_area_visual_paragraph_range_layout(
    plainroot_ui_widget* widget,
    plainroot_ui_text_area_paragraph_summary_data* summary,
    size_t source_slice_byte_offset, size_t source_slice_byte_length,
    plainroot_render_text_layout** layout,
    plainroot_render_text_metrics_v1* metrics) {
  if (layout == nullptr || metrics == nullptr || source_slice_byte_length == 0 ||
      source_slice_byte_length >
          PLAINROOT_RENDER_TEXT_VISUAL_PARAGRAPH_RANGE_MAX_BYTES_V1)
    return false;
  *layout = nullptr;

  std::shared_ptr<plainroot_ui_text_area_visual_paragraph_cache> cache;
  if (!create_or_reuse_paragraph(widget, summary, &cache)) return false;
  if (source_slice_byte_offset >
          std::numeric_limits<std::uint64_t>::max() -
              summary->paragraph_document_byte_base ||
      source_slice_byte_length >
          std::numeric_limits<std::uint64_t>::max() -
              (summary->paragraph_document_byte_base +
               source_slice_byte_offset))
    return false;

  plainroot_render_text_visual_paragraph_range_layout_options_v2 options{};
  options.struct_size = sizeof(options);
  options.document_byte_start =
      summary->paragraph_document_byte_base + source_slice_byte_offset;
  options.document_byte_end =
      options.document_byte_start + source_slice_byte_length;
  options.output_budget_bytes = kRangeOutputBudgetBytes;
  options.additional_shape_input_budget_bytes =
      kAdditionalShapeInputBudgetBytes;
  auto* range_layout =
      plainroot_render_text_visual_paragraph_create_range_layout_v2(
          cache->paragraph, &options);
  if (range_layout == nullptr) return false;

  metrics->struct_size = sizeof(*metrics);
  if (!plainroot_render_text_layout_metrics_v1(range_layout, metrics)) {
    plainroot_render_text_layout_destroy(range_layout);
    return false;
  }
  metrics->advance_x = std::abs(metrics->advance_x);
  *layout = range_layout;
  return true;
}

}  // namespace plainroot::ui::widgets
