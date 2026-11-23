#include "widgets_internal.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cctype>
#include <cmath>
#include <limits>
#include <new>
#include <string_view>
#include <utility>

namespace {

struct parsed_rule {
  uint32_t widget_role = 0;
  std::string classes;
  uint32_t state_mask = 0;
  uint32_t state_values = 0;
  plainroot_ui_style_declarations_v3 declarations{};
  plainroot_ui_responsive_rule_v1 viewport_condition{};
  uint32_t css_typography = 0;
  uint32_t css_transition_easing = PLAINROOT_UI_TRANSITION_EASING_STANDARD;
  float css_opacity = 1.0F;
  float css_transition_duration_seconds = 0.0F;
  bool has_viewport_condition = false;
  bool viewport_condition_impossible = false;
  bool has_css_typography = false;
  bool has_css_opacity = false;
  bool has_css_transition = false;
};

struct parsed_viewport_condition {
  plainroot_ui_responsive_rule_v1 rule{};
  bool active = false;
  bool impossible = false;
};

constexpr std::array<std::pair<std::string_view, uint32_t>, 53> widget_roles{{
    {"container", PLAINROOT_UI_WIDGET_CONTAINER},
    {"label", PLAINROOT_UI_WIDGET_LABEL},
    {"button", PLAINROOT_UI_WIDGET_BUTTON},
    {"text-field", PLAINROOT_UI_WIDGET_TEXT_FIELD},
    {"checkbox", PLAINROOT_UI_WIDGET_CHECKBOX},
    {"radio-group", PLAINROOT_UI_WIDGET_RADIO_GROUP},
    {"radio-button", PLAINROOT_UI_WIDGET_RADIO_BUTTON},
    {"form-field", PLAINROOT_UI_WIDGET_FORM_FIELD},
    {"text-area", PLAINROOT_UI_WIDGET_TEXT_AREA},
    {"switch", PLAINROOT_UI_WIDGET_SWITCH},
    {"slider", PLAINROOT_UI_WIDGET_SLIDER},
    {"number-stepper", PLAINROOT_UI_WIDGET_NUMBER_STEPPER},
    {"list-box", PLAINROOT_UI_WIDGET_LIST_BOX},
    {"list-box-option", PLAINROOT_UI_WIDGET_LIST_BOX_OPTION},
    {"scroll-area", PLAINROOT_UI_WIDGET_SCROLL_AREA},
    {"image", PLAINROOT_UI_WIDGET_IMAGE},
    {"padding", PLAINROOT_UI_WIDGET_PADDING},
    {"alignment", PLAINROOT_UI_WIDGET_ALIGNMENT},
    {"grid", PLAINROOT_UI_WIDGET_GRID},
    {"overlay", PLAINROOT_UI_WIDGET_OVERLAY},
    {"wrap", PLAINROOT_UI_WIDGET_WRAP},
    {"toolbar", PLAINROOT_UI_WIDGET_TOOLBAR},
    {"split-pane", PLAINROOT_UI_WIDGET_SPLIT_PANE},
    {"dropdown", PLAINROOT_UI_WIDGET_DROPDOWN},
    {"view-switcher", PLAINROOT_UI_WIDGET_VIEW_SWITCHER},
    {"tabs", PLAINROOT_UI_WIDGET_TABS},
    {"tab", PLAINROOT_UI_WIDGET_TAB},
    {"rich-text", PLAINROOT_UI_WIDGET_RICH_TEXT},
    {"link", PLAINROOT_UI_WIDGET_LINK},
    {"callout", PLAINROOT_UI_WIDGET_CALLOUT},
    {"divider", PLAINROOT_UI_WIDGET_DIVIDER},
    {"disclosure", PLAINROOT_UI_WIDGET_DISCLOSURE},
    {"button-group", PLAINROOT_UI_WIDGET_BUTTON_GROUP},
    {"button-group-option", PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION},
    {"split-button", PLAINROOT_UI_WIDGET_SPLIT_BUTTON},
    {"table", PLAINROOT_UI_WIDGET_TABLE},
    {"pagination", PLAINROOT_UI_WIDGET_PAGINATION},
    {"carousel", PLAINROOT_UI_WIDGET_CAROUSEL},
    {"list", PLAINROOT_UI_WIDGET_LIST},
    {"list-item", PLAINROOT_UI_WIDGET_LIST_ITEM},
    {"icon", PLAINROOT_UI_WIDGET_ICON},
    {"card", PLAINROOT_UI_WIDGET_CARD},
    {"chip", PLAINROOT_UI_WIDGET_CHIP},
    {"menu", PLAINROOT_UI_WIDGET_MENU},
    {"menu-item", PLAINROOT_UI_WIDGET_MENU_ITEM},
    {"menu-separator", PLAINROOT_UI_WIDGET_MENU_SEPARATOR},
    {"progress-indicator", PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR},
    {"snackbar", PLAINROOT_UI_WIDGET_SNACKBAR},
    {"tree", PLAINROOT_UI_WIDGET_TREE},
    {"tree-item", PLAINROOT_UI_WIDGET_TREE_ITEM},
    {"tree-group", PLAINROOT_UI_WIDGET_TREE_GROUP},
    {"tree-row", PLAINROOT_UI_WIDGET_TREE_ROW},
    {"tree-action-group", PLAINROOT_UI_WIDGET_TREE_ACTION_GROUP},
}};

struct state_selector {
  std::string_view name;
  uint32_t state;
};

constexpr std::array<state_selector, 10> states{{
    {"hover", PLAINROOT_UI_WIDGET_STATE_HOVERED},
    {"focus", PLAINROOT_UI_WIDGET_STATE_FOCUSED},
    {"active", PLAINROOT_UI_WIDGET_STATE_PRESSED},
    {"disabled", PLAINROOT_UI_WIDGET_STATE_DISABLED},
    {"enabled", PLAINROOT_UI_WIDGET_STATE_ENABLED},
    {"checked", PLAINROOT_UI_WIDGET_STATE_CHECKED},
    {"selected", PLAINROOT_UI_WIDGET_STATE_SELECTED},
    {"invalid", PLAINROOT_UI_WIDGET_STATE_INVALID},
    {"expanded", PLAINROOT_UI_WIDGET_STATE_EXPANDED},
    {"busy", PLAINROOT_UI_WIDGET_STATE_BUSY},
}};

std::string_view trim(std::string_view text) {
  while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())))
    text.remove_prefix(1);
  while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())))
    text.remove_suffix(1);
  return text;
}

