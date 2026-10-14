#include "widgets_internal.hpp"

#include <cmath>

namespace {

uint32_t icon_codepoint(uint32_t icon) {
  switch (icon) {
    case PLAINROOT_UI_ICON_ADD: return 0xe145;
    case PLAINROOT_UI_ICON_ARROW_BACK: return 0xe5c4;
    case PLAINROOT_UI_ICON_ARROW_FORWARD: return 0xe5c8;
    case PLAINROOT_UI_ICON_CHECK: return 0xe668;
    case PLAINROOT_UI_ICON_CHEVRON_LEFT: return 0xe5cb;
    case PLAINROOT_UI_ICON_CHEVRON_RIGHT: return 0xe5cc;
    case PLAINROOT_UI_ICON_CLOSE: return 0xe5cd;
    case PLAINROOT_UI_ICON_DELETE: return 0xe92e;
    case PLAINROOT_UI_ICON_EDIT: return 0xf097;
    case PLAINROOT_UI_ICON_FAVORITE: return 0xe87e;
    case PLAINROOT_UI_ICON_HOME: return 0xe9b2;
    case PLAINROOT_UI_ICON_INFO: return 0xe88e;
    case PLAINROOT_UI_ICON_MENU: return 0xe5d2;
    case PLAINROOT_UI_ICON_MORE: return 0xe5d4;
    case PLAINROOT_UI_ICON_SEARCH: return 0xef7a;
    case PLAINROOT_UI_ICON_SETTINGS: return 0xe8b8;
    default: return 0;
  }
}

std::string encode_utf8(uint32_t codepoint) {
  std::string result;
  if (codepoint <= 0x7f) {
    result.push_back(static_cast<char>(codepoint));
  } else if (codepoint <= 0x7ff) {
    result.push_back(static_cast<char>(0xc0 | (codepoint >> 6)));
    result.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
  } else {
    result.push_back(static_cast<char>(0xe0 | (codepoint >> 12)));
    result.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
    result.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
  }
  return result;
}

plainroot_ui_widget* create_icon_button(
    plainroot_ui_context* context, uint32_t icon, const char* name,
    uint32_t name_length, uint32_t checked, bool toggle, float flex_weight,
    plainroot_ui_button_activated_fn activated,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  const uint32_t codepoint = icon_codepoint(icon);
  if (context == nullptr || codepoint == 0 || name == nullptr ||
      name_length == 0 || checked > 1 || !std::isfinite(flex_weight) ||
      flex_weight < 0.0F)
    return nullptr;
  try {
    uint32_t rendered_codepoint = codepoint;
    if (context->text_direction == PLAINROOT_UI_TEXT_RTL) {
      switch (icon) {
        case PLAINROOT_UI_ICON_ARROW_BACK:
          rendered_codepoint = icon_codepoint(PLAINROOT_UI_ICON_ARROW_FORWARD);
          break;
        case PLAINROOT_UI_ICON_ARROW_FORWARD:
          rendered_codepoint = icon_codepoint(PLAINROOT_UI_ICON_ARROW_BACK);
          break;
        case PLAINROOT_UI_ICON_CHEVRON_LEFT:
          rendered_codepoint = icon_codepoint(PLAINROOT_UI_ICON_CHEVRON_RIGHT);
          break;
        case PLAINROOT_UI_ICON_CHEVRON_RIGHT:
          rendered_codepoint = icon_codepoint(PLAINROOT_UI_ICON_CHEVRON_LEFT);
          break;
        default:
          break;
      }
    }
    auto* widget = plainroot::ui::widgets::create_widget_internal(
        context, PLAINROOT_UI_WIDGET_BUTTON, flex_weight);
    if (widget == nullptr) return nullptr;
    widget->icon_button = true;
    widget->toggle_icon_button = toggle;
    widget->icon_size = 24.0F;
    widget->text = encode_utf8(rendered_codepoint);
    widget->accessible_name.assign(name, name_length);
    widget->checked = checked != 0;
    widget->callback = activated;
    widget->value_changed = changed;
    widget->callback_data = user_data;

    plainroot_render_text_layout_options_v1 options{};
    options.struct_size = sizeof(options);
    options.utf8 = widget->text.data();
    options.utf8_length = static_cast<uint32_t>(widget->text.size());
    options.font_size = widget->icon_size;
    options.direction = context->text_direction == PLAINROOT_UI_TEXT_RTL
        ? PLAINROOT_RENDER_TEXT_RTL : PLAINROOT_RENDER_TEXT_LTR;
    options.language = context->language.empty()
        ? nullptr : context->language.c_str();
    widget->text_layout = plainroot_render_text_layout_create_v1(
        context->text_context, &options);
    if (widget->text_layout == nullptr) return nullptr;
    widget->text_metrics.struct_size = sizeof(widget->text_metrics);
    if (!plainroot_render_text_layout_metrics_v1(
            widget->text_layout, &widget->text_metrics))
      return nullptr;
    widget->text_metrics.advance_x = std::abs(widget->text_metrics.advance_x);
    return widget;
  } catch (...) {
    return nullptr;
  }
}

}  // namespace

