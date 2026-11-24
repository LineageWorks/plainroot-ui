#include "widgets_internal.hpp"

#include <plainroot/ui/motion.h>

#include <cmath>

namespace {

bool valid_carousel(const plainroot_ui_widget* widget) {
  return widget && widget->role == PLAINROOT_UI_WIDGET_CAROUSEL &&
      widget->carousel_switcher && widget->carousel_controls &&
      widget->carousel_pagination &&
      plainroot::ui::widgets::owns_widget(widget->owner, widget);
}

bool is_rtl(const plainroot_ui_widget* widget) {
  return plainroot::ui::widgets::text_direction_internal(widget) ==
      PLAINROOT_UI_TEXT_RTL;
}

void page_changed(void* data, plainroot_ui_widget*, uint32_t index, uint32_t count) {
  if (count == 0) return;
  auto* carousel = static_cast<plainroot_ui_widget*>(data);
  auto* switcher = carousel->carousel_switcher;
  if (!switcher || index == switcher->active_index) return;
  const plainroot_ui_transition_options_v1 motion{
      sizeof(motion), PLAINROOT_UI_TRANSITION_SHARED_AXIS,
      PLAINROOT_UI_TRANSITION_AXIS_INLINE,
      index > switcher->active_index ? PLAINROOT_UI_TRANSITION_FORWARD
                                      : PLAINROOT_UI_TRANSITION_BACKWARD,
      1, PLAINROOT_UI_TRANSITION_EASING_STANDARD, 0.0F};
  if (plainroot_ui_view_switcher_set_active_transition_v1(switcher, index, &motion) !=
      PLAINROOT_UI_RESULT_OK)
    (void)plainroot_ui_view_switcher_set_active_v1(switcher, index);
  if (carousel->pagination_changed)
    carousel->pagination_changed(carousel->pagination_user_data, carousel, index, count);
}

plainroot_ui_result_v1 step(plainroot_ui_widget* carousel, bool forward) {
  auto* pagination = carousel->carousel_pagination;
  const auto index = pagination->pagination_page_index;
  const auto count = pagination->pagination_page_count;
  if ((forward && index + 1 >= count) || (!forward && index == 0))
    return PLAINROOT_UI_RESULT_OK;
  return plainroot_ui_pagination_set_page_v1(pagination, forward ? index + 1 : index - 1);
}

plainroot_ui_result_v1 key_input(void* data, plainroot_ui_widget*,
                                const plainroot_ui_event_v1* event, uint8_t* handled) {
  auto* carousel = static_cast<plainroot_ui_widget*>(data);
  if (event->type != PLAINROOT_UI_EVENT_KEY_DOWN || event->modifiers != 0 ||
      (event->key != PLAINROOT_UI_KEY_LEFT && event->key != PLAINROOT_UI_KEY_RIGHT) ||
      !valid_carousel(carousel) || !carousel->carousel_controls->enabled)
    return PLAINROOT_UI_RESULT_OK;
  *handled = PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT;
  return step(carousel, (event->key == PLAINROOT_UI_KEY_RIGHT) != is_rtl(carousel));
}

plainroot_ui_result_v1 scroll_input(void*, plainroot_ui_widget* carousel,
                                   float dx, float dy, uint8_t* handled) {
  if (!valid_carousel(carousel) || !carousel->carousel_controls->enabled ||
      carousel->carousel_pagination->pagination_page_count < 2)
    return PLAINROOT_UI_RESULT_OK;
  auto& accumulated = carousel->carousel_scroll_delta;
  if (std::abs(dx) <= std::abs(dy)) {
    accumulated = 0;
    return PLAINROOT_UI_RESULT_OK;
  }
  const bool forward = (dx > 0) != is_rtl(carousel);
  const auto* pagination = carousel->carousel_pagination;
  if ((forward && pagination->pagination_page_index + 1 >= pagination->pagination_page_count) ||
      (!forward && pagination->pagination_page_index == 0)) {
    accumulated = 0;
    return PLAINROOT_UI_RESULT_OK;
  }
  if ((accumulated > 0) != (dx > 0)) accumulated = 0;
  accumulated += dx;
  *handled = PLAINROOT_UI_EVENT_HANDLED;
  if (std::abs(accumulated) < 48.0F) return PLAINROOT_UI_RESULT_OK;
  accumulated = 0;
  return step(carousel, forward);
}

plainroot_ui_result_v1 sync_controls(plainroot_ui_widget* carousel) {
  const auto count = static_cast<uint32_t>(carousel->carousel_switcher->children.size());
  const auto result = plainroot_ui_pagination_set_page_count_v1(carousel->carousel_pagination, count);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  const bool show = count > 1;
  (void)plainroot_ui_widget_set_visible_v1(carousel->carousel_controls, show);
  return plainroot_ui_widget_set_input_callbacks_v1(carousel, show ? key_input : nullptr,
      nullptr, scroll_input, carousel);
}

} // namespace

