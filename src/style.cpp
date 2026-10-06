#include "widgets_internal.hpp"

#include <algorithm>
#include <cmath>

namespace {

constexpr uint32_t kStateMask = (1u << 9) - 1u;
constexpr uint32_t kPropertyMask =
    LATTICE_UI_STYLE_TEXT_COLOR | LATTICE_UI_STYLE_SURFACE_COLOR |
    LATTICE_UI_STYLE_BORDER_COLOR | LATTICE_UI_STYLE_BORDER_WIDTH |
    LATTICE_UI_STYLE_CORNER_RADIUS | LATTICE_UI_STYLE_PADDING |
    LATTICE_UI_STYLE_GAP;

bool valid_role(uint32_t role) {
  return role < LATTICE_UI_COLOR_ROLE_COUNT;
}

bool valid_class(const char* value, uint32_t length) {
  if (length == 0) return true;
  if (value == nullptr || length > 128) return false;
  for (uint32_t i = 0; i < length; ++i) {
    const unsigned char ch = static_cast<unsigned char>(value[i]);
    if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
          (ch >= '0' && ch <= '9') || ch == '_' || ch == '-'))
      return false;
  }
  return true;
}

bool valid_rule(const lattice_ui_style_rule_v1& rule) {
  if (rule.struct_size < sizeof(rule) || rule.widget_role >
          LATTICE_UI_WIDGET_SPLIT_BUTTON ||
      ((rule.required_state | rule.forbidden_state) & ~kStateMask) != 0 ||
      (rule.required_state & rule.forbidden_state) != 0 ||
      (rule.properties & ~kPropertyMask) != 0)
    return false;
  if ((rule.properties & LATTICE_UI_STYLE_TEXT_COLOR) != 0 &&
      !valid_role(rule.text_color_role)) return false;
  if ((rule.properties & LATTICE_UI_STYLE_SURFACE_COLOR) != 0 &&
      !valid_role(rule.surface_color_role)) return false;
  if ((rule.properties & LATTICE_UI_STYLE_BORDER_COLOR) != 0 &&
      !valid_role(rule.border_color_role)) return false;
  if ((rule.properties & LATTICE_UI_STYLE_BORDER_WIDTH) != 0 &&
      (!std::isfinite(rule.border_width) || rule.border_width < 0.0F ||
       rule.border_width > 64.0F)) return false;
  if ((rule.properties & LATTICE_UI_STYLE_CORNER_RADIUS) != 0 &&
      (!std::isfinite(rule.corner_radius) || rule.corner_radius < 0.0F ||
       rule.corner_radius > 256.0F)) return false;
  if ((rule.properties & LATTICE_UI_STYLE_PADDING) != 0 &&
      (!std::isfinite(rule.padding_left) || rule.padding_left < 0.0F ||
       !std::isfinite(rule.padding_top) || rule.padding_top < 0.0F ||
       !std::isfinite(rule.padding_right) || rule.padding_right < 0.0F ||
       !std::isfinite(rule.padding_bottom) || rule.padding_bottom < 0.0F))
    return false;
  if ((rule.properties & LATTICE_UI_STYLE_GAP) != 0 &&
      (!std::isfinite(rule.gap) || rule.gap < 0.0F || rule.gap > 4096.0F))
    return false;
  return valid_class(rule.style_class_utf8, rule.style_class_length);
}

}  // namespace

