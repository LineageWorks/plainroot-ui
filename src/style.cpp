#include "widgets_internal.hpp"
#include "responsive_breakpoints.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <iterator>
#include <new>
#include <string_view>

namespace {

constexpr uint32_t style_properties =
    PLAINROOT_UI_STYLE_TEXT_COLOR_ROLE | PLAINROOT_UI_STYLE_CORNER_RADIUS;
constexpr uint32_t widget_states =
    PLAINROOT_UI_WIDGET_STATE_FOCUSED | PLAINROOT_UI_WIDGET_STATE_PRESSED |
    PLAINROOT_UI_WIDGET_STATE_ENABLED | PLAINROOT_UI_WIDGET_STATE_CHECKED |
    PLAINROOT_UI_WIDGET_STATE_SELECTED | PLAINROOT_UI_WIDGET_STATE_INVALID |
    PLAINROOT_UI_WIDGET_STATE_EXPANDED | PLAINROOT_UI_WIDGET_STATE_HOVERED |
    PLAINROOT_UI_WIDGET_STATE_DISABLED | PLAINROOT_UI_WIDGET_STATE_BUSY;

struct color_variable {
  std::string_view name;
  uint32_t role;
};

constexpr color_variable color_variables[]{
    {"--plainroot-color-canvas", PLAINROOT_UI_COLOR_CANVAS},
    {"--plainroot-color-surface", PLAINROOT_UI_COLOR_SURFACE_V3},
    {"--plainroot-color-surface-variant", PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3},
    {"--plainroot-color-text-primary", PLAINROOT_UI_COLOR_TEXT_PRIMARY},
    {"--plainroot-color-text-secondary", PLAINROOT_UI_COLOR_TEXT_SECONDARY},
    {"--plainroot-color-primary", PLAINROOT_UI_COLOR_PRIMARY_V3},
    {"--plainroot-color-on-primary", PLAINROOT_UI_COLOR_ON_PRIMARY_V3},
    {"--plainroot-color-accent", PLAINROOT_UI_COLOR_PRIMARY_V3},
    {"--plainroot-color-on-accent", PLAINROOT_UI_COLOR_ON_PRIMARY_V3},
    {"--plainroot-color-focus", PLAINROOT_UI_COLOR_PRIMARY_V3},
    {"--plainroot-color-danger", PLAINROOT_UI_COLOR_ERROR_V3},
    {"--plainroot-color-on-danger", PLAINROOT_UI_COLOR_ON_ERROR_V3},
    {"--plainroot-color-danger-container", PLAINROOT_UI_COLOR_ERROR_CONTAINER_V3},
    {"--plainroot-color-on-danger-container", PLAINROOT_UI_COLOR_ON_ERROR_CONTAINER_V3},
    {"--plainroot-color-error", PLAINROOT_UI_COLOR_ERROR_V3},
    {"--plainroot-color-on-error", PLAINROOT_UI_COLOR_ON_ERROR_V3},
    {"--plainroot-color-error-container", PLAINROOT_UI_COLOR_ERROR_CONTAINER_V3},
    {"--plainroot-color-on-error-container", PLAINROOT_UI_COLOR_ON_ERROR_CONTAINER_V3},
    {"--plainroot-color-success", PLAINROOT_UI_COLOR_SUCCESS_V5},
    {"--plainroot-color-on-success", PLAINROOT_UI_COLOR_ON_SUCCESS_V5},
    {"--plainroot-color-success-container", PLAINROOT_UI_COLOR_SUCCESS_CONTAINER_V5},
    {"--plainroot-color-on-success-container", PLAINROOT_UI_COLOR_ON_SUCCESS_CONTAINER_V5},
    {"--plainroot-color-warning", PLAINROOT_UI_COLOR_WARNING_V5},
    {"--plainroot-color-on-warning", PLAINROOT_UI_COLOR_ON_WARNING_V5},
    {"--plainroot-color-warning-container", PLAINROOT_UI_COLOR_WARNING_CONTAINER_V5},
    {"--plainroot-color-on-warning-container", PLAINROOT_UI_COLOR_ON_WARNING_CONTAINER_V5},
    {"--plainroot-color-info", PLAINROOT_UI_COLOR_INFO_V5},
    {"--plainroot-color-on-info", PLAINROOT_UI_COLOR_ON_INFO_V5},
    {"--plainroot-color-info-container", PLAINROOT_UI_COLOR_INFO_CONTAINER_V5},
    {"--plainroot-color-on-info-container", PLAINROOT_UI_COLOR_ON_INFO_CONTAINER_V5},
    {"--plainroot-color-primary-container", PLAINROOT_UI_COLOR_PRIMARY_CONTAINER_V3},
    {"--plainroot-color-on-primary-container", PLAINROOT_UI_COLOR_ON_PRIMARY_CONTAINER_V3},
    {"--plainroot-color-secondary", PLAINROOT_UI_COLOR_SECONDARY_V3},
    {"--plainroot-color-on-secondary", PLAINROOT_UI_COLOR_ON_SECONDARY_V3},
    {"--plainroot-color-secondary-container", PLAINROOT_UI_COLOR_SECONDARY_CONTAINER_V3},
    {"--plainroot-color-on-secondary-container", PLAINROOT_UI_COLOR_ON_SECONDARY_CONTAINER_V3},
    {"--plainroot-color-tertiary", PLAINROOT_UI_COLOR_TERTIARY_V3},
    {"--plainroot-color-on-tertiary", PLAINROOT_UI_COLOR_ON_TERTIARY_V3},
    {"--plainroot-color-tertiary-container", PLAINROOT_UI_COLOR_TERTIARY_CONTAINER_V3},
    {"--plainroot-color-on-tertiary-container", PLAINROOT_UI_COLOR_ON_TERTIARY_CONTAINER_V3},
    {"--plainroot-color-on-surface", PLAINROOT_UI_COLOR_ON_SURFACE_V3},
    {"--plainroot-color-surface-dim", PLAINROOT_UI_COLOR_SURFACE_DIM_V3},
    {"--plainroot-color-surface-bright", PLAINROOT_UI_COLOR_SURFACE_BRIGHT_V3},
    {"--plainroot-color-surface-container-lowest", PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOWEST_V3},
    {"--plainroot-color-surface-container-low", PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3},
    {"--plainroot-color-surface-container", PLAINROOT_UI_COLOR_SURFACE_CONTAINER_V3},
    {"--plainroot-color-surface-container-high", PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGH_V3},
    {"--plainroot-color-surface-container-highest", PLAINROOT_UI_COLOR_SURFACE_CONTAINER_HIGHEST_V3},
    {"--plainroot-color-on-surface-variant", PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3},
    {"--plainroot-color-outline", PLAINROOT_UI_COLOR_OUTLINE_V3},
    {"--plainroot-color-outline-variant", PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3},
    {"--plainroot-color-inverse-surface", PLAINROOT_UI_COLOR_INVERSE_SURFACE_V3},
    {"--plainroot-color-inverse-on-surface", PLAINROOT_UI_COLOR_INVERSE_ON_SURFACE_V3},
    {"--plainroot-color-inverse-primary", PLAINROOT_UI_COLOR_INVERSE_PRIMARY_V3},
    {"--plainroot-color-shadow", PLAINROOT_UI_COLOR_SHADOW_V3},
    {"--plainroot-color-scrim", PLAINROOT_UI_COLOR_SCRIM_V3},
    {"--plainroot-color-surface-tint", PLAINROOT_UI_COLOR_SURFACE_TINT_V3},
    {"--plainroot-color-primary-fixed", PLAINROOT_UI_COLOR_PRIMARY_FIXED_V3},
    {"--plainroot-color-primary-fixed-dim", PLAINROOT_UI_COLOR_PRIMARY_FIXED_DIM_V3},
    {"--plainroot-color-on-primary-fixed", PLAINROOT_UI_COLOR_ON_PRIMARY_FIXED_V3},
    {"--plainroot-color-on-primary-fixed-variant", PLAINROOT_UI_COLOR_ON_PRIMARY_FIXED_VARIANT_V3},
    {"--plainroot-color-secondary-fixed", PLAINROOT_UI_COLOR_SECONDARY_FIXED_V3},
    {"--plainroot-color-secondary-fixed-dim", PLAINROOT_UI_COLOR_SECONDARY_FIXED_DIM_V3},
    {"--plainroot-color-on-secondary-fixed", PLAINROOT_UI_COLOR_ON_SECONDARY_FIXED_V3},
    {"--plainroot-color-on-secondary-fixed-variant", PLAINROOT_UI_COLOR_ON_SECONDARY_FIXED_VARIANT_V3},
    {"--plainroot-color-tertiary-fixed", PLAINROOT_UI_COLOR_TERTIARY_FIXED_V3},
    {"--plainroot-color-tertiary-fixed-dim", PLAINROOT_UI_COLOR_TERTIARY_FIXED_DIM_V3},
    {"--plainroot-color-on-tertiary-fixed", PLAINROOT_UI_COLOR_ON_TERTIARY_FIXED_V3},
    {"--plainroot-color-on-tertiary-fixed-variant", PLAINROOT_UI_COLOR_ON_TERTIARY_FIXED_VARIANT_V3},
};

constexpr std::array<std::pair<std::string_view, uint32_t>,
                     PLAINROOT_UI_SPACING_COUNT_V2> spacing_variables{{
    std::pair{"--plainroot-space-0", PLAINROOT_UI_SPACE_0},
    std::pair{"--plainroot-space-1", PLAINROOT_UI_SPACE_1},
    std::pair{"--plainroot-space-2", PLAINROOT_UI_SPACE_2},
    std::pair{"--plainroot-space-3", PLAINROOT_UI_SPACE_3},
    std::pair{"--plainroot-space-4", PLAINROOT_UI_SPACE_4},
    std::pair{"--plainroot-space-6", PLAINROOT_UI_SPACE_6},
    std::pair{"--plainroot-space-8", PLAINROOT_UI_SPACE_8},
    std::pair{"--plainroot-space-12", PLAINROOT_UI_SPACE_12},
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

uint32_t widget_state(const plainroot_ui_widget* widget) {
  plainroot_ui_accessibility_info_v1 info{};
  info.struct_size = sizeof(info);
  if (plainroot_ui_widget_accessibility_v1(widget, &info) !=
      PLAINROOT_UI_RESULT_OK)
    return 0;
  return info.state;
}

size_t specificity(const plainroot_ui_style_rule_data& rule) {
  return static_cast<size_t>(rule.widget_role != 0) + rule.classes.size() +
         static_cast<size_t>(std::popcount(rule.state_mask));
}

bool contains_class(const plainroot_ui_widget* widget,
                    const std::string& wanted) {
  return std::find(widget->style_classes.begin(), widget->style_classes.end(),
                   wanted) != widget->style_classes.end();
}

bool matches(const plainroot_ui_style_rule_data& rule,
             const plainroot_ui_widget* widget, uint32_t state) {
  const auto* context = widget == nullptr ? nullptr : widget->owner;
  if (rule.has_viewport_condition) {
    if (rule.viewport_condition_impossible || context == nullptr ||
        !context->has_logical_viewport)
      return false;
    float width = context->logical_viewport_width;
    float height = context->logical_viewport_height;
    for (auto* parent = widget->parent; parent != nullptr; parent = parent->parent) {
      if (parent->fixed_content_width <= 0.0F) continue;
      width = parent->fixed_content_width;
      height = parent->fixed_content_height;
      break;
    }
    if (!plainroot::ui::widgets::viewport_condition_matches_internal(
            rule.viewport_condition, width, height))
      return false;
  }
  if (rule.widget_role != 0 && rule.widget_role != widget->role) return false;
  if ((state & rule.state_mask) != rule.state_values) return false;
  return std::all_of(rule.classes.begin(), rule.classes.end(),
                     [widget](const std::string& name) {
                       return contains_class(widget, name);
                     });
}

bool valid_declarations(const plainroot_ui_style_declarations_v1& style) {
  return style.struct_size >= sizeof(style) &&
         (style.property_mask & ~style_properties) == 0 &&
         (((style.property_mask & PLAINROOT_UI_STYLE_TEXT_COLOR_ROLE) == 0) ||
          style.text_color_role < PLAINROOT_UI_COLOR_ROLE_COUNT_V5) &&
         (((style.property_mask & PLAINROOT_UI_STYLE_CORNER_RADIUS) == 0) ||
          (std::isfinite(style.corner_radius) && style.corner_radius >= 0.0F &&
           style.corner_radius <= 256.0F));
}

bool valid_declarations_v2(const plainroot_ui_style_declarations_v2& style) {
  constexpr uint32_t properties = PLAINROOT_UI_STYLE_SURFACE_COLOR_ROLE_V2 |
      PLAINROOT_UI_STYLE_BORDER_COLOR_ROLE_V2 |
      PLAINROOT_UI_STYLE_BORDER_WIDTH_V2 | PLAINROOT_UI_STYLE_PADDING_V2 |
      PLAINROOT_UI_STYLE_GAP_V2;
  if (style.struct_size < sizeof(style) || !valid_declarations(style.base) ||
      (style.property_mask & ~properties) != 0)
    return false;
  if ((style.property_mask & PLAINROOT_UI_STYLE_SURFACE_COLOR_ROLE_V2) != 0 &&
      style.surface_color_role >= PLAINROOT_UI_COLOR_ROLE_COUNT_V5)
    return false;
  if ((style.property_mask & PLAINROOT_UI_STYLE_BORDER_COLOR_ROLE_V2) != 0 &&
      style.border_color_role >= PLAINROOT_UI_COLOR_ROLE_COUNT_V5)
    return false;
  if ((style.property_mask & PLAINROOT_UI_STYLE_BORDER_WIDTH_V2) != 0 &&
      (!std::isfinite(style.border_width) || style.border_width < 0.0F ||
       style.border_width > 64.0F))
    return false;
  if ((style.property_mask & PLAINROOT_UI_STYLE_PADDING_V2) != 0 &&
      (!std::isfinite(style.padding_left) || style.padding_left < 0.0F ||
       !std::isfinite(style.padding_top) || style.padding_top < 0.0F ||
       !std::isfinite(style.padding_right) || style.padding_right < 0.0F ||
       !std::isfinite(style.padding_bottom) || style.padding_bottom < 0.0F))
    return false;
  return (style.property_mask & PLAINROOT_UI_STYLE_GAP_V2) == 0 ||
      (std::isfinite(style.gap) && style.gap >= 0.0F && style.gap <= 4096.0F);
}

bool valid_declarations_v3(const plainroot_ui_style_declarations_v3& style) {
  if (style.struct_size < sizeof(style) ||
      !valid_declarations_v2(style.base) ||
      (style.property_mask & ~PLAINROOT_UI_STYLE_MARGIN_V3) != 0)
    return false;
  if ((style.property_mask & PLAINROOT_UI_STYLE_MARGIN_V3) == 0) return true;
  constexpr float maximum_margin = 4096.0F;
  return std::isfinite(style.margin_left) && style.margin_left >= 0.0F &&
      style.margin_left <= maximum_margin &&
      std::isfinite(style.margin_top) && style.margin_top >= 0.0F &&
      style.margin_top <= maximum_margin &&
      std::isfinite(style.margin_right) && style.margin_right >= 0.0F &&
      style.margin_right <= maximum_margin &&
      std::isfinite(style.margin_bottom) && style.margin_bottom >= 0.0F &&
      style.margin_bottom <= maximum_margin;
}

}  // namespace

namespace plainroot::ui::widgets {

plainroot_ui_style_declarations_v1 resolve_style_internal(
    const plainroot_ui_widget* widget) {
  return resolve_style_internal_v2(widget).base;
}

plainroot_ui_style_declarations_v2 resolve_style_internal_v2(
    const plainroot_ui_widget* widget) {
  plainroot_ui_style_declarations_v2 result{};
  result.struct_size = sizeof(result);
  result.base.struct_size = sizeof(result.base);
  if (widget == nullptr || widget->owner == nullptr) return result;

  const uint32_t state = widget_state(widget);
  for (const auto& rule : widget->owner->style_rules) {
    if (!matches(rule, widget, state)) continue;
    const auto& v2 = rule.is_v3 ? rule.declarations_v3.base
                                : rule.declarations_v2;
    const auto& base = rule.is_v2 ? v2.base : rule.declarations;
    if ((base.property_mask & PLAINROOT_UI_STYLE_TEXT_COLOR_ROLE) != 0) {
      result.base.text_color_role = base.text_color_role;
      result.base.property_mask |= PLAINROOT_UI_STYLE_TEXT_COLOR_ROLE;
    }
    if ((base.property_mask & PLAINROOT_UI_STYLE_CORNER_RADIUS) != 0) {
      result.base.corner_radius = base.corner_radius;
      result.base.property_mask |= PLAINROOT_UI_STYLE_CORNER_RADIUS;
    }
    if (!rule.is_v2) continue;
    const auto& declarations = v2;
    if ((declarations.property_mask & PLAINROOT_UI_STYLE_SURFACE_COLOR_ROLE_V2) != 0)
      result.surface_color_role = declarations.surface_color_role;
    if ((declarations.property_mask & PLAINROOT_UI_STYLE_BORDER_COLOR_ROLE_V2) != 0)
      result.border_color_role = declarations.border_color_role;
    if ((declarations.property_mask & PLAINROOT_UI_STYLE_BORDER_WIDTH_V2) != 0)
      result.border_width = declarations.border_width;
    if ((declarations.property_mask & PLAINROOT_UI_STYLE_PADDING_V2) != 0) {
      result.padding_left = declarations.padding_left;
      result.padding_top = declarations.padding_top;
      result.padding_right = declarations.padding_right;
      result.padding_bottom = declarations.padding_bottom;
    }
    if ((declarations.property_mask & PLAINROOT_UI_STYLE_GAP_V2) != 0)
      result.gap = declarations.gap;
    result.property_mask |= declarations.property_mask;
  }
  return result;
}

plainroot_ui_style_declarations_v3 resolve_style_internal_v3(
    const plainroot_ui_widget* widget) {
  plainroot_ui_style_declarations_v3 result{};
  result.struct_size = sizeof(result);
  result.base.struct_size = sizeof(result.base);
  result.base.base.struct_size = sizeof(result.base.base);
  if (widget == nullptr || widget->owner == nullptr) return result;
  const auto base = resolve_style_internal_v2(widget);
  result.base = base;

  const uint32_t state = widget_state(widget);
  for (const auto& rule : widget->owner->style_rules) {
    if (!rule.is_v3 || !matches(rule, widget, state)) continue;
    const auto& declarations = rule.declarations_v3;
    if ((declarations.property_mask & PLAINROOT_UI_STYLE_MARGIN_V3) == 0)
      continue;
    result.margin_left = declarations.margin_left;
    result.margin_top = declarations.margin_top;
    result.margin_right = declarations.margin_right;
    result.margin_bottom = declarations.margin_bottom;
    result.property_mask |= PLAINROOT_UI_STYLE_MARGIN_V3;
  }
  return result;
}

plainroot_ui_style_effects_internal resolve_style_effects_internal(
    const plainroot_ui_widget* widget) {
  plainroot_ui_style_effects_internal result;
  if (widget == nullptr || widget->owner == nullptr) return result;
  const uint32_t state = widget_state(widget);
  for (const auto& rule : widget->owner->style_rules) {
    if (!matches(rule, widget, state)) continue;
    if (rule.has_css_typography) {
      result.typography = rule.css_typography;
      result.has_typography = true;
    }
    if (rule.has_css_opacity) {
      result.opacity = rule.css_opacity;
      result.has_opacity = true;
    }
    if (rule.has_css_transition) {
      result.transition_duration_seconds =
          rule.css_transition_duration_seconds;
      result.transition_easing = rule.css_transition_easing;
      result.has_transition = true;
    }
  }
  return result;
}

uint32_t stylesheet_typography_internal(const plainroot_ui_widget* widget) {
  const auto style = resolve_style_effects_internal(widget);
  return style.has_typography ? style.typography : 0U;
}

void update_style_opacity_targets_internal(plainroot_ui_context* context) {
  if (context == nullptr) return;
  for (const auto& owned : context->widgets) {
    auto* widget = owned.get();
    const auto style = resolve_style_effects_internal(widget);
    const float target = style.has_opacity ? style.opacity : 1.0F;
    if (!widget->style_opacity_initialized) {
      widget->style_opacity = target;
      widget->style_opacity_target = target;
      widget->style_opacity_from = target;
      widget->style_opacity_to = target;
      widget->style_opacity_initialized = true;
      continue;
    }
    if (std::abs(target - widget->style_opacity_target) <= 0.0001F)
      continue;

    widget->style_opacity_target = target;
    if (!style.has_transition || style.transition_duration_seconds <= 0.0F) {
      widget->style_opacity = target;
      widget->style_opacity_from = target;
      widget->style_opacity_to = target;
      widget->style_opacity_animating = false;
      if (widget->style_opacity_transition.struct_size >=
          sizeof(widget->style_opacity_transition))
        (void)plainroot_ui_transition_cancel_v1(
            &widget->style_opacity_transition);
      plainroot::ui::widgets::mark_dirty(context);
      continue;
    }

    plainroot_ui_motion_policy_v1 policy{};
    policy.struct_size = sizeof(policy);
    policy.motion_scale = context->theme.motion_scale;
    policy.reduced_motion = context->theme.reduced_motion;
    plainroot_ui_transition_options_v1 options{};
    options.struct_size = sizeof(options);
    options.pattern = PLAINROOT_UI_TRANSITION_FADE;
    options.axis = PLAINROOT_UI_TRANSITION_AXIS_NONE;
    options.direction = target >= widget->style_opacity
        ? PLAINROOT_UI_TRANSITION_FORWARD : PLAINROOT_UI_TRANSITION_BACKWARD;
    options.entering = 1U;
    options.easing = style.transition_easing;
    options.duration_seconds = style.transition_duration_seconds;
    plainroot_ui_transition_state_v1 transition{};
    transition.struct_size = sizeof(transition);
    const auto result = plainroot_ui_transition_begin_v1(
        &options, &policy, &transition);
    if (result != PLAINROOT_UI_RESULT_OK) {
      widget->style_opacity = target;
      widget->style_opacity_from = target;
      widget->style_opacity_to = target;
      widget->style_opacity_animating = false;
      plainroot::ui::widgets::mark_dirty(context);
      continue;
    }
    widget->style_opacity_from = widget->style_opacity;
    widget->style_opacity_to = target;
    widget->style_opacity_transition = transition;
    widget->style_opacity_animating =
        transition.status == PLAINROOT_UI_TRANSITION_RUNNING;
    if (!widget->style_opacity_animating)
      widget->style_opacity = target;
    plainroot::ui::widgets::mark_dirty(context);
  }
}

float styled_padding_internal(const plainroot_ui_widget* widget, uint32_t edge,
                              float fallback) {
  const auto style = resolve_style_internal_v2(widget);
  if ((style.property_mask & PLAINROOT_UI_STYLE_PADDING_V2) == 0) return fallback;
  switch (edge) {
    case 0: return style.padding_left;
    case 1: return style.padding_top;
    case 2: return style.padding_right;
    default: return style.padding_bottom;
  }
}

float styled_gap_internal(const plainroot_ui_widget* widget, float fallback) {
  const auto style = resolve_style_internal_v2(widget);
  return (style.property_mask & PLAINROOT_UI_STYLE_GAP_V2) != 0
      ? style.gap : fallback;
}

float styled_margin_internal(const plainroot_ui_widget* widget, uint32_t edge,
                             float fallback) {
  const auto style = resolve_style_internal_v3(widget);
  if ((style.property_mask & PLAINROOT_UI_STYLE_MARGIN_V3) == 0) return fallback;
  switch (edge) {
    case 0: return style.margin_left;
    case 1: return style.margin_top;
    case 2: return style.margin_right;
    default: return style.margin_bottom;
  }
}

float spacing_token_internal(const plainroot_ui_context* context,
                             uint32_t token) {
  if (context == nullptr || token >= PLAINROOT_UI_SPACING_COUNT_V2) return 0.0F;
  return context->spacing_tokens[token];
}

bool color_role_for_variable_internal(std::string_view name, uint32_t* role) {
  if (role == nullptr) return false;
  const auto found = std::find_if(
      std::begin(color_variables), std::end(color_variables),
      [name](const color_variable& variable) { return variable.name == name; });
  if (found == std::end(color_variables)) return false;
  *role = found->role;
  return true;
}

}  // namespace plainroot::ui::widgets

extern "C" plainroot_ui_result_v1 plainroot_ui_context_set_style_rules_v1(
    plainroot_ui_context* context, const plainroot_ui_style_rule_v1* rules,
    size_t rule_count) {
  if (context == nullptr || (rule_count != 0 && rules == nullptr) ||
      rule_count > 100000)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::vector<plainroot_ui_style_rule_data> replacement;
    replacement.reserve(rule_count);
    for (size_t index = 0; index < rule_count; ++index) {
      const auto& source = rules[index];
      if (source.struct_size < sizeof(source) ||
          (source.classes_length != 0 && source.classes_utf8 == nullptr) ||
          source.widget_role > PLAINROOT_UI_WIDGET_TREE_ACTION_GROUP ||
          (source.state_mask & ~widget_states) != 0 ||
          (source.state_values & ~source.state_mask) != 0 ||
          !valid_declarations(source.declarations))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      plainroot_ui_style_rule_data rule;
      rule.widget_role = source.widget_role;
      rule.state_mask = source.state_mask;
      rule.state_values = source.state_values;
      rule.declarations = source.declarations;
      rule.is_v2 = false;
      if (!parse_class_list(
              std::string_view(source.classes_utf8 == nullptr
                                   ? "" : source.classes_utf8,
                               source.classes_length),
              &rule.classes))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      replacement.push_back(std::move(rule));
    }
    std::stable_sort(replacement.begin(), replacement.end(),
        [](const auto& left, const auto& right) {
          return specificity(left) < specificity(right);
        });
    context->style_rules.swap(replacement);
    context->stylesheet_source.clear();
    context->stylesheet_active = false;
    plainroot::ui::widgets::mark_dirty(context);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" plainroot_ui_result_v1 plainroot_ui_context_set_style_rules_v2(
    plainroot_ui_context* context, const plainroot_ui_style_rule_v2* rules,
    size_t rule_count) {
  if (context == nullptr || (rule_count != 0 && rules == nullptr) ||
      rule_count > 100000)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::vector<plainroot_ui_style_rule_data> replacement;
    replacement.reserve(rule_count);
    for (size_t index = 0; index < rule_count; ++index) {
      const auto& source = rules[index];
      if (source.struct_size < sizeof(source) ||
          (source.classes_length != 0 && source.classes_utf8 == nullptr) ||
          source.widget_role > PLAINROOT_UI_WIDGET_TREE_ACTION_GROUP ||
          (source.state_mask & ~widget_states) != 0 ||
          (source.state_values & ~source.state_mask) != 0 ||
          !valid_declarations_v2(source.declarations))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      plainroot_ui_style_rule_data rule;
      rule.widget_role = source.widget_role;
      rule.state_mask = source.state_mask;
      rule.state_values = source.state_values;
      rule.declarations_v2 = source.declarations;
      rule.is_v2 = true;
      if (!parse_class_list(
              std::string_view(source.classes_utf8 == nullptr
                                   ? "" : source.classes_utf8,
                               source.classes_length),
              &rule.classes))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      replacement.push_back(std::move(rule));
    }
    std::stable_sort(replacement.begin(), replacement.end(),
        [](const auto& left, const auto& right) {
          return specificity(left) < specificity(right);
        });
    context->style_rules.swap(replacement);
    context->stylesheet_source.clear();
    context->stylesheet_active = false;
    plainroot::ui::widgets::mark_dirty(context);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" plainroot_ui_result_v1 plainroot_ui_context_set_style_rules_v3(
    plainroot_ui_context* context, const plainroot_ui_style_rule_v3* rules,
    size_t rule_count) {
  if (context == nullptr || (rule_count != 0 && rules == nullptr) ||
      rule_count > 100000)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::vector<plainroot_ui_style_rule_data> replacement;
    replacement.reserve(rule_count);
    for (size_t index = 0; index < rule_count; ++index) {
      const auto& source = rules[index];
      if (source.struct_size < sizeof(source) ||
          (source.classes_length != 0 && source.classes_utf8 == nullptr) ||
          source.widget_role > PLAINROOT_UI_WIDGET_TREE_ACTION_GROUP ||
          (source.state_mask & ~widget_states) != 0 ||
          (source.state_values & ~source.state_mask) != 0 ||
          !valid_declarations_v3(source.declarations))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      plainroot_ui_style_rule_data rule;
      rule.widget_role = source.widget_role;
      rule.state_mask = source.state_mask;
      rule.state_values = source.state_values;
      rule.declarations_v3 = source.declarations;
      rule.is_v2 = true;
      rule.is_v3 = true;
      if (!parse_class_list(
              std::string_view(source.classes_utf8 == nullptr
                                   ? "" : source.classes_utf8,
                               source.classes_length),
              &rule.classes))
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
      replacement.push_back(std::move(rule));
    }
    std::stable_sort(replacement.begin(), replacement.end(),
        [](const auto& left, const auto& right) {
          return specificity(left) < specificity(right);
        });
    context->style_rules.swap(replacement);
    context->stylesheet_source.clear();
    context->stylesheet_active = false;
    plainroot::ui::widgets::mark_dirty(context);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_style_classes_v1(
    plainroot_ui_widget* widget, const char* classes_utf8,
    uint32_t classes_length) {
  if (widget == nullptr ||
      (classes_length != 0 && classes_utf8 == nullptr) ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::vector<std::string> replacement;
    if (!parse_class_list(
            std::string_view(classes_utf8 == nullptr ? "" : classes_utf8,
                             classes_length),
            &replacement))
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    widget->style_classes.swap(replacement);
    plainroot::ui::widgets::mark_dirty(widget->owner);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_enabled_v1(
    plainroot_ui_widget* widget, uint32_t enabled) {
  if (widget == nullptr || enabled > 1 ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  widget->enabled = enabled != 0;
  const auto contains = [widget](const plainroot_ui_widget* candidate) {
    for (auto* current = candidate; current != nullptr;
         current = current->parent)
      if (current == widget) return true;
    return false;
  };
  if (!widget->enabled && contains(widget->owner->focused)) {
    widget->owner->focused = nullptr;
    widget->owner->focused_link_run = static_cast<size_t>(-1);
  }
  if (!widget->enabled && contains(widget->owner->pressed)) {
    widget->owner->pressed = nullptr;
    widget->owner->pressed_link_run = static_cast<size_t>(-1);
  }
  if (!widget->enabled && contains(widget->owner->keyboard_pressed)) {
    widget->owner->keyboard_pressed = nullptr;
    widget->owner->keyboard_pressed_key = 0;
  }
  if (!widget->enabled && contains(widget->owner->hovered))
    widget->owner->hovered = nullptr;
  plainroot::ui::widgets::mark_dirty(widget->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_context_color_variable_v1(
    const plainroot_ui_context* context, const char* variable_utf8,
    uint32_t variable_length, float rgba[4]) {
  if (context == nullptr || variable_utf8 == nullptr || rgba == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const std::string_view name(variable_utf8, variable_length);
  const auto found = std::find_if(
      std::begin(color_variables), std::end(color_variables),
      [name](const color_variable& variable) { return variable.name == name; });
  if (found == std::end(color_variables))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  std::copy_n(context->semantic_colors[found->role].begin(), 4, rgba);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_context_spacing_variable_v2(
    const plainroot_ui_context* context, const char* variable_utf8,
    uint32_t variable_length, float* value) {
  if (context == nullptr || variable_utf8 == nullptr || value == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const std::string_view name(variable_utf8, variable_length);
  const auto found = std::find_if(
      spacing_variables.begin(), spacing_variables.end(),
      [name](const auto& variable) { return variable.first == name; });
  if (found == spacing_variables.end())
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *value = context->spacing_tokens[found->second];
  return PLAINROOT_UI_RESULT_OK;
}