bool class_char(char value, bool first) {
  const bool letter = (value >= 'A' && value <= 'Z') ||
                      (value >= 'a' && value <= 'z');
  const bool digit = value >= '0' && value <= '9';
  return letter || value == '_' || (!first && (digit || value == '-'));
}

bool parse_selector(std::string_view selector, parsed_rule* output) {
  selector = trim(selector);
  if (selector.empty()) return false;
  size_t position = 0;
  while (position < selector.size() && selector[position] != '.' &&
         selector[position] != ':')
    ++position;
  const auto role_name = selector.substr(0, position);
  if (!role_name.empty() && role_name != "*") {
    const auto role = std::find_if(widget_roles.begin(), widget_roles.end(),
        [role_name](const auto& entry) { return entry.first == role_name; });
    if (role == widget_roles.end()) return false;
    output->widget_role = role->second;
  }

  while (position < selector.size()) {
    const char marker = selector[position++];
    const size_t start = position;
    while (position < selector.size() && selector[position] != '.' &&
           selector[position] != ':')
      ++position;
    const auto name = selector.substr(start, position - start);
    if (name.empty()) return false;
    if (marker == '.') {
      for (size_t index = 0; index < name.size(); ++index)
        if (!class_char(name[index], index == 0)) return false;
      if (!output->classes.empty()) output->classes.push_back(' ');
      output->classes.append(name);
      continue;
    }
    const auto state = std::find_if(states.begin(), states.end(),
        [name](const state_selector& item) { return item.name == name; });
    if (state == states.end()) return false;
    output->state_mask |= state->state;
    output->state_values |= state->state;
  }
  return true;
}

