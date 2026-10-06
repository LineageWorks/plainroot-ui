#include "widgets_internal.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <new>
#include <string_view>

namespace {

constexpr uint32_t style_properties =
    LATTICE_UI_STYLE_TEXT_COLOR_ROLE | LATTICE_UI_STYLE_CORNER_RADIUS;
constexpr uint32_t widget_states =
    LATTICE_UI_WIDGET_STATE_FOCUSED | LATTICE_UI_WIDGET_STATE_PRESSED |
    LATTICE_UI_WIDGET_STATE_ENABLED | LATTICE_UI_WIDGET_STATE_CHECKED |
    LATTICE_UI_WIDGET_STATE_SELECTED | LATTICE_UI_WIDGET_STATE_INVALID |
    LATTICE_UI_WIDGET_STATE_EXPANDED;

struct color_variable {
  std::string_view name;
  uint32_t role;
};

constexpr std::array<color_variable, LATTICE_UI_COLOR_ROLE_COUNT> color_variables{{
    {"--lattice-color-canvas", LATTICE_UI_COLOR_CANVAS},
    {"--lattice-color-surface", LATTICE_UI_COLOR_SURFACE},
    {"--lattice-color-surface-variant", LATTICE_UI_COLOR_SURFACE_VARIANT},
    {"--lattice-color-text-primary", LATTICE_UI_COLOR_TEXT_PRIMARY},
    {"--lattice-color-text-secondary", LATTICE_UI_COLOR_TEXT_SECONDARY},
    {"--lattice-color-primary", LATTICE_UI_COLOR_ACCENT},
    {"--lattice-color-on-primary", LATTICE_UI_COLOR_ON_ACCENT},
    {"--lattice-color-focus", LATTICE_UI_COLOR_FOCUS},
    {"--lattice-color-danger", LATTICE_UI_COLOR_DANGER},
}};

constexpr std::array<std::pair<std::string_view, uint32_t>,
                     LATTICE_UI_SPACING_COUNT_V2> spacing_variables{{
    std::pair{"--lattice-space-0", LATTICE_UI_SPACE_0},
    std::pair{"--lattice-space-1", LATTICE_UI_SPACE_1},
    std::pair{"--lattice-space-2", LATTICE_UI_SPACE_2},
    std::pair{"--lattice-space-3", LATTICE_UI_SPACE_3},
    std::pair{"--lattice-space-4", LATTICE_UI_SPACE_4},
    std::pair{"--lattice-space-6", LATTICE_UI_SPACE_6},
    std::pair{"--lattice-space-8", LATTICE_UI_SPACE_8},
    std::pair{"--lattice-space-12", LATTICE_UI_SPACE_12},
}};

bool class_character(char value, bool first) {
  const bool letter = (value >= 'A' && value <= 'Z') ||
                      (value >= 'a' && value <= 'z');
  const bool digit = value >= '0' && value <= '9';
  return letter || value == '_' || (!first && (digit || value == '-'));
}

bool whitespace(char value) {
  return value == ' ' || value == '\t' || value == '\n' || value == '\r' ||
         value == '\f' || value == '\v';
}

bool parse_class_list(std::string_view input,
                      std::vector<std::string>* output) {
  size_t position = 0;
  while (position < input.size()) {
    while (position < input.size() && whitespace(input[position]))
      ++position;
    const size_t start = position;
    while (position < input.size() && !whitespace(input[position]))
      ++position;
    if (start == position) continue;
    const auto token = input.substr(start, position - start);
    for (size_t index = 0; index < token.size(); ++index) {
      if (!class_character(token[index], index == 0)) return false;
    }
    output->emplace_back(token);
  }
  return true;
}

uint32_t widget_state(const lattice_ui_widget* widget) {
  lattice_ui_accessibility_info_v1 info{};
  info.struct_size = sizeof(info);
  if (lattice_ui_widget_accessibility_v1(widget, &info) !=
      LATTICE_UI_RESULT_OK)
    return 0;
  return info.state;
}

size_t specificity(const lattice_ui_style_rule_data& rule) {
  return static_cast<size_t>(rule.widget_role != 0) + rule.classes.size() +
         static_cast<size_t>(std::popcount(rule.state_mask));
}

bool contains_class(const lattice_ui_widget* widget,
                    const std::string& wanted) {
  return std::find(widget->style_classes.begin(), widget->style_classes.end(),
                   wanted) != widget->style_classes.end();
}

bool matches(const lattice_ui_style_rule_data& rule,
             const lattice_ui_widget* widget, uint32_t state) {
  if (rule.widget_role != 0 && rule.widget_role != widget->role) return false;
  if ((state & rule.state_mask) != rule.state_values) return false;
  return std::all_of(rule.classes.begin(), rule.classes.end(),
                     [widget](const std::string& name) {
                       return contains_class(widget, name);
                     });
}

bool valid_declarations(const lattice_ui_style_declarations_v1& style) {
  return style.struct_size >= sizeof(style) &&
         (style.property_mask & ~style_properties) == 0 &&
         (((style.property_mask & LATTICE_UI_STYLE_TEXT_COLOR_ROLE) == 0) ||
          style.text_color_role < LATTICE_UI_COLOR_ROLE_COUNT) &&
         (((style.property_mask & LATTICE_UI_STYLE_CORNER_RADIUS) == 0) ||
          (std::isfinite(style.corner_radius) && style.corner_radius >= 0.0F &&
           style.corner_radius <= 256.0F));
}

}  // namespace

