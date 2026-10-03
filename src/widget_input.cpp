#include "widgets_internal.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <vector>

namespace {

bool contains(const lattice_ui_rect_v1& bounds, float x, float y) {
  return x >= bounds.x && y >= bounds.y && x < bounds.x + bounds.width &&
         y < bounds.y + bounds.height;
}

bool focusable(const lattice_ui_widget* widget) {
  return widget->role == LATTICE_UI_WIDGET_BUTTON ||
         widget->role == LATTICE_UI_WIDGET_TEXT_FIELD ||
         widget->role == LATTICE_UI_WIDGET_CHECKBOX ||
         widget->role == LATTICE_UI_WIDGET_RADIO_BUTTON;
}

lattice_ui_widget* hit_test(lattice_ui_widget* widget, float x, float y) {
  if (widget == nullptr || !contains(widget->bounds, x, y)) return nullptr;
  for (auto child = widget->children.rbegin(); child != widget->children.rend();
       ++child) {
    if (auto* hit = hit_test(*child, x, y)) return hit;
  }
  if (widget->role == LATTICE_UI_WIDGET_LABEL && widget->parent != nullptr &&
      widget->parent->role == LATTICE_UI_WIDGET_FORM_FIELD) {
    for (auto* sibling : widget->parent->children)
      if (focusable(sibling)) return sibling;
  }
  return focusable(widget) ? widget : nullptr;
}

void collect_focusable(lattice_ui_widget* widget,
                       std::vector<lattice_ui_widget*>& output) {
  if (widget->role == LATTICE_UI_WIDGET_RADIO_GROUP) {
    auto selected = std::find_if(widget->children.begin(), widget->children.end(),
        [widget](const lattice_ui_widget* option) {
          return widget->has_selected_value &&
                 option->radio_value == widget->selected_value;
        });
    if (selected == widget->children.end() && !widget->children.empty())
      selected = widget->children.begin();
    if (selected != widget->children.end()) output.push_back(*selected);
    return;
  }
  if (focusable(widget)) output.push_back(widget);
  for (auto* child : widget->children) collect_focusable(child, output);
}

void focus_next(lattice_ui_context* context, bool backwards) {
  std::vector<lattice_ui_widget*> focusables;
  collect_focusable(context->modal_root == nullptr ? context->root
                                                    : context->modal_root,
                    focusables);
  if (focusables.empty()) {
    context->focused = nullptr;
    return;
  }
  auto current = std::find(focusables.begin(), focusables.end(),
                           context->focused);
  if (current == focusables.end()) {
    context->focused = backwards ? focusables.back() : focusables.front();
    return;
  }
  const auto index = static_cast<size_t>(current - focusables.begin());
  const auto next = backwards
                        ? (index + focusables.size() - 1) % focusables.size()
                        : (index + 1) % focusables.size();
  context->focused = focusables[next];
}

size_t previous_character(const std::string& text, size_t position) {
  if (position == 0) return 0;
  --position;
  while (position > 0 &&
         (static_cast<unsigned char>(text[position]) & 0xC0u) == 0x80u)
    --position;
  return position;
}

size_t next_character(const std::string& text, size_t position) {
  if (position >= text.size()) return text.size();
  ++position;
  while (position < text.size() &&
         (static_cast<unsigned char>(text[position]) & 0xC0u) == 0x80u)
    ++position;
  return position;
}

size_t cursor_from_x(const lattice_ui_widget* field, float x) {
  if (field->owner->text_direction == LATTICE_UI_TEXT_RTL ||
      field->text_layout == nullptr)
    return field->text.size();
  const float local_x = x - field->bounds.x -
                        field->owner->theme.spacing * 0.6F;
  const size_t count =
      lattice_render_text_layout_glyph_count(field->text_layout);
  if (count == 0 || local_x <= 0.0F) return 0;
  float nearest = std::numeric_limits<float>::max();
  size_t result = 0;
  float right_edge = 0.0F;
  for (size_t index = 0; index < count; ++index) {
    lattice_render_text_glyph_v1 glyph{};
    glyph.struct_size = sizeof(glyph);
    if (!lattice_render_text_layout_glyph_v1(field->text_layout, index,
                                              &glyph))
      continue;
    const float midpoint = glyph.x + glyph.advance_x * 0.5F;
    const float distance = std::abs(local_x - midpoint);
    if (distance < nearest) {
      nearest = distance;
      result = local_x <= midpoint ? glyph.cluster
                                   : next_character(field->text, glyph.cluster);
    }
    right_edge = std::max(right_edge, glyph.x + glyph.advance_x);
  }
  return local_x >= right_edge ? field->text.size() : result;
}

bool word_character(const std::string& text, size_t position) {
  const auto first = static_cast<unsigned char>(text[position]);
  if (first < 0x80u)
    return std::isalnum(first) != 0 || first == '_';

  uint32_t codepoint = 0;
  if ((first & 0xE0u) == 0xC0u) {
    codepoint = first & 0x1Fu;
    codepoint = (codepoint << 6) |
        (static_cast<unsigned char>(text[position + 1]) & 0x3Fu);
  } else if ((first & 0xF0u) == 0xE0u) {
    codepoint = first & 0x0Fu;
    codepoint = (codepoint << 6) |
        (static_cast<unsigned char>(text[position + 1]) & 0x3Fu);
    codepoint = (codepoint << 6) |
        (static_cast<unsigned char>(text[position + 2]) & 0x3Fu);
  } else {
    codepoint = first & 0x07u;
    codepoint = (codepoint << 6) |
        (static_cast<unsigned char>(text[position + 1]) & 0x3Fu);
    codepoint = (codepoint << 6) |
        (static_cast<unsigned char>(text[position + 2]) & 0x3Fu);
    codepoint = (codepoint << 6) |
        (static_cast<unsigned char>(text[position + 3]) & 0x3Fu);
  }
  const bool punctuation_or_space =
      codepoint == 0x00A0u || codepoint == 0x1680u ||
      (codepoint >= 0x2000u && codepoint <= 0x206Fu) ||
      (codepoint >= 0x2E00u && codepoint <= 0x2E7Fu) ||
      (codepoint >= 0x3000u && codepoint <= 0x303Fu) ||
      (codepoint >= 0xFE10u && codepoint <= 0xFE1Fu) ||
      (codepoint >= 0xFE30u && codepoint <= 0xFE4Fu) ||
      (codepoint >= 0xFF01u && codepoint <= 0xFF0Fu) ||
      (codepoint >= 0xFF1Au && codepoint <= 0xFF20u) ||
      (codepoint >= 0xFF3Bu && codepoint <= 0xFF40u) ||
      (codepoint >= 0xFF5Bu && codepoint <= 0xFF65u);
  return !punctuation_or_space;
}

void select_word(lattice_ui_widget* field, size_t position) {
  if (field->text.empty()) return;
  position = std::min(position, field->text.size());
  if (position == field->text.size())
    position = previous_character(field->text, position);
  while (position > 0 &&
         (static_cast<unsigned char>(field->text[position]) & 0xC0u) == 0x80u)
    --position;

  size_t begin = position;
  size_t end = next_character(field->text, begin);
  if (word_character(field->text, begin)) {
    while (begin > 0) {
      const size_t previous = previous_character(field->text, begin);
      if (!word_character(field->text, previous)) break;
      begin = previous;
    }
    while (end < field->text.size() && word_character(field->text, end))
      end = next_character(field->text, end);
  }
  field->selection_anchor = begin;
  field->cursor = end;
}

void erase_selection(lattice_ui_widget* field) {
  const size_t begin = std::min(field->cursor, field->selection_anchor);
  const size_t end = std::max(field->cursor, field->selection_anchor);
  if (begin != end) field->text.erase(begin, end - begin);
  field->cursor = field->selection_anchor = begin;
}