bool variable_value(std::string_view value, std::string_view* name) {
  value = trim(value);
  if (!value.starts_with("var(") || value.back() != ')') return false;
  *name = trim(value.substr(4, value.size() - 5));
  return !name->empty() && name->find_first_of("() ,") == std::string_view::npos;
}

bool parse_color_role(std::string_view value, uint32_t* role) {
  std::string_view variable;
  return variable_value(value, &variable) &&
      plainroot::ui::widgets::color_role_for_variable_internal(variable, role);
}

bool parse_typography_role(std::string_view value, uint32_t* role) {
  std::string_view variable;
  if (role == nullptr || !variable_value(value, &variable)) return false;
  constexpr std::array<std::pair<std::string_view, uint32_t>, 15> roles{{
      {"--plainroot-type-display-large", PLAINROOT_UI_LABEL_DISPLAY_LARGE},
      {"--plainroot-type-display-medium", PLAINROOT_UI_LABEL_DISPLAY_MEDIUM},
      {"--plainroot-type-display-small", PLAINROOT_UI_LABEL_DISPLAY_SMALL},
      {"--plainroot-type-headline-large", PLAINROOT_UI_LABEL_HEADLINE_LARGE},
      {"--plainroot-type-headline-medium", PLAINROOT_UI_LABEL_HEADLINE_MEDIUM},
      {"--plainroot-type-headline-small", PLAINROOT_UI_LABEL_HEADLINE_SMALL},
      {"--plainroot-type-title-large", PLAINROOT_UI_LABEL_TITLE_LARGE},
      {"--plainroot-type-title-medium", PLAINROOT_UI_LABEL_TITLE_MEDIUM},
      {"--plainroot-type-title-small", PLAINROOT_UI_LABEL_TITLE_SMALL},
      {"--plainroot-type-body-large", PLAINROOT_UI_LABEL_BODY},
      {"--plainroot-type-body-medium", PLAINROOT_UI_LABEL_BODY_MEDIUM},
      {"--plainroot-type-body-small", PLAINROOT_UI_LABEL_BODY_SMALL},
      {"--plainroot-type-label-large", PLAINROOT_UI_LABEL_LABEL_LARGE},
      {"--plainroot-type-label-medium", PLAINROOT_UI_LABEL_LABEL_MEDIUM},
      {"--plainroot-type-label-small", PLAINROOT_UI_LABEL_LABEL_SMALL},
  }};
  const auto found = std::find_if(roles.begin(), roles.end(),
      [variable](const auto& entry) { return entry.first == variable; });
  if (found == roles.end()) return false;
  *role = found->second;
  return true;
}

bool parse_opacity(std::string_view value, float* opacity) {
  value = trim(value);
  if (value.empty() || opacity == nullptr) return false;
  const auto parsed = std::from_chars(value.data(), value.data() + value.size(),
                                      *opacity, std::chars_format::general);
  return parsed.ec == std::errc{} &&
      parsed.ptr == value.data() + value.size() &&
      std::isfinite(*opacity) && *opacity >= 0.0F && *opacity <= 1.0F;
}

bool parse_motion_duration(std::string_view value, float* seconds) {
  std::string_view variable;
  if (seconds == nullptr || !variable_value(value, &variable)) return false;
  if (variable == "--plainroot-motion-duration-short") *seconds = 0.15F;
  else if (variable == "--plainroot-motion-duration-medium") *seconds = 0.30F;
  else if (variable == "--plainroot-motion-duration-long") *seconds = 0.50F;
  else return false;
  return true;
}

bool parse_motion_easing(std::string_view value, uint32_t* easing) {
  std::string_view variable;
  if (easing == nullptr || !variable_value(value, &variable)) return false;
  if (variable == "--plainroot-motion-easing-standard")
    *easing = PLAINROOT_UI_TRANSITION_EASING_STANDARD;
  else if (variable == "--plainroot-motion-easing-decelerate")
    *easing = PLAINROOT_UI_TRANSITION_EASING_STANDARD_DECELERATE;
  else if (variable == "--plainroot-motion-easing-accelerate")
    *easing = PLAINROOT_UI_TRANSITION_EASING_STANDARD_ACCELERATE;
  else if (variable == "--plainroot-motion-easing-linear")
    *easing = PLAINROOT_UI_TRANSITION_EASING_LINEAR;
  else return false;
  return true;
}