namespace lattice::ui::widgets {

lattice_ui_style_declarations_v1 resolve_style_internal(
    const lattice_ui_widget* widget) {
  lattice_ui_style_declarations_v1 result{};
  result.struct_size = sizeof(result);
  if (widget == nullptr || widget->owner == nullptr) return result;

  const uint32_t state = widget_state(widget);
  for (const auto& rule : widget->owner->style_rules) {
    if (!matches(rule, widget, state)) continue;
    const auto& declarations = rule.declarations;
    if ((declarations.property_mask & LATTICE_UI_STYLE_TEXT_COLOR_ROLE) != 0) {
      result.text_color_role = declarations.text_color_role;
      result.property_mask |= LATTICE_UI_STYLE_TEXT_COLOR_ROLE;
    }
    if ((declarations.property_mask & LATTICE_UI_STYLE_CORNER_RADIUS) != 0) {
      result.corner_radius = declarations.corner_radius;
      result.property_mask |= LATTICE_UI_STYLE_CORNER_RADIUS;
    }
  }
  return result;
}

}  // namespace lattice::ui::widgets

extern "C" lattice_ui_result_v1 lattice_ui_context_set_style_rules_v1(
    lattice_ui_context* context, const lattice_ui_style_rule_v1* rules,
    size_t rule_count) {
  if (context == nullptr || (rule_count != 0 && rules == nullptr) ||
      rule_count > 100000)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::vector<lattice_ui_style_rule_data> replacement;
    replacement.reserve(rule_count);
    for (size_t index = 0; index < rule_count; ++index) {
      const auto& source = rules[index];
      if (source.struct_size < sizeof(source) ||
          (source.classes_length != 0 && source.classes_utf8 == nullptr) ||
          source.widget_role > LATTICE_UI_WIDGET_SPLIT_BUTTON ||
          (source.state_mask & ~widget_states) != 0 ||
          (source.state_values & ~source.state_mask) != 0 ||
          !valid_declarations(source.declarations))
        return LATTICE_UI_RESULT_INVALID_ARGUMENT;
      lattice_ui_style_rule_data rule;
      rule.widget_role = source.widget_role;
      rule.state_mask = source.state_mask;
      rule.state_values = source.state_values;
      rule.declarations = source.declarations;
      if (!parse_class_list(
              std::string_view(source.classes_utf8 == nullptr
                                   ? "" : source.classes_utf8,
                               source.classes_length),
              &rule.classes))
        return LATTICE_UI_RESULT_INVALID_ARGUMENT;
      replacement.push_back(std::move(rule));
    }
    std::stable_sort(replacement.begin(), replacement.end(),
        [](const auto& left, const auto& right) {
          return specificity(left) < specificity(right);
        });
    context->style_rules.swap(replacement);
    lattice::ui::widgets::mark_dirty(context);
    return LATTICE_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return LATTICE_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return LATTICE_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" lattice_ui_result_v1 lattice_ui_widget_set_style_classes_v1(
    lattice_ui_widget* widget, const char* classes_utf8,
    uint32_t classes_length) {
  if (widget == nullptr ||
      (classes_length != 0 && classes_utf8 == nullptr) ||
      !lattice::ui::widgets::owns_widget(widget->owner, widget))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::vector<std::string> replacement;
    if (!parse_class_list(
            std::string_view(classes_utf8 == nullptr ? "" : classes_utf8,
                             classes_length),
            &replacement))
      return LATTICE_UI_RESULT_INVALID_ARGUMENT;
    widget->style_classes.swap(replacement);
    lattice::ui::widgets::mark_dirty(widget->owner);
    return LATTICE_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return LATTICE_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return LATTICE_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" lattice_ui_result_v1 lattice_ui_context_color_variable_v1(
    const lattice_ui_context* context, const char* variable_utf8,
    uint32_t variable_length, float rgba[4]) {
  if (context == nullptr || variable_utf8 == nullptr || rgba == nullptr)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  const std::string_view name(variable_utf8, variable_length);
  const auto found = std::find_if(
      color_variables.begin(), color_variables.end(),
      [name](const color_variable& variable) { return variable.name == name; });
  if (found == color_variables.end())
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  std::copy_n(context->theme.colors[found->role], 4, rgba);
  return LATTICE_UI_RESULT_OK;
}

extern "C" lattice_ui_result_v1 lattice_ui_context_spacing_variable_v2(
    const lattice_ui_context* context, const char* variable_utf8,
    uint32_t variable_length, float* value) {
  if (context == nullptr || variable_utf8 == nullptr || value == nullptr)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  const std::string_view name(variable_utf8, variable_length);
  const auto found = std::find_if(
      spacing_variables.begin(), spacing_variables.end(),
      [name](const auto& variable) { return variable.first == name; });
  if (found == spacing_variables.end())
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *value = context->spacing_tokens[found->second];
  return LATTICE_UI_RESULT_OK;
}