extern "C" plainroot_ui_widget* plainroot_ui_carousel_create_v1(
    plainroot_ui_context* context, const plainroot_ui_carousel_options_v1* options,
    float flex_weight) {
  if (!context || !options || options->struct_size < sizeof(*options)) return nullptr;
  auto* carousel = plainroot_ui_box_create_v1(context, PLAINROOT_UI_AXIS_VERTICAL,
      plainroot::ui::widgets::spacing_token_internal(context, PLAINROOT_UI_SPACE_3), flex_weight);
  if (!carousel) return nullptr;
  carousel->role = PLAINROOT_UI_WIDGET_CAROUSEL;
  const auto attach = [](plainroot_ui_widget* parent, plainroot_ui_widget* child) {
    if (child && plainroot_ui_widget_add_child_v1(parent, child) == PLAINROOT_UI_RESULT_OK)
      return true;
    if (child) (void)plainroot_ui_widget_destroy_subtree_v1(child);
    return false;
  };
  auto* switcher = plainroot_ui_view_switcher_create_v1(context, 0);
  auto* controls = plainroot_ui_alignment_create_v1(
      context, PLAINROOT_UI_ALIGN_CENTER, PLAINROOT_UI_ALIGN_STRETCH, 0);
  auto* pagination = plainroot_ui_pagination_create_v1(context, options->previous_utf8,
      options->previous_length, options->next_utf8, options->next_length,
      options->accessible_name_utf8, options->accessible_name_length, 0, page_changed, carousel);
  // Attach all available parts so failure destroys them with the carousel.
  const bool has_switcher = attach(carousel, switcher);
  const bool has_pagination = attach(controls, pagination);
  const bool has_controls = attach(carousel, controls);
  if (!has_switcher || !has_controls || !has_pagination ||
      plainroot_ui_widget_set_accessible_name_v1(carousel, options->accessible_name_utf8,
          options->accessible_name_length) != PLAINROOT_UI_RESULT_OK) {
    (void)plainroot_ui_widget_destroy_subtree_v1(carousel);
    return nullptr;
  }
  carousel->carousel_switcher = switcher;
  carousel->carousel_controls = controls;
  carousel->carousel_pagination = pagination;
  (void)plainroot_ui_widget_set_input_callbacks_v1(pagination->pagination_previous_button,
      key_input, nullptr, nullptr, carousel);
  (void)plainroot_ui_widget_set_input_callbacks_v1(pagination->pagination_next_button,
      key_input, nullptr, nullptr, carousel);
  if (sync_controls(carousel) != PLAINROOT_UI_RESULT_OK) {
    (void)plainroot_ui_widget_destroy_subtree_v1(carousel);
    return nullptr;
  }
  return carousel;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_carousel_add_slide_v1(
    plainroot_ui_widget* carousel, plainroot_ui_widget* slide) {
  if (!valid_carousel(carousel)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto* switcher = carousel->carousel_switcher;
  const auto result = plainroot_ui_widget_add_child_v1(switcher, slide);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  const auto synced = sync_controls(carousel);
  if (synced != PLAINROOT_UI_RESULT_OK)
    (void)plainroot_ui_widget_remove_child_v1(switcher, slide);
  return synced;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_carousel_clear_v1(
    plainroot_ui_widget* carousel) {
  if (!valid_carousel(carousel)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto* switcher = carousel->carousel_switcher;
  const auto old_index = carousel->carousel_pagination->pagination_page_index;
  while (!switcher->children.empty()) {
    auto* slide = switcher->children.back();
    const auto result = plainroot_ui_widget_remove_child_v1(switcher, slide);
    if (result != PLAINROOT_UI_RESULT_OK) return result;
    (void)plainroot_ui_widget_destroy_subtree_v1(slide);
  }
  carousel->carousel_scroll_delta = 0;
  const auto result = sync_controls(carousel);
  if (result == PLAINROOT_UI_RESULT_OK && old_index != 0 && carousel->pagination_changed)
    carousel->pagination_changed(carousel->pagination_user_data, carousel, 0, 0);
  return result;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_carousel_set_active_v1(
    plainroot_ui_widget* carousel, uint32_t index) {
  if (!valid_carousel(carousel)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  carousel->carousel_scroll_delta = 0;
  return plainroot_ui_pagination_set_page_v1(carousel->carousel_pagination, index);
}

extern "C" plainroot_ui_result_v1 plainroot_ui_carousel_get_active_v1(
    const plainroot_ui_widget* carousel, uint32_t* index, uint32_t* count) {
  if (!valid_carousel(carousel)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return plainroot_ui_pagination_get_page_v1(carousel->carousel_pagination, index, count);
}

extern "C" plainroot_ui_result_v1 plainroot_ui_carousel_set_navigation_enabled_v1(
    plainroot_ui_widget* carousel, uint8_t enabled) {
  if (!valid_carousel(carousel)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  carousel->carousel_scroll_delta = 0;
  return plainroot_ui_widget_set_enabled_v1(carousel->carousel_controls, enabled);
}