bool parse_transition(std::string_view value, parsed_rule* rule) {
  if (rule == nullptr) return false;
  std::array<std::string_view, 3> parts{};
  size_t count = 0;
  while (!(value = trim(value)).empty()) {
    if (count == parts.size()) return false;
    const size_t split = value.find_first_of(" \t\r\n\f\v");
    parts[count++] = value.substr(0, split);
    if (split == std::string_view::npos) break;
    value.remove_prefix(split + 1);
  }
  if ((count != 2 && count != 3) || parts[0] != "opacity" ||
      !parse_motion_duration(parts[1], &rule->css_transition_duration_seconds))
    return false;
  if (count == 3 &&
      !parse_motion_easing(parts[2], &rule->css_transition_easing))
    return false;
  rule->has_css_transition = true;
  return true;
}

bool parse_length(const plainroot_ui_context* context, std::string_view value,
                  float* output) {
  value = trim(value);
  std::string_view variable;
  if (variable_value(value, &variable))
    return plainroot_ui_context_spacing_variable_v2(
        context, variable.data(), static_cast<uint32_t>(variable.size()),
        output) == PLAINROOT_UI_RESULT_OK;
  if (value.ends_with("px")) value.remove_suffix(2);
  value = trim(value);
  if (value.empty()) return false;
  const auto result = std::from_chars(value.data(), value.data() + value.size(),
                                      *output, std::chars_format::general);
  return result.ec == std::errc{} && result.ptr == value.data() + value.size() &&
         std::isfinite(*output) && *output >= 0.0F;
}

bool parse_padding(plainroot_ui_context* context, std::string_view value,
                   plainroot_ui_style_declarations_v2* declarations) {
  std::array<float, 4> values{};
  std::array<std::string_view, 4> parts{};
  size_t count = 0;
  while (!(value = trim(value)).empty()) {
    if (count == parts.size()) return false;
    const size_t split = value.find_first_of(" \t\r\n\f\v");
    parts[count++] = value.substr(0, split);
    if (split == std::string_view::npos) break;
    value.remove_prefix(split + 1);
  }
  if (count == 0) return false;
  for (size_t index = 0; index < count; ++index)
    if (!parse_length(context, parts[index], &values[index])) return false;
  switch (count) {
    case 1: values[1] = values[0]; values[2] = values[0]; values[3] = values[0]; break;
    case 2: values[2] = values[0]; values[3] = values[1]; break;
    case 3: values[3] = values[1]; break;
    default: break;
  }
  declarations->padding_top = values[0];
  declarations->padding_right = values[1];
  declarations->padding_bottom = values[2];
  declarations->padding_left = values[3];
  declarations->property_mask |= PLAINROOT_UI_STYLE_PADDING_V2;
  return true;
}

