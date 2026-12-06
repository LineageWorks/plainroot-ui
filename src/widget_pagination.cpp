#include "widgets_internal.hpp"

#include <new>
#include <string>

namespace {

plainroot_ui_result_v1 update_pagination(plainroot_ui_widget* pagination,
                                         uint32_t page_count,
                                         uint32_t page_index,
                                         bool notify) {
  if (pagination == nullptr || pagination->pagination_previous_button == nullptr ||
      pagination->pagination_page_label == nullptr ||
      pagination->pagination_next_button == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const uint32_t previous_index = pagination->pagination_page_index;
  if (page_count == 0) {
    page_index = 0;
  } else if (page_index >= page_count) {
    page_index = page_count - 1;
  }

  const uint32_t display_page = page_count == 0 ? 0 : page_index + 1;
  const std::string indicator =
      plainroot::ui::widgets::format_number_internal(
          pagination->owner, display_page, 1, 0, 0, false) + " / " +
      plainroot::ui::widgets::format_number_internal(
          pagination->owner, page_count, 1, 0, 0, false);

  const auto text_result = plainroot::ui::widgets::set_widget_text_internal(
      pagination->pagination_page_label, indicator);
  if (text_result != PLAINROOT_UI_RESULT_OK) return text_result;

  pagination->pagination_page_count = page_count;
  pagination->pagination_page_index = page_index;
  (void)plainroot_ui_widget_set_enabled_v1(
      pagination->pagination_previous_button,
      page_count != 0 && page_index > 0 ? 1U : 0U);
  (void)plainroot_ui_widget_set_enabled_v1(
      pagination->pagination_next_button,
      page_count != 0 && page_index + 1 < page_count ? 1U : 0U);
  plainroot::ui::widgets::mark_dirty(pagination->owner);

  if (notify && previous_index != page_index &&
      pagination->pagination_changed != nullptr) {
    pagination->pagination_changed(
        pagination->pagination_user_data, pagination, page_index, page_count);
  }
  return PLAINROOT_UI_RESULT_OK;
}

void on_previous(void* user_data, plainroot_ui_widget*) {
  auto* pagination = static_cast<plainroot_ui_widget*>(user_data);
  if (pagination != nullptr && pagination->pagination_page_index > 0) {
    (void)update_pagination(pagination, pagination->pagination_page_count,
                            pagination->pagination_page_index - 1, true);
  }
}

void on_next(void* user_data, plainroot_ui_widget*) {
  auto* pagination = static_cast<plainroot_ui_widget*>(user_data);
  if (pagination != nullptr &&
      pagination->pagination_page_index + 1 <
          pagination->pagination_page_count) {
    (void)update_pagination(pagination, pagination->pagination_page_count,
                            pagination->pagination_page_index + 1, true);
  }
}

}  // namespace

extern "C" plainroot_ui_widget* plainroot_ui_pagination_create_v1(
    plainroot_ui_context* context, const char* previous_utf8,
    uint32_t previous_length, const char* next_utf8, uint32_t next_length,
    const char* accessible_name_utf8, uint32_t accessible_name_length,
    float flex_weight, plainroot_ui_pagination_page_changed_fn changed,
    void* user_data) {
  if (context == nullptr || previous_utf8 == nullptr || previous_length == 0 ||
      next_utf8 == nullptr || next_length == 0 ||
      accessible_name_utf8 == nullptr || accessible_name_length == 0)
    return nullptr;

  try {
    auto* pagination = plainroot::ui::widgets::create_widget_internal(
        context, PLAINROOT_UI_WIDGET_PAGINATION, flex_weight);
    if (pagination == nullptr) return nullptr;
    pagination->axis = PLAINROOT_UI_AXIS_HORIZONTAL;
    pagination->spacing = plainroot::ui::widgets::spacing_token_internal(
        context, PLAINROOT_UI_SPACE_3);
    pagination->column_spacing = pagination->spacing;
    pagination->row_spacing = pagination->spacing;
    pagination->accessible_name.assign(accessible_name_utf8,
                                        accessible_name_length);
    pagination->pagination_changed = changed;
    pagination->pagination_user_data = user_data;

    auto* previous = plainroot_ui_button_create_v1(
        context, previous_utf8, previous_length, 0.0F, on_previous,
        pagination);
    auto* indicator = plainroot_ui_label_create_v1(
        context, "0 / 0", 5, PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3, 0.0F);
    auto* next = plainroot_ui_button_create_v1(
        context, next_utf8, next_length, 0.0F, on_next, pagination);
    if (previous == nullptr || indicator == nullptr || next == nullptr)
      return nullptr;
    if (plainroot_ui_widget_set_text_direction_v1(
            indicator, PLAINROOT_UI_TEXT_LTR) != PLAINROOT_UI_RESULT_OK)
      return nullptr;

    if (plainroot_ui_button_set_style_v1(
            previous, PLAINROOT_UI_BUTTON_STYLE_FLAT) !=
            PLAINROOT_UI_RESULT_OK ||
        plainroot_ui_button_set_style_v1(
            next, PLAINROOT_UI_BUTTON_STYLE_FLAT) !=
            PLAINROOT_UI_RESULT_OK)
      return nullptr;
    if (plainroot_ui_widget_add_child_v1(pagination, previous) !=
            PLAINROOT_UI_RESULT_OK ||
        plainroot_ui_widget_add_child_v1(pagination, indicator) !=
            PLAINROOT_UI_RESULT_OK ||
        plainroot_ui_widget_add_child_v1(pagination, next) !=
            PLAINROOT_UI_RESULT_OK)
      return nullptr;

    pagination->pagination_previous_button = previous;
    pagination->pagination_page_label = indicator;
    pagination->pagination_next_button = next;
    if (update_pagination(pagination, 0, 0, false) !=
        PLAINROOT_UI_RESULT_OK)
      return nullptr;
    if (plainroot_ui_widget_set_enabled_v1(previous, 0) !=
            PLAINROOT_UI_RESULT_OK ||
        plainroot_ui_widget_set_enabled_v1(next, 0) !=
            PLAINROOT_UI_RESULT_OK)
      return nullptr;
    return pagination;
  } catch (const std::bad_alloc&) {
    return nullptr;
  } catch (...) {
    return nullptr;
  }
}

extern "C" plainroot_ui_result_v1
plainroot_ui_pagination_set_page_count_v1(plainroot_ui_widget* pagination,
                                          uint32_t page_count) {
  if (pagination == nullptr ||
      pagination->role != PLAINROOT_UI_WIDGET_PAGINATION ||
      !plainroot::ui::widgets::owns_widget(pagination->owner, pagination))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return update_pagination(pagination, page_count,
                           pagination->pagination_page_index, true);
}

extern "C" plainroot_ui_result_v1 plainroot_ui_pagination_set_page_v1(
    plainroot_ui_widget* pagination, uint32_t page_index) {
  if (pagination == nullptr ||
      pagination->role != PLAINROOT_UI_WIDGET_PAGINATION ||
      !plainroot::ui::widgets::owns_widget(pagination->owner, pagination) ||
      (pagination->pagination_page_count == 0 && page_index != 0) ||
      (pagination->pagination_page_count != 0 &&
       page_index >= pagination->pagination_page_count))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  return update_pagination(pagination, pagination->pagination_page_count,
                           page_index, true);
}

extern "C" plainroot_ui_result_v1 plainroot_ui_pagination_get_page_v1(
    const plainroot_ui_widget* pagination, uint32_t* page_index,
    uint32_t* page_count) {
  if (pagination == nullptr || page_index == nullptr || page_count == nullptr ||
      pagination->role != PLAINROOT_UI_WIDGET_PAGINATION ||
      !plainroot::ui::widgets::owns_widget(pagination->owner, pagination))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *page_index = pagination->pagination_page_index;
  *page_count = pagination->pagination_page_count;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_paged_widget_set_changed_v1(
    plainroot_ui_widget* widget, plainroot_ui_pagination_page_changed_fn changed, void* user_data) {
  if (!widget || (widget->role != PLAINROOT_UI_WIDGET_PAGINATION && widget->role != PLAINROOT_UI_WIDGET_CAROUSEL) ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  widget->pagination_changed = changed;
  widget->pagination_user_data = user_data;
  return PLAINROOT_UI_RESULT_OK;
}