 lattice_ui_result_v1 update_field(lattice_ui_widget* field) {
  const auto result = lattice::ui::widgets::set_widget_text_internal(
      field, field->text);
  if (result != LATTICE_UI_RESULT_OK) return result;
  if (field->value_changed != nullptr)
    field->value_changed(field->callback_data, field);
  return LATTICE_UI_RESULT_OK;
}

void activate(lattice_ui_widget* widget) {
  if (widget == nullptr) return;
  if (widget->role == LATTICE_UI_WIDGET_CHECKBOX) {
    widget->checked = !widget->checked;
    lattice::ui::widgets::mark_dirty(widget->owner);
    if (widget->value_changed != nullptr)
      widget->value_changed(widget->callback_data, widget);
  } else if (widget->role == LATTICE_UI_WIDGET_RADIO_BUTTON &&
             widget->parent != nullptr) {
    auto* group = widget->parent;
    if (!group->has_selected_value ||
        group->selected_value != widget->radio_value) {
      group->selected_value = widget->radio_value;
      group->has_selected_value = true;
      lattice::ui::widgets::mark_dirty(group->owner);
      if (group->value_changed != nullptr)
        group->value_changed(group->callback_data, group);
    }
  } else if (widget->role == LATTICE_UI_WIDGET_BUTTON &&
             widget->callback != nullptr) {
    widget->callback(widget->callback_data, widget);
  }
}

void move_radio(lattice_ui_context* context, bool backwards) {
  auto* focused = context->focused;
  if (focused == nullptr || focused->role != LATTICE_UI_WIDGET_RADIO_BUTTON ||
      focused->parent == nullptr)
    return;
  const auto& options = focused->parent->children;
  const auto current = std::find(options.begin(), options.end(), focused);
  if (current == options.end() || options.empty()) return;
  const size_t index = static_cast<size_t>(current - options.begin());
  context->focused = options[backwards ? (index + options.size() - 1) % options.size()
                                       : (index + 1) % options.size()];
  activate(context->focused);
}

}  // namespace