bool parse_declarations(plainroot_ui_context* context, std::string_view block,
                        parsed_rule* rule) {
  if (rule == nullptr) return false;
  auto* declarations = &rule->declarations;
  size_t position = 0;
  while (position < block.size()) {
    while (position < block.size() &&
           (std::isspace(static_cast<unsigned char>(block[position])) ||
            block[position] == ';'))
      ++position;
    if (position == block.size()) break;
    const size_t end = block.find(';', position);
    const auto declaration = trim(block.substr(
        position, end == std::string_view::npos ? block.size() - position
                                                : end - position));
    const size_t colon = declaration.find(':');
    if (colon == std::string_view::npos) return false;
    const auto property = trim(declaration.substr(0, colon));
    const auto value = trim(declaration.substr(colon + 1));
    if (property.empty() || value.empty()) return false;
    uint32_t role = 0;
    float length = 0.0F;
    if (property == "color") {
      if (!parse_color_role(value, &role)) return false;
      declarations->base.base.text_color_role = role;
      declarations->base.base.property_mask |= PLAINROOT_UI_STYLE_TEXT_COLOR_ROLE;
    } else if (property == "background-color") {
      if (!parse_color_role(value, &role)) return false;
      declarations->base.surface_color_role = role;
      declarations->base.property_mask |= PLAINROOT_UI_STYLE_SURFACE_COLOR_ROLE_V2;
    } else if (property == "border-color") {
      if (!parse_color_role(value, &role)) return false;
      declarations->base.border_color_role = role;
      declarations->base.property_mask |= PLAINROOT_UI_STYLE_BORDER_COLOR_ROLE_V2;
    } else if (property == "border-width") {
      if (!parse_length(context, value, &length)) return false;
      declarations->base.border_width = length;
      declarations->base.property_mask |= PLAINROOT_UI_STYLE_BORDER_WIDTH_V2;
    } else if (property == "border-radius") {
      if (!parse_length(context, value, &length)) return false;
      declarations->base.base.corner_radius = length;
      declarations->base.base.property_mask |= PLAINROOT_UI_STYLE_CORNER_RADIUS;
    } else if (property == "padding") {
      if (!parse_padding(context, value, &declarations->base)) return false;
    } else if (property == "gap") {
      if (!parse_length(context, value, &length)) return false;
      declarations->base.gap = length;
      declarations->base.property_mask |= PLAINROOT_UI_STYLE_GAP_V2;
    } else if (property == "margin") {
      plainroot_ui_style_declarations_v2 box{};
      box.struct_size = sizeof(box);
      box.base.struct_size = sizeof(box.base);
      if (!parse_padding(context, value, &box)) return false;
      declarations->margin_left = box.padding_left;
      declarations->margin_top = box.padding_top;
      declarations->margin_right = box.padding_right;
      declarations->margin_bottom = box.padding_bottom;
      declarations->property_mask |= PLAINROOT_UI_STYLE_MARGIN_V3;
    } else if (property == "font-role") {
      if (!parse_typography_role(value, &rule->css_typography)) return false;
      rule->has_css_typography = true;
    } else if (property == "opacity") {
      if (!parse_opacity(value, &rule->css_opacity)) return false;
      rule->has_css_opacity = true;
    } else if (property == "transition") {
      if (!parse_transition(value, rule)) return false;
    } else {
      return false;
    }
    if (end == std::string_view::npos) break;
    position = end + 1;
  }
  return true;
}

bool remove_comments(std::string_view input, std::string* output) {
  output->clear();
  output->reserve(input.size());
  size_t position = 0;
  while (position < input.size()) {
    if (position + 1 < input.size() && input[position] == '/' &&
        input[position + 1] == '*') {
      const size_t end = input.find("*/", position + 2);
      if (end == std::string_view::npos) return false;
      output->push_back(' ');
      position = end + 2;
    } else {
      output->push_back(input[position++]);
    }
  }
  return true;
}

bool parse_query_length(std::string_view text, float* output) {
  text = trim(text);
  if (!text.ends_with("px")) return false;
  text.remove_suffix(2);
  text = trim(text);
  if (text.empty()) return false;
  const auto result = std::from_chars(text.data(), text.data() + text.size(),
                                      *output, std::chars_format::general);
  return result.ec == std::errc{} && result.ptr == text.data() + text.size() &&
         std::isfinite(*output) && *output >= 0.0F && *output <= 1000000.0F;
}

void apply_minimum(parsed_viewport_condition* condition, uint32_t flag,
                   float value) {
  auto& rule = condition->rule;
  if ((rule.constraint_flags & flag) == 0U) {
    if (flag == PLAINROOT_UI_RESPONSIVE_MIN_WIDTH) rule.min_width = value;
    else rule.min_height = value;
  } else if (flag == PLAINROOT_UI_RESPONSIVE_MIN_WIDTH) {
    rule.min_width = std::max(rule.min_width, value);
  } else {
    rule.min_height = std::max(rule.min_height, value);
  }
  rule.constraint_flags |= flag;
}

