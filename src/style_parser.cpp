#include "widgets_internal.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cctype>
#include <cmath>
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
};

constexpr std::array<std::pair<std::string_view, uint32_t>, 51> widget_roles{{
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
                        plainroot_ui_style_declarations_v3* declarations) {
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

bool parse_stylesheet(plainroot_ui_context* context, std::string_view source,
                      std::vector<parsed_rule>* parsed) {
  std::string uncommented;
  if (!remove_comments(source, &uncommented)) return false;
  const std::string_view css(uncommented);
  size_t position = 0;
  while (position < css.size()) {
    while (position < css.size() &&
           std::isspace(static_cast<unsigned char>(css[position])))
      ++position;
    if (position == css.size()) break;
    const size_t open = css.find('{', position);
    if (open == std::string_view::npos) return false;
    const size_t close = css.find('}', open + 1);
    if (close == std::string_view::npos ||
        css.find('{', open + 1) < close)
      return false;
    parsed_rule rule;
    rule.declarations.struct_size = sizeof(rule.declarations);
    rule.declarations.base.struct_size = sizeof(rule.declarations.base);
    rule.declarations.base.base.struct_size =
        sizeof(rule.declarations.base.base);
    if (!parse_selector(css.substr(position, open - position), &rule) ||
        !parse_declarations(context, css.substr(open + 1, close - open - 1),
                            &rule.declarations))
      return false;
    if (parsed->size() >= 4096) return false;
    parsed->push_back(std::move(rule));
    position = close + 1;
  }
  return true;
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
    context->stylesheet_source = std::move(source);
    context->stylesheet_active = true;
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}
