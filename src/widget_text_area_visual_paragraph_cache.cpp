#include "widget_text_area_visual_paragraph_cache.hpp"
#include "widget_text_area_visual_paragraph_worker.hpp"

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
    const plainroot_ui_text_area_visual_paragraph_key& key) {
  return cache.paragraph != nullptr &&
         cache.key == key &&
         cache.status == PLAINROOT_RENDER_TEXT_VISUAL_WINDOW_OK;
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

    const plainroot_ui_text_area_visual_paragraph_key key{
        context.text_context,
        widget->accessibility_id,
        summary->document_id,
        summary->document_revision,
        summary->paragraph_document_byte_base,
        context.theme.font_size,
        render_direction(context.text_direction),
        render_paragraph_direction(
            summary->summary.paragraph.direction.direction),
        context.language};
    auto cache = summary->visual_paragraph_cache;
    if ((cache == nullptr || !cache_matches(*cache, key)) &&
        widget->async_paragraph_analysis) {
      cache = summary->async_visual_paragraph_cache.lock();
      if (cache != nullptr && !cache_matches(*cache, key)) cache.reset();
    }
    if (cache == nullptr || !cache_matches(*cache, key)) {
      if (widget->async_paragraph_analysis) {
        auto* worker = context.visual_paragraph_worker.get();
        if (worker == nullptr) return false;
        cache = worker->find(key);
        if (cache == nullptr) {
          (void)worker->request(key, summary->complete_paragraph_utf8,
                                kParagraphScratchBudgetBytes);
          return false;
        }
        summary->async_visual_paragraph_cache = cache;
      } else {
        cache = plainroot_ui_text_area_visual_paragraph_cache_create(
            key, summary->complete_paragraph_utf8,
            kParagraphScratchBudgetBytes);
        summary->visual_paragraph_cache = cache;
      }
    }
    *output = std::move(cache);
    return (*output)->status == PLAINROOT_RENDER_TEXT_VISUAL_WINDOW_OK;
  } catch (...) {
    return false;
  }
}

}  // namespace

std::shared_ptr<plainroot_ui_text_area_visual_paragraph_cache>
plainroot_ui_text_area_visual_paragraph_cache_create(
    const plainroot_ui_text_area_visual_paragraph_key& key,
    std::shared_ptr<const std::string> source_utf8,
    std::uint64_t scratch_budget_bytes,
    plainroot_render_text_cancel_requested_fn_v1 cancel_requested,
    void* cancel_user_data) {
  try {
    if (key.text_context == nullptr || source_utf8 == nullptr ||
        source_utf8->empty() || source_utf8->size() > UINT32_MAX ||
        scratch_budget_bytes == 0)
      return {};
    auto cache =
        std::make_shared<plainroot_ui_text_area_visual_paragraph_cache>();
    cache->source_utf8 = std::move(source_utf8);
    cache->key = key;

    plainroot_render_text_visual_paragraph_options_v2 options{};
    options.struct_size = sizeof(options);
    options.base.struct_size = sizeof(options.base);
    options.base.paragraph.struct_size = sizeof(options.base.paragraph);
    options.base.paragraph.utf8 = cache->source_utf8->data();
    options.base.paragraph.utf8_length =
        static_cast<std::uint32_t>(cache->source_utf8->size());
    options.base.paragraph.font_size = key.font_size;
    options.base.paragraph.direction = key.fallback_direction;
    options.base.paragraph.language =
        key.language.empty() ? nullptr : key.language.c_str();
    options.base.document_byte_base = key.document_byte_base;
    options.base.scratch_budget_bytes = scratch_budget_bytes;
    options.paragraph_direction = key.paragraph_direction;
    cache->paragraph = plainroot_render_text_visual_paragraph_create_v3(
        key.text_context, &options, cancel_requested, cancel_user_data);
    if (cache->paragraph != nullptr) {
      plainroot_render_text_visual_paragraph_metrics_v1 metrics{};
      metrics.struct_size = sizeof(metrics);
      if (plainroot_render_text_visual_paragraph_get_metrics_v1(
              cache->paragraph, &metrics)) {
        cache->status = metrics.status;
        cache->retained_scratch_bytes = metrics.retained_scratch_bytes;
      }
    }
    return cache;
  } catch (...) {
    return {};
  }
}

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