void apply_maximum(parsed_viewport_condition* condition, uint32_t flag,
                   float exclusive_value) {
  auto& rule = condition->rule;
  if ((rule.constraint_flags & flag) == 0U) {
    if (flag == PLAINROOT_UI_RESPONSIVE_MAX_WIDTH)
      rule.max_width = exclusive_value;
    else
      rule.max_height = exclusive_value;
  } else if (flag == PLAINROOT_UI_RESPONSIVE_MAX_WIDTH) {
    rule.max_width = std::min(rule.max_width, exclusive_value);
  } else {
    rule.max_height = std::min(rule.max_height, exclusive_value);
  }
  rule.constraint_flags |= flag;
}

bool parse_media_feature(std::string_view feature,
                         parsed_viewport_condition* condition) {
  feature = trim(feature);
  const size_t colon = feature.find(':');
  if (colon != std::string_view::npos) {
    const auto name = trim(feature.substr(0, colon));
    float value = 0.0F;
    if (!parse_query_length(feature.substr(colon + 1), &value)) return false;
    if (name == "min-width")
      apply_minimum(condition, PLAINROOT_UI_RESPONSIVE_MIN_WIDTH, value);
    else if (name == "max-width")
      apply_maximum(condition, PLAINROOT_UI_RESPONSIVE_MAX_WIDTH,
                    std::nextafter(value,
                                   std::numeric_limits<float>::infinity()));
    else if (name == "min-height")
      apply_minimum(condition, PLAINROOT_UI_RESPONSIVE_MIN_HEIGHT, value);
    else if (name == "max-height")
      apply_maximum(condition, PLAINROOT_UI_RESPONSIVE_MAX_HEIGHT,
                    std::nextafter(value,
                                   std::numeric_limits<float>::infinity()));
    else
      return false;
    condition->active = true;
    return true;
  }

  size_t operator_position = std::string_view::npos;
  std::string_view operation;
  for (const auto candidate : {std::string_view{">="}, std::string_view{"<="},
                               std::string_view{">"}, std::string_view{"<"},
                               std::string_view{"="}}) {
    const size_t found = feature.find(candidate);
    if (found != std::string_view::npos) {
      operator_position = found;
      operation = candidate;
      break;
    }
  }
  if (operator_position == std::string_view::npos) return false;
  const auto axis = trim(feature.substr(0, operator_position));
  if (axis != "width" && axis != "height") return false;
  float value = 0.0F;
  if (!parse_query_length(feature.substr(operator_position + operation.size()),
                          &value))
    return false;
  const bool width = axis == "width";
  const uint32_t minimum_flag = width ? PLAINROOT_UI_RESPONSIVE_MIN_WIDTH
                                      : PLAINROOT_UI_RESPONSIVE_MIN_HEIGHT;
  const uint32_t maximum_flag = width ? PLAINROOT_UI_RESPONSIVE_MAX_WIDTH
                                      : PLAINROOT_UI_RESPONSIVE_MAX_HEIGHT;
  if (operation == ">=") {
    apply_minimum(condition, minimum_flag, value);
  } else if (operation == ">") {
    apply_minimum(condition, minimum_flag,
                  std::nextafter(value,
                                 std::numeric_limits<float>::infinity()));
  } else if (operation == "<") {
    apply_maximum(condition, maximum_flag, value);
  } else if (operation == "<=") {
    apply_maximum(condition, maximum_flag,
                  std::nextafter(value,
                                 std::numeric_limits<float>::infinity()));
  } else {
    apply_minimum(condition, minimum_flag, value);
    apply_maximum(condition, maximum_flag,
                  std::nextafter(value,
                                 std::numeric_limits<float>::infinity()));
  }
  condition->active = true;
  return true;
}

