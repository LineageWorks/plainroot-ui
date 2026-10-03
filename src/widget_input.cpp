#include "widgets_internal.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

bool contains(const lattice_ui_rect_v1& bounds, float x, float y) {
  return x >= bounds.x && y >= bounds.y && x < bounds.x + bounds.width &&
         y < bounds.y + bounds.height;
}

lattice_ui_widget* hit_test(lattice_ui_widget* widget, float x, float y) {
  if (widget == nullptr || !contains(widget->bounds, x, y)) return nullptr;
  for (auto child = widget->children.rbegin(); child != widget->children.rend();
       ++child) {
    if (auto* hit = hit_test(*child, x, y)) return hit;
  }
  return widget->role == LATTICE_UI_WIDGET_BUTTON ? widget : nullptr;
}

void collect_buttons(lattice_ui_widget* widget,
                     std::vector<lattice_ui_widget*>& buttons) {
  if (widget->role == LATTICE_UI_WIDGET_BUTTON) buttons.push_back(widget);
  for (auto* child : widget->children) collect_buttons(child, buttons);
}

void focus_next(lattice_ui_context* context, bool backwards) {
  std::vector<lattice_ui_widget*> buttons;
  collect_buttons(context->modal_root == nullptr ? context->root
                                                 : context->modal_root,
                  buttons);
  if (buttons.empty()) {
    context->focused = nullptr;
    return;
  }
  auto current = std::find(buttons.begin(), buttons.end(), context->focused);
  if (current == buttons.end()) {
    context->focused = backwards ? buttons.back() : buttons.front();
    return;
  }
  const auto index = static_cast<size_t>(current - buttons.begin());
  const auto next = backwards
                        ? (index + buttons.size() - 1) % buttons.size()
                        : (index + 1) % buttons.size();
  context->focused = buttons[next];
}

}  // namespace

extern "C" lattice_ui_result_v1 lattice_ui_context_handle_event_v1(
    lattice_ui_context* context, const lattice_ui_event_v1* event) {
  if (context == nullptr || event == nullptr ||
      event->struct_size < sizeof(*event) ||
      event->type < LATTICE_UI_EVENT_POINTER_DOWN ||
      event->type > LATTICE_UI_EVENT_FOCUS_LOST)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  if (event->type == LATTICE_UI_EVENT_FOCUS_LOST) {
    context->focused = nullptr;
    context->pressed = nullptr;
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
        if (activated != nullptr && activated->callback != nullptr)
          activated->callback(activated->callback_data, activated);
        return LATTICE_UI_RESULT_OK;
      }
      case LATTICE_UI_EVENT_KEY_DOWN: {
        if (event->key == LATTICE_UI_KEY_TAB) {
          focus_next(context, (event->modifiers & LATTICE_UI_MODIFIER_SHIFT) != 0);
        } else if (event->key == LATTICE_UI_KEY_ESCAPE) {
          if (context->modal_root != nullptr &&
              context->modal_options.dismiss_on_escape != 0)
            return lattice::ui::widgets::dismiss_modal(
                context, LATTICE_UI_MODAL_DISMISS_ESCAPE);
        } else if ((event->key == LATTICE_UI_KEY_ENTER ||
                    event->key == LATTICE_UI_KEY_SPACE) &&
                   context->focused != nullptr &&
                   context->focused->callback != nullptr) {
          context->focused->callback(context->focused->callback_data,
                                     context->focused);
        } else if (event->key != LATTICE_UI_KEY_ENTER &&
                   event->key != LATTICE_UI_KEY_ESCAPE &&
                   event->key != LATTICE_UI_KEY_SPACE) {
          return LATTICE_UI_RESULT_INVALID_ARGUMENT;
        }
        return LATTICE_UI_RESULT_OK;
      }
      default:
        return LATTICE_UI_RESULT_INVALID_ARGUMENT;
    }
  } catch (...) {
    return LATTICE_UI_RESULT_INTERNAL_ERROR;
  }
}