extern "C" lattice_ui_result_v1 lattice_ui_context_handle_event_v1(
    lattice_ui_context* context, const lattice_ui_event_v1* event) {
  if (context == nullptr || event == nullptr ||
      event->struct_size < sizeof(*event) ||
      event->type < LATTICE_UI_EVENT_POINTER_DOWN ||
      event->type > LATTICE_UI_EVENT_POINTER_MOVE)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  if (event->type == LATTICE_UI_EVENT_FOCUS_LOST) {
    context->focused = nullptr;
    context->pressed = nullptr;
    context->text_selection_dragging = false;
    context->last_text_click_widget = nullptr;
    return LATTICE_UI_RESULT_OK;
  }
  if (context->root == nullptr || !context->laid_out)
    return LATTICE_UI_RESULT_INSUFFICIENT_SPACE;

  try {
    switch (event->type) {
      case LATTICE_UI_EVENT_POINTER_DOWN: {
        if (!std::isfinite(event->x) || !std::isfinite(event->y))
          return LATTICE_UI_RESULT_INVALID_ARGUMENT;
        if (context->modal_root != nullptr &&
            !contains(context->modal_panel_bounds, event->x, event->y)) {
          context->focused = nullptr;
          context->pressed = nullptr;
          if (context->modal_options.dismiss_on_backdrop != 0)
            return lattice::ui::widgets::dismiss_modal(
                context, LATTICE_UI_MODAL_DISMISS_BACKDROP);
          return LATTICE_UI_RESULT_OK;
        }
        auto* hit = hit_test(context->modal_root == nullptr ? context->root
                                                            : context->modal_root,
                             event->x, event->y);
        context->focused = hit;
        context->pressed = hit;
        context->text_selection_dragging =
            hit != nullptr && hit->role == LATTICE_UI_WIDGET_TEXT_FIELD;
        if (context->text_selection_dragging) {
          hit->cursor = hit->selection_anchor = cursor_from_x(hit, event->x);
          const auto now = std::chrono::steady_clock::now();
          const auto elapsed = now - context->last_text_click_time;
          const bool is_double_click =
              context->last_text_click_widget == hit &&
              elapsed <= std::chrono::milliseconds(500) &&
              std::abs(event->x - context->last_text_click_x) <= 8.0F;
          if (is_double_click) {
            select_word(hit, hit->cursor);
            context->text_selection_dragging = false;
          }
          context->last_text_click_widget = hit;
          context->last_text_click_x = event->x;
          context->last_text_click_time = now;
        } else {
          context->last_text_click_widget = nullptr;
        }
        return LATTICE_UI_RESULT_OK;
      }
      case LATTICE_UI_EVENT_POINTER_UP: {
        if (!std::isfinite(event->x) || !std::isfinite(event->y))
          return LATTICE_UI_RESULT_INVALID_ARGUMENT;
        auto* hit = hit_test(context->modal_root == nullptr ? context->root
                                                            : context->modal_root,
                             event->x, event->y);
        auto* activated = context->pressed == hit ? hit : nullptr;
        context->pressed = nullptr;
        context->text_selection_dragging = false;
        activate(activated);
        return LATTICE_UI_RESULT_OK;
      }
      case LATTICE_UI_EVENT_POINTER_MOVE:
        if (!std::isfinite(event->x) || !std::isfinite(event->y))
          return LATTICE_UI_RESULT_INVALID_ARGUMENT;
        if (context->text_selection_dragging && context->focused != nullptr &&
            context->focused->role == LATTICE_UI_WIDGET_TEXT_FIELD) {
          context->focused->cursor = cursor_from_x(context->focused, event->x);
          lattice::ui::widgets::mark_dirty(context);
        }
        return LATTICE_UI_RESULT_OK;
      case LATTICE_UI_EVENT_KEY_DOWN: {
        auto* focused = context->focused;
        if (event->key == LATTICE_UI_KEY_TAB) {
          focus_next(context, (event->modifiers & LATTICE_UI_MODIFIER_SHIFT) != 0);
        } else if (event->key == LATTICE_UI_KEY_ESCAPE) {
          if (context->modal_root != nullptr &&
              context->modal_options.dismiss_on_escape != 0)
            return lattice::ui::widgets::dismiss_modal(
                context, LATTICE_UI_MODAL_DISMISS_ESCAPE);
        } else if ((event->key == LATTICE_UI_KEY_ENTER ||
                    event->key == LATTICE_UI_KEY_SPACE) &&
                   focused != nullptr && focused->role != LATTICE_UI_WIDGET_TEXT_FIELD) {
          activate(focused);
        } else if (event->key == LATTICE_UI_KEY_UP ||
                   event->key == LATTICE_UI_KEY_LEFT) {
          move_radio(context, true);
        } else if (event->key == LATTICE_UI_KEY_DOWN ||
                   event->key == LATTICE_UI_KEY_RIGHT) {
          move_radio(context, false);
        } else if (focused != nullptr &&
                   focused->role == LATTICE_UI_WIDGET_TEXT_FIELD) {
          const bool shift = (event->modifiers & LATTICE_UI_MODIFIER_SHIFT) != 0;
          switch (event->key) {
            case LATTICE_UI_KEY_SPACE:
              (void)lattice_ui_context_insert_text_v1(context, " ", 1);
              break;
            case LATTICE_UI_KEY_BACKSPACE:
              if (focused->cursor != focused->selection_anchor) {
                erase_selection(focused);
                if (const auto result = update_field(focused);
                    result != LATTICE_UI_RESULT_OK)
                  return result;
              } else if (focused->cursor > 0) {
                const auto previous = previous_character(focused->text,
                                                         focused->cursor);
                focused->text.erase(previous, focused->cursor - previous);
                focused->cursor = focused->selection_anchor = previous;
                if (const auto result = update_field(focused);
                    result != LATTICE_UI_RESULT_OK)
                  return result;
              }
              break;
            case LATTICE_UI_KEY_DELETE:
              if (focused->cursor != focused->selection_anchor) {
                erase_selection(focused);
                if (const auto result = update_field(focused);
                    result != LATTICE_UI_RESULT_OK)
                  return result;
              } else if (focused->cursor < focused->text.size()) {
                const auto next = next_character(focused->text, focused->cursor);
                focused->text.erase(focused->cursor, next - focused->cursor);
                focused->selection_anchor = focused->cursor;
                if (const auto result = update_field(focused);
                    result != LATTICE_UI_RESULT_OK)
                  return result;
              }
              break;
            case LATTICE_UI_KEY_LEFT:
              focused->cursor = previous_character(focused->text,
                                                   focused->cursor);
              if (!shift) focused->selection_anchor = focused->cursor;
              break;
            case LATTICE_UI_KEY_RIGHT:
              focused->cursor = next_character(focused->text, focused->cursor);
              if (!shift) focused->selection_anchor = focused->cursor;
              break;
            case LATTICE_UI_KEY_HOME:
              focused->cursor = 0;
              if (!shift) focused->selection_anchor = focused->cursor;
              break;
            case LATTICE_UI_KEY_END:
              focused->cursor = focused->text.size();
              if (!shift) focused->selection_anchor = focused->cursor;
              break;
            case LATTICE_UI_KEY_SELECT_ALL:
              focused->selection_anchor = 0;
              focused->cursor = focused->text.size();
              break;
            default: break;
          }
        } else if (event->key != LATTICE_UI_KEY_ENTER &&
                   event->key != LATTICE_UI_KEY_ESCAPE &&
                   event->key != LATTICE_UI_KEY_SPACE &&
                   event->key != LATTICE_UI_KEY_LEFT &&
                   event->key != LATTICE_UI_KEY_RIGHT &&
                   event->key != LATTICE_UI_KEY_UP &&
                   event->key != LATTICE_UI_KEY_DOWN &&
                   event->key != LATTICE_UI_KEY_BACKSPACE &&
                   event->key != LATTICE_UI_KEY_DELETE &&
                   event->key != LATTICE_UI_KEY_HOME &&
                   event->key != LATTICE_UI_KEY_END &&
                   event->key != LATTICE_UI_KEY_SELECT_ALL) {
          return LATTICE_UI_RESULT_INVALID_ARGUMENT;
        }
        return LATTICE_UI_RESULT_OK;
      }
      default: return LATTICE_UI_RESULT_INVALID_ARGUMENT;
    }
  } catch (...) {
    return LATTICE_UI_RESULT_INTERNAL_ERROR;
  }
}
