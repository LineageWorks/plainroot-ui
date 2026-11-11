#include "widget_text_area_visual_paragraph_worker.hpp"
#include "widgets_internal.hpp"

#include <new>

namespace {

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

plainroot_ui_text_area_visual_paragraph_key make_key(
    const plainroot_ui_widget& widget,
    const plainroot_ui_text_area_paragraph_summary_data& summary) {
  const auto& context = *widget.owner;
  return {context.text_context,
          widget.accessibility_id,
          summary.document_id,
          summary.document_revision,
          summary.paragraph_document_byte_base,
          context.theme.font_size,
          render_direction(context.text_direction),
          render_paragraph_direction(
              summary.summary.paragraph.direction.direction),
          context.language};
}

}  // namespace

extern "C" plainroot_ui_result_v1
plainroot_ui_context_set_text_analysis_wakeup_v1(
    plainroot_ui_context* context,
    plainroot_ui_text_analysis_wakeup_fn_v1 callback, void* user_data) {
  if (context == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (context->visual_paragraph_worker != nullptr &&
      !context->visual_paragraph_worker->set_wakeup(callback, user_data))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  context->text_analysis_wakeup = callback;
  context->text_analysis_wakeup_data = user_data;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_text_area_set_async_paragraph_analysis_v1(
    plainroot_ui_widget* text_area, uint32_t enabled) {
  if (text_area == nullptr ||
      text_area->role != PLAINROOT_UI_WIDGET_TEXT_AREA ||
      !plainroot::ui::widgets::owns_widget(text_area->owner, text_area) ||
      enabled > 1)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto* context = text_area->owner;
  if (enabled != 0) {
    try {
      if (context->visual_paragraph_worker == nullptr) {
        auto worker =
            std::make_unique<plainroot_ui_text_area_visual_paragraph_worker>();
        if (context->text_analysis_wakeup != nullptr &&
            !worker->set_wakeup(context->text_analysis_wakeup,
                                context->text_analysis_wakeup_data))
          return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
        context->visual_paragraph_worker = std::move(worker);
      }
      text_area->async_paragraph_analysis = true;
      return PLAINROOT_UI_RESULT_OK;
    } catch (const std::bad_alloc&) {
      return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
    } catch (...) {
      return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
    }
  }

  if (text_area->async_paragraph_analysis &&
      context->visual_paragraph_worker != nullptr)
    context->visual_paragraph_worker->cancel_widget(
        text_area->accessibility_id);
  text_area->async_paragraph_analysis = false;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1
plainroot_ui_context_dispatch_text_analysis_v1(
    plainroot_ui_context* context) {
  if (context == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto* worker = context->visual_paragraph_worker.get();
  if (worker == nullptr) return PLAINROOT_UI_RESULT_OK;
  try {
    for (const auto& owned_widget : context->widgets) {
      auto* widget = owned_widget.get();
      if (widget->role != PLAINROOT_UI_WIDGET_TEXT_AREA ||
          !widget->async_paragraph_analysis)
        continue;
      bool has_new_result = false;
      for (auto& summary : widget->text_area_paragraph_summaries) {
        if (!summary.shaping_context_is_complete_paragraph ||
            summary.complete_paragraph_utf8 == nullptr ||
            !summary.async_visual_paragraph_cache.expired())
          continue;
        if (worker->find(make_key(*widget, summary)) != nullptr) {
          has_new_result = true;
          break;
        }
      }
      if (!has_new_result) continue;

      const auto result = plainroot::ui::widgets::set_text_area_internal(
          widget, widget->text, true);
      if (result != PLAINROOT_UI_RESULT_OK) return result;
    }
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

void plainroot::ui::widgets::cancel_visual_paragraph_analysis_internal(
    plainroot_ui_context* context) noexcept {
  if (context != nullptr && context->visual_paragraph_worker != nullptr)
    context->visual_paragraph_worker->cancel_all();
}