namespace lattice::ui::widgets {

uint32_t widget_state_internal(const lattice_ui_widget* widget) {
  if (widget == nullptr || widget->owner == nullptr) return 0;
  lattice_ui_accessibility_info_v1 info{};
  info.struct_size = sizeof(info);
  if (lattice_ui_widget_accessibility_v1(widget, &info) != LATTICE_UI_RESULT_OK)
    return 0;
  return info.state;
}

lattice_ui_style_rule_v1 resolve_style_internal(
    const lattice_ui_widget* widget) {
  lattice_ui_style_rule_v1 result{};
  if (widget == nullptr || widget->owner == nullptr) return result;
  const uint32_t state = widget_state_internal(widget);
  for (const auto& entry : widget->owner->style_rules) {
    const auto& rule = entry.rule;
    if ((rule.widget_role != 0 && rule.widget_role != widget->role) ||
        (!entry.style_class.empty() &&
         entry.style_class != widget->style_class) ||
        (state & rule.required_state) != rule.required_state ||
        (state & rule.forbidden_state) != 0)
      continue;
    const uint32_t props = rule.properties;
    if ((props & LATTICE_UI_STYLE_TEXT_COLOR) != 0)
      result.text_color_role = rule.text_color_role;
    if ((props & LATTICE_UI_STYLE_SURFACE_COLOR) != 0)
      result.surface_color_role = rule.surface_color_role;
    if ((props & LATTICE_UI_STYLE_BORDER_COLOR) != 0)
      result.border_color_role = rule.border_color_role;
    if ((props & LATTICE_UI_STYLE_BORDER_WIDTH) != 0)
      result.border_width = rule.border_width;
    if ((props & LATTICE_UI_STYLE_CORNER_RADIUS) != 0)
      result.corner_radius = rule.corner_radius;
    if ((props & LATTICE_UI_STYLE_PADDING) != 0) {
      result.padding_left = rule.padding_left;
      result.padding_top = rule.padding_top;
      result.padding_right = rule.padding_right;
      result.padding_bottom = rule.padding_bottom;
    }
    if ((props & LATTICE_UI_STYLE_GAP) != 0) result.gap = rule.gap;
    result.properties |= props;
  }
  result.struct_size = sizeof(result);
  return result;
}

float styled_padding_internal(const lattice_ui_widget* widget, uint32_t edge,
                              float fallback) {
  const auto style = resolve_style_internal(widget);
  if ((style.properties & LATTICE_UI_STYLE_PADDING) == 0) return fallback;
  switch (edge) {
    case 0: return style.padding_left;
    case 1: return style.padding_top;
    case 2: return style.padding_right;
    default: return style.padding_bottom;
  }
}

float styled_gap_internal(const lattice_ui_widget* widget, float fallback) {
  const auto style = resolve_style_internal(widget);
  return (style.properties & LATTICE_UI_STYLE_GAP) != 0 ? style.gap : fallback;
}

}  // namespace lattice::ui::widgets

extern "C" lattice_ui_result_v1 lattice_ui_context_set_style_rules_v1(
    lattice_ui_context* context, const lattice_ui_style_rule_v1* rules,
    size_t rule_count) {
  if (context == nullptr || rule_count > 4096 ||
      (rule_count != 0 && rules == nullptr))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  for (size_t i = 0; i < rule_count; ++i)
    if (!valid_rule(rules[i])) return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  try {
    if (rule_count == 0) context->style_rules.clear();
    else {
      std::vector<lattice_ui_owned_style_rule> copy;
      copy.reserve(rule_count);
      for (size_t i = 0; i < rule_count; ++i) {
        lattice_ui_owned_style_rule entry{};
        entry.rule = rules[i];
        if (rules[i].style_class_length != 0) {
          entry.style_class.assign(rules[i].style_class_utf8,
                                   rules[i].style_class_length);
          entry.rule.style_class_utf8 = nullptr;
          entry.rule.style_class_length = 0;
        }
        copy.push_back(std::move(entry));
      }
      context->style_rules = std::move(copy);
    }
  } catch (const std::bad_alloc&) {
    return LATTICE_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return LATTICE_UI_RESULT_INTERNAL_ERROR;
  }
  context->laid_out = false;
  return LATTICE_UI_RESULT_OK;
}

extern "C" lattice_ui_result_v1 lattice_ui_widget_set_enabled_v1(
    lattice_ui_widget* widget, uint32_t enabled) {
  if (widget == nullptr || enabled > 1 ||
      !lattice::ui::widgets::owns_widget(widget->owner, widget))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  widget->enabled = enabled != 0;
  const auto is_inside = [widget](const lattice_ui_widget* candidate) {
    for (auto* current = candidate; current != nullptr;
         current = current->parent)
      if (current == widget) return true;
    return false;
  };
  if (!widget->enabled && is_inside(widget->owner->focused)) {
    widget->owner->focused = nullptr;
    widget->owner->focused_link_run = static_cast<size_t>(-1);
  }
  if (!widget->enabled && is_inside(widget->owner->pressed)) {
    widget->owner->pressed = nullptr;
    widget->owner->pressed_link_run = static_cast<size_t>(-1);
  }
  return LATTICE_UI_RESULT_OK;
}

extern "C" lattice_ui_result_v1 lattice_ui_widget_set_style_class_v1(
    lattice_ui_widget* widget, const char* style_class_utf8,
    uint32_t style_class_length) {
  if (widget == nullptr ||
      !lattice::ui::widgets::owns_widget(widget->owner, widget) ||
      !valid_class(style_class_utf8, style_class_length))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  try {
    widget->style_class.assign(style_class_utf8 == nullptr ? ""
                                                          : style_class_utf8,
                               style_class_length);
  } catch (const std::bad_alloc&) {
    return LATTICE_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return LATTICE_UI_RESULT_INTERNAL_ERROR;
  }
  widget->owner->laid_out = false;
  return LATTICE_UI_RESULT_OK;
}