extern "C" plainroot_ui_widget* plainroot_ui_icon_create_v1(
    plainroot_ui_context* context, uint32_t icon, float size,
    uint32_t text_color_role, const char* accessible_name_utf8,
    uint32_t accessible_name_length, float flex_weight) {
  const uint32_t codepoint = icon_codepoint(icon);
  if (context == nullptr || codepoint == 0 || !std::isfinite(size) ||
      size <= 0.0F || size > 4096.0F ||
      text_color_role >= PLAINROOT_UI_COLOR_ROLE_COUNT_V3 ||
      accessible_name_utf8 == nullptr || accessible_name_length == 0 ||
      !std::isfinite(flex_weight) || flex_weight < 0.0F)
    return nullptr;
  try {
    uint32_t rendered_codepoint = codepoint;
    if (context->text_direction == PLAINROOT_UI_TEXT_RTL) {
      switch (icon) {
        case PLAINROOT_UI_ICON_ARROW_BACK:
          rendered_codepoint = icon_codepoint(PLAINROOT_UI_ICON_ARROW_FORWARD);
          break;
        case PLAINROOT_UI_ICON_ARROW_FORWARD:
          rendered_codepoint = icon_codepoint(PLAINROOT_UI_ICON_ARROW_BACK);
          break;
        case PLAINROOT_UI_ICON_CHEVRON_LEFT:
          rendered_codepoint = icon_codepoint(PLAINROOT_UI_ICON_CHEVRON_RIGHT);
          break;
        case PLAINROOT_UI_ICON_CHEVRON_RIGHT:
          rendered_codepoint = icon_codepoint(PLAINROOT_UI_ICON_CHEVRON_LEFT);
          break;
        default:
          break;
      }
    }
    auto* widget = plainroot::ui::widgets::create_widget_internal(
        context, PLAINROOT_UI_WIDGET_ICON, flex_weight);
    if (widget == nullptr) return nullptr;
    widget->text = encode_utf8(rendered_codepoint);
    widget->icon_size = size;
    widget->color_role = text_color_role;
    widget->accessible_name.assign(accessible_name_utf8,
                                   accessible_name_length);

    plainroot_render_text_layout_options_v1 options{};
    options.struct_size = sizeof(options);
    options.utf8 = widget->text.data();
    options.utf8_length = static_cast<uint32_t>(widget->text.size());
    options.font_size = size;
    options.direction = context->text_direction == PLAINROOT_UI_TEXT_RTL
        ? PLAINROOT_RENDER_TEXT_RTL : PLAINROOT_RENDER_TEXT_LTR;
    options.language = context->language.empty()
        ? nullptr : context->language.c_str();
    widget->text_layout = plainroot_render_text_layout_create_v1(
        context->text_context, &options);
    if (widget->text_layout == nullptr) return nullptr;
    widget->text_metrics.struct_size = sizeof(widget->text_metrics);
    if (!plainroot_render_text_layout_metrics_v1(
            widget->text_layout, &widget->text_metrics))
      return nullptr;
    widget->text_metrics.advance_x = std::abs(widget->text_metrics.advance_x);
    return widget;
  } catch (...) {
    return nullptr;
  }
}

extern "C" plainroot_ui_widget* plainroot_ui_icon_button_create_v1(
    plainroot_ui_context* context, uint32_t icon, const char* name,
    uint32_t name_length, float flex_weight,
    plainroot_ui_button_activated_fn activated, void* user_data) {
  return create_icon_button(context, icon, name, name_length, 0, false,
                            flex_weight, activated, nullptr, user_data);
}

extern "C" plainroot_ui_widget* plainroot_ui_toggle_icon_button_create_v1(
    plainroot_ui_context* context, uint32_t icon, const char* name,
    uint32_t name_length, uint32_t checked, float flex_weight,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  return create_icon_button(context, icon, name, name_length, checked, true,
                            flex_weight, nullptr, changed, user_data);
}

extern "C" plainroot_ui_result_v1 plainroot_ui_icon_button_get_checked_v1(
    const plainroot_ui_widget* button, uint32_t* checked) {
  if (button == nullptr || checked == nullptr || !button->icon_button ||
      !button->toggle_icon_button ||
      !plainroot::ui::widgets::owns_widget(button->owner, button))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *checked = button->checked ? 1u : 0u;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_icon_button_set_checked_v1(
    plainroot_ui_widget* button, uint32_t checked) {
  if (button == nullptr || checked > 1 || !button->icon_button ||
      !button->toggle_icon_button ||
      !plainroot::ui::widgets::owns_widget(button->owner, button))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool next = checked != 0;
  if (button->checked != next) {
    button->checked = next;
    plainroot::ui::widgets::mark_dirty(button->owner);
    if (button->value_changed != nullptr)
      button->value_changed(button->callback_data, button);
  }
  return PLAINROOT_UI_RESULT_OK;
}