bool parse_media_query(std::string_view query,
                       parsed_viewport_condition* condition) {
  bool found_feature = false;
  size_t position = 0;
  while (position < query.size()) {
    while (position < query.size() &&
           std::isspace(static_cast<unsigned char>(query[position])))
      ++position;
    if (position == query.size()) break;
    if (query[position] != '(') return false;
    const size_t close = query.find(')', position + 1);
    if (close == std::string_view::npos ||
        !parse_media_feature(query.substr(position + 1,
                                          close - position - 1), condition))
      return false;
    found_feature = true;
    position = close + 1;
    while (position < query.size() &&
           std::isspace(static_cast<unsigned char>(query[position])))
      ++position;
    if (position == query.size()) break;
    if (query.substr(position, 3) != "and") return false;
    position += 3;
  }
  return found_feature;
}

void merge_conditions(parsed_viewport_condition* target,
                      const parsed_viewport_condition& source) {
  const auto& rule = source.rule;
  if ((rule.constraint_flags & PLAINROOT_UI_RESPONSIVE_MIN_WIDTH) != 0U)
    apply_minimum(target, PLAINROOT_UI_RESPONSIVE_MIN_WIDTH, rule.min_width);
  if ((rule.constraint_flags & PLAINROOT_UI_RESPONSIVE_MAX_WIDTH) != 0U)
    apply_maximum(target, PLAINROOT_UI_RESPONSIVE_MAX_WIDTH, rule.max_width);
  if ((rule.constraint_flags & PLAINROOT_UI_RESPONSIVE_MIN_HEIGHT) != 0U)
    apply_minimum(target, PLAINROOT_UI_RESPONSIVE_MIN_HEIGHT, rule.min_height);
  if ((rule.constraint_flags & PLAINROOT_UI_RESPONSIVE_MAX_HEIGHT) != 0U)
    apply_maximum(target, PLAINROOT_UI_RESPONSIVE_MAX_HEIGHT, rule.max_height);
  target->active = target->active || source.active;
  target->impossible = target->impossible || source.impossible;
  if (((target->rule.constraint_flags & PLAINROOT_UI_RESPONSIVE_MIN_WIDTH) != 0U &&
       (target->rule.constraint_flags & PLAINROOT_UI_RESPONSIVE_MAX_WIDTH) != 0U &&
       target->rule.min_width >= target->rule.max_width) ||
      ((target->rule.constraint_flags & PLAINROOT_UI_RESPONSIVE_MIN_HEIGHT) != 0U &&
       (target->rule.constraint_flags & PLAINROOT_UI_RESPONSIVE_MAX_HEIGHT) != 0U &&
       target->rule.min_height >= target->rule.max_height))
    target->impossible = true;
}

size_t specificity(const parsed_rule& rule) {
  const size_t class_count = rule.classes.empty()
      ? 0U : 1U + static_cast<size_t>(std::count(rule.classes.begin(),
                                                rule.classes.end(), ' '));
  return static_cast<size_t>(rule.widget_role != 0U) + class_count +
         static_cast<size_t>(std::popcount(rule.state_mask));
}

bool parse_stylesheet_block(plainroot_ui_context* context,
                            std::string_view css, size_t* position,
                            bool nested, uint32_t media_depth,
                            parsed_viewport_condition condition,
                            std::vector<parsed_rule>* parsed) {
  while (*position < css.size()) {
    while (*position < css.size() &&
           (std::isspace(static_cast<unsigned char>(css[*position])) ||
            css[*position] == ';'))
      ++*position;
    if (*position == css.size()) return !nested;
    if (css[*position] == '}') {
      if (!nested) return false;
      ++*position;
      return true;
    }
    const size_t open = css.find('{', *position);
    const size_t early_close = css.find('}', *position);
    if (open == std::string_view::npos ||
        (early_close != std::string_view::npos && early_close < open))
      return false;
    const auto header = trim(css.substr(*position, open - *position));
    *position = open + 1;
    if (header.starts_with("@media")) {
      if (media_depth >= 4U) return false;
      parsed_viewport_condition nested_condition;
      nested_condition.rule.struct_size = sizeof(nested_condition.rule);
      if (!parse_media_query(trim(header.substr(6)), &nested_condition))
        return false;
      merge_conditions(&nested_condition, condition);
      if (!parse_stylesheet_block(context, css, position, true,
                                  media_depth + 1U, nested_condition, parsed))
        return false;
      continue;
    }

    const size_t close = css.find('}', *position);
    if (close == std::string_view::npos) return false;
    const size_t nested_open = css.find('{', *position);
    if (nested_open != std::string_view::npos && nested_open < close)
      return false;
    parsed_rule rule;
    rule.declarations.struct_size = sizeof(rule.declarations);
    rule.declarations.base.struct_size = sizeof(rule.declarations.base);
    rule.declarations.base.base.struct_size =
        sizeof(rule.declarations.base.base);
    if (!parse_selector(header, &rule) ||
        !parse_declarations(context,
                            css.substr(*position, close - *position), &rule) ||
        (rule.has_css_typography &&
         (rule.widget_role != PLAINROOT_UI_WIDGET_LABEL ||
          rule.state_mask != 0U)))
      return false;
    rule.viewport_condition = condition.rule;
    rule.has_viewport_condition = condition.active;
    rule.viewport_condition_impossible = condition.impossible;
    if (parsed->size() >= 4096U) return false;
    parsed->push_back(std::move(rule));
    *position = close + 1;
  }
  return !nested;
}

bool parse_stylesheet(plainroot_ui_context* context, std::string_view source,
                      std::vector<parsed_rule>* parsed) {
  std::string uncommented;
  if (!remove_comments(source, &uncommented)) return false;
  size_t position = 0;
  parsed_viewport_condition condition;
  condition.rule.struct_size = sizeof(condition.rule);
  return parse_stylesheet_block(context, uncommented, &position, false, 0U,
                                condition, parsed);
}

}  // namespace

extern "C" plainroot_ui_result_v1 plainroot_ui_context_set_stylesheet_v1(
    plainroot_ui_context* context, const char* css_utf8, size_t css_length) {
  if (context == nullptr || (css_length != 0 && css_utf8 == nullptr) ||
      css_length > 1024 * 1024)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::string source(css_utf8 == nullptr ? "" : css_utf8, css_length);
    std::vector<parsed_rule> parsed;
    if (!parse_stylesheet(context, source, &parsed))
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    std::stable_sort(parsed.begin(), parsed.end(),
        [](const parsed_rule& left, const parsed_rule& right) {
          return specificity(left) < specificity(right);
        });
    std::vector<plainroot_ui_style_rule_v3> rules(parsed.size());
    for (size_t index = 0; index < parsed.size(); ++index) {
      const auto& item = parsed[index];
      auto& rule = rules[index];
      rule.struct_size = sizeof(rule);
      rule.widget_role = item.widget_role;
      rule.classes_utf8 = item.classes.data();
      rule.classes_length = static_cast<uint32_t>(item.classes.size());
      rule.state_mask = item.state_mask;
      rule.state_values = item.state_values;
      rule.declarations = item.declarations;
    }
    const auto result = plainroot_ui_context_set_style_rules_v3(
        context, rules.data(), rules.size());
    if (result != PLAINROOT_UI_RESULT_OK) return result;
    if (context->style_rules.size() != parsed.size())
      return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
    for (size_t index = 0; index < parsed.size(); ++index) {
      auto& destination = context->style_rules[index];
      destination.viewport_condition = parsed[index].viewport_condition;
      destination.has_viewport_condition =
          parsed[index].has_viewport_condition;
      destination.viewport_condition_impossible =
          parsed[index].viewport_condition_impossible;
      destination.css_typography = parsed[index].css_typography;
      destination.has_css_typography = parsed[index].has_css_typography;
      destination.css_opacity = parsed[index].css_opacity;
      destination.has_css_opacity = parsed[index].has_css_opacity;
      destination.css_transition_duration_seconds =
          parsed[index].css_transition_duration_seconds;
      destination.css_transition_easing =
          parsed[index].css_transition_easing;
      destination.has_css_transition = parsed[index].has_css_transition;
    }
    context->stylesheet_source = std::move(source);
    context->stylesheet_active = true;
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}
