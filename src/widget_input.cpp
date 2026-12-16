#include "widgets_internal.hpp"
#include "accessibility_private.hpp"
#include "widget_rich_text_internal.hpp"
#include "widget_custom_input_internal.hpp"
#include "widget_text_area_internal.hpp"
#include "widget_text_field_internal.hpp"
#include "widget_tree_view_internal.hpp"

#include <plainroot/ui/accessibility.h>
#include <unicode/utf8.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <limits>
#include <vector>

namespace {

constexpr auto kTabHoldNavigationDelay = std::chrono::milliseconds(300);

bool contains(const plainroot_ui_rect_v1& bounds, float x, float y) {
  return x >= bounds.x && y >= bounds.y && x < bounds.x + bounds.width &&
         y < bounds.y + bounds.height;
}

plainroot_ui_widget* modal_dropdown_option_at(plainroot_ui_context* context,
                                              float x, float y) {
  if (context == nullptr || context->modal_root == nullptr ||
      context->open_dropdown == nullptr)
    return nullptr;
  auto* option = plainroot::ui::widgets::dropdown_hit_option_internal(
      context->modal_root, x, y);
  return option != nullptr && option->parent == context->open_dropdown
      ? option
      : nullptr;
}

auto rubber_band_geometry(const plainroot_ui_widget* area) {
  return plainroot::ui::widgets::accessible_geometry(
      area, area->role == PLAINROOT_UI_WIDGET_SCROLL_AREA ? area->viewport_bounds : area->bounds);
}

bool drag_rubber_band(plainroot_ui_context* context, const plainroot_ui_event_v1& event) {
  auto& drag = context->rubber_band;
  if (!drag.area) return false;
  if (event.type != PLAINROOT_UI_EVENT_POINTER_MOVE && event.type != PLAINROOT_UI_EVENT_POINTER_UP)
    return false;
  const bool released = event.type == PLAINROOT_UI_EVENT_POINTER_UP;
  const auto geometry = rubber_band_geometry(drag.area);
  if (context->open_menu || context->open_dropdown || drag.modal_scope != context->modal_root ||
      !geometry.showing ||
      !drag.area->enabled || drag.area->pending_destroy ||
      (released && event.x == -1.0F && event.y == -1.0F)) {
    const bool consumed = drag.active;
    plainroot::ui::widgets::cancel_rubber_band_internal(context);
    return consumed;
  }
  if (!drag.active && std::max(std::abs(event.x - drag.start_x),
                               std::abs(event.y - drag.start_y)) < 5.0F) {
    if (released) plainroot::ui::widgets::cancel_rubber_band_internal(context);
    return false;
  }
  if (!drag.active) {
    context->pending_clicks.clear();
    context->pressed = nullptr;
    context->pressed_link_run = static_cast<size_t>(-1);
  }
  drag.active = true;
  const auto& clip = geometry.visible;
  const float right = clip.x + clip.width;
  const float bottom = clip.y + clip.height;
  const float x = std::clamp(std::min(drag.start_x, event.x), clip.x, right);
  const float y = std::clamp(std::min(drag.start_y, event.y), clip.y, bottom);
  drag.bounds = {sizeof(drag.bounds), x, y,
      std::clamp(std::max(std::max(drag.start_x, event.x), x + 1), x, right) - x,
      std::clamp(std::max(std::max(drag.start_y, event.y), y + 1), y, bottom) - y};
  if (released) {
    const auto finished = drag;
    drag = {};
    plainroot::ui::widgets::mark_dirty(context);
    if (finished.area->rubber_band_update)
      finished.area->rubber_band_update(finished.area->rubber_band_data, finished.area,
          PLAINROOT_UI_RUBBER_BAND_COMMIT, &finished.bounds, finished.modifiers);
    else
      finished.area->rubber_band_callback(finished.area->rubber_band_data, finished.area,
                                          &finished.bounds, finished.modifiers);
  } else {
    plainroot::ui::widgets::mark_dirty(context);
    if (drag.area->rubber_band_update) {
      const auto update = drag;
      update.area->rubber_band_update(update.area->rubber_band_data, update.area,
          PLAINROOT_UI_RUBBER_BAND_UPDATE, &update.bounds, update.modifiers);
    }
  }
  return true;
}

bool focusable(const plainroot_ui_widget* widget) {
  return widget != nullptr &&
         (widget->input_callback != nullptr ||
          plainroot::ui::widgets::overflow_tooltip_needed(widget) ||
          (widget->role == PLAINROOT_UI_WIDGET_TABLE &&
           widget->table_sort_changed != nullptr) ||
          widget->text_input_callback != nullptr ||
          widget->role == PLAINROOT_UI_WIDGET_BUTTON ||
          widget->role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON ||
          widget->role == PLAINROOT_UI_WIDGET_CHIP ||
          widget->role == PLAINROOT_UI_WIDGET_TEXT_FIELD ||
          widget->role == PLAINROOT_UI_WIDGET_TEXT_AREA ||
          widget->role == PLAINROOT_UI_WIDGET_CHECKBOX ||
          widget->role == PLAINROOT_UI_WIDGET_SWITCH ||
          widget->role == PLAINROOT_UI_WIDGET_SLIDER ||
          widget->role == PLAINROOT_UI_WIDGET_NUMBER_STEPPER ||
          widget->role == PLAINROOT_UI_WIDGET_DROPDOWN ||
          widget->role == PLAINROOT_UI_WIDGET_LINK ||
          widget->role == PLAINROOT_UI_WIDGET_DISCLOSURE ||
          widget->role == PLAINROOT_UI_WIDGET_RADIO_BUTTON ||
          widget->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION ||
          widget->role == PLAINROOT_UI_WIDGET_LIST_BOX_OPTION ||
          widget->role == PLAINROOT_UI_WIDGET_MENU_ITEM ||
          widget->role == PLAINROOT_UI_WIDGET_SPLIT_PANE ||
          (widget->role == PLAINROOT_UI_WIDGET_SCROLL_AREA &&
           widget->scroll_keyboard_navigation &&
           (!widget->owner->has_layout ||
            (widget->viewport_bounds.width > 0.0F && widget->viewport_bounds.height > 0.0F &&
             (widget->content_bounds.width > widget->viewport_bounds.width ||
              widget->content_bounds.height > widget->viewport_bounds.height)))) ||
          widget->role == PLAINROOT_UI_WIDGET_TABS ||
          widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER ||
          widget->role == PLAINROOT_UI_WIDGET_TIME_PICKER ||
          widget->role == PLAINROOT_UI_WIDGET_TREE);
}

bool widget_in_active_branch(const plainroot_ui_widget* target,
                             const plainroot_ui_widget* branch) {
  const plainroot_ui_widget* child = nullptr;
  for (auto* current = target; current != nullptr;
       child = current, current = current->parent) {
    if (current->pending_destroy || !current->enabled ||
        !current->presence_visible)
      return false;
    if (child != nullptr) {
      if ((current->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
           current->role == PLAINROOT_UI_WIDGET_TABS) &&
          (current->active_index >= current->children.size() ||
           current->children[current->active_index] != child))
        return false;
      if (current->role == PLAINROOT_UI_WIDGET_DISCLOSURE &&
          !current->expanded && current->disclosure_header_action != child)
        return false;
      if (current->role == PLAINROOT_UI_WIDGET_DROPDOWN &&
          !current->dropdown_open)
        return false;
    }
    if (current == branch) return true;
  }
  return false;
}

bool has_input_handler(const plainroot_ui_widget* widget) {
  return widget != nullptr &&
      (widget->input_callback != nullptr ||
       (widget->role == PLAINROOT_UI_WIDGET_TABLE &&
        widget->table_sort_changed != nullptr));
}

bool input_chip_removal_key(const plainroot_ui_widget* widget, uint32_t key) {
  return widget != nullptr && widget->role == PLAINROOT_UI_WIDGET_CHIP &&
         widget->chip_type == PLAINROOT_UI_CHIP_INPUT &&
         (key == PLAINROOT_UI_KEY_BACKSPACE ||
          key == PLAINROOT_UI_KEY_DELETE);
}

struct FocusTarget {
  plainroot_ui_widget* widget = nullptr;
  size_t link_run = static_cast<size_t>(-1);
};

size_t previous_character(const std::string& text, size_t position);
size_t next_character(const std::string& text, size_t position);

class accessibility_focus_change_scope {
 public:
  explicit accessibility_focus_change_scope(plainroot_ui_context* context)
      : context_(context), previous_(context == nullptr ? nullptr
                                                       : context->focused) {}
  ~accessibility_focus_change_scope() {
    if (context_ == nullptr || context_->focused == previous_) return;
    if (previous_ != nullptr)
      plainroot::ui::widgets::queue_accessibility_change_internal(
          context_, previous_->accessibility_id,
          PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS);
    if (context_->focused != nullptr)
      plainroot::ui::widgets::queue_accessibility_change_internal(
          context_, context_->focused->accessibility_id,
          PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS);
  }

 private:
  plainroot_ui_context* context_;
  plainroot_ui_widget* previous_;
};

class text_selection_change_scope {
 public:
  explicit text_selection_change_scope(plainroot_ui_context* context)
      : context_(context), previous_(context->focused),
        anchor_(previous_ ? previous_->selection_anchor : 0),
        cursor_(previous_ ? previous_->cursor : 0) {}

  ~text_selection_change_scope() {
    auto* current = context_->focused;
    if (!current || current->pending_destroy ||
        (current->role != PLAINROOT_UI_WIDGET_TEXT_FIELD &&
         current->role != PLAINROOT_UI_WIDGET_TEXT_AREA))
      return;
    if (current == previous_) {
      if (current->selection_anchor == anchor_ && current->cursor == cursor_)
        return;
      if (current->field_mode != 2)
        plainroot::ui::widgets::queue_accessibility_change_internal(
            context_, current->accessibility_id,
            PLAINROOT_UI_ACCESSIBILITY_CHANGE_VALUE);
    }
    if (current->text_area_selection_changed)
      current->text_area_selection_changed(current->text_area_selection_data, current);
  }

 private:
  plainroot_ui_context* context_;
  plainroot_ui_widget* previous_;
  size_t anchor_;
  size_t cursor_;
};

bool on_split_divider(const plainroot_ui_widget* widget, float x, float y) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_SPLIT_PANE ||
      widget->children.size() != 2)
    return false;
  const auto divider =
      plainroot::ui::widgets::split_divider_bounds_internal(widget);
  const bool horizontal = widget->axis == PLAINROOT_UI_AXIS_HORIZONTAL;
  const float center = horizontal ? divider.x + divider.width * 0.5F
                                  : divider.y + divider.height * 0.5F;
  const float coordinate = horizontal ? x : y;
  return coordinate >= center - 5.0F && coordinate <= center + 5.0F &&
         (horizontal ? y >= divider.y && y <= divider.y + divider.height
                     : x >= divider.x && x <= divider.x + divider.width);
}

void set_split_from_pointer(plainroot_ui_widget* widget, float x, float y) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_SPLIT_PANE)
    return;
  const bool horizontal = widget->axis == PLAINROOT_UI_AXIS_HORIZONTAL;
  const float extent = horizontal ? widget->bounds.width : widget->bounds.height;
  const float origin = horizontal ? widget->bounds.x : widget->bounds.y;
  const float pointer = horizontal ? x : y;
  const float available = std::max(1.0F, extent - widget->split_divider_size);
  float next = (pointer - origin - widget->split_divider_size * 0.5F) /
               available;
  if (horizontal && plainroot::ui::widgets::text_direction_internal(widget) ==
                        PLAINROOT_UI_TEXT_RTL)
    next = 1.0F - next;
  (void)plainroot_ui_split_pane_set_ratio_v1(widget, next);
}

plainroot_ui_widget* hit_test(plainroot_ui_widget* widget, float x, float y) {
  if (widget == nullptr || !widget->enabled || !widget->presence_visible ||
      !contains(widget->bounds, x, y)) return nullptr;
  if (widget->role == PLAINROOT_UI_WIDGET_DROPDOWN) return widget;
  if (plainroot::ui::widgets::tabs_header_contains_internal(widget, x, y))
    return widget;
  if (on_split_divider(widget, x, y)) return widget;
  if (widget->role == PLAINROOT_UI_WIDGET_TEXT_AREA &&
      (plainroot::ui::widgets::text_direction_internal(widget) ==
               PLAINROOT_UI_TEXT_RTL
           ? x < widget->bounds.x +
                 plainroot::ui::widgets::kTextAreaScrollBarGutter
           : x >= widget->bounds.x + widget->bounds.width -
                 plainroot::ui::widgets::kTextAreaScrollBarGutter) &&
      plainroot::ui::widgets::text_area_thumb_height_internal(widget) > 0.0F)
    return widget;
  if (widget->role == PLAINROOT_UI_WIDGET_SCROLL_AREA &&
      y >= widget->viewport_bounds.y + widget->viewport_bounds.height &&
      x >= widget->viewport_bounds.x &&
      x < widget->viewport_bounds.x + widget->viewport_bounds.width &&
      plainroot::ui::widgets::scroll_area_thumb_width_internal(widget) > 0.0F)
    return widget;
  if (widget->role == PLAINROOT_UI_WIDGET_SCROLL_AREA &&
      (plainroot::ui::widgets::text_direction_internal(widget) ==
               PLAINROOT_UI_TEXT_RTL
           ? x < widget->viewport_bounds.x
           : x >= widget->viewport_bounds.x + widget->viewport_bounds.width) &&
      plainroot::ui::widgets::scroll_area_thumb_height_internal(widget) > 0.0F)
    return widget;
  if (widget->role == PLAINROOT_UI_WIDGET_SCROLL_AREA &&
      !plainroot::ui::widgets::scroll_area_viewport_contains_internal(
          widget, x, y))
    return nullptr;
  if (widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
      widget->role == PLAINROOT_UI_WIDGET_TABS) {
    if (widget->active_index < widget->children.size())
      return hit_test(widget->children[widget->active_index], x, y);
  } else {
    plainroot::ui::widgets::scroll_unproject_point_internal(widget, x, y);
    for (auto child = widget->children.rbegin();
         child != widget->children.rend(); ++child) {
      if (auto* hit = hit_test(*child, x, y)) return hit;
    }
  }
  if (widget->role == PLAINROOT_UI_WIDGET_LABEL && widget->parent != nullptr &&
      widget->parent->role == PLAINROOT_UI_WIDGET_FORM_FIELD) {
    for (auto* sibling : widget->parent->children)
      if (focusable(sibling)) return sibling;
  }
  return focusable(widget) || widget->role == PLAINROOT_UI_WIDGET_RICH_TEXT
      ? widget : nullptr;
}

plainroot_ui_widget* hover_test(plainroot_ui_widget* widget, float x, float y) {
  if (widget == nullptr || !widget->enabled || !widget->presence_visible ||
      !contains(widget->bounds, x, y))
    return nullptr;
  if (widget->role == PLAINROOT_UI_WIDGET_DROPDOWN) return widget;
  if (plainroot::ui::widgets::tabs_header_contains_internal(widget, x, y) ||
      on_split_divider(widget, x, y))
    return widget;
  if (widget->role == PLAINROOT_UI_WIDGET_TEXT_AREA &&
      (plainroot::ui::widgets::text_direction_internal(widget) ==
               PLAINROOT_UI_TEXT_RTL
           ? x < widget->bounds.x +
                 plainroot::ui::widgets::kTextAreaScrollBarGutter
           : x >= widget->bounds.x + widget->bounds.width -
                 plainroot::ui::widgets::kTextAreaScrollBarGutter) &&
      plainroot::ui::widgets::text_area_thumb_height_internal(widget) > 0.0F)
    return widget;
  if (widget->role == PLAINROOT_UI_WIDGET_SCROLL_AREA &&
      y >= widget->viewport_bounds.y + widget->viewport_bounds.height &&
      x >= widget->viewport_bounds.x &&
      x < widget->viewport_bounds.x + widget->viewport_bounds.width &&
      plainroot::ui::widgets::scroll_area_thumb_width_internal(widget) > 0.0F)
    return widget;
  if (widget->role == PLAINROOT_UI_WIDGET_SCROLL_AREA &&
      (plainroot::ui::widgets::text_direction_internal(widget) ==
               PLAINROOT_UI_TEXT_RTL
           ? x < widget->viewport_bounds.x
           : x >= widget->viewport_bounds.x + widget->viewport_bounds.width) &&
      plainroot::ui::widgets::scroll_area_thumb_height_internal(widget) > 0.0F)
    return widget;
  if (widget->role == PLAINROOT_UI_WIDGET_SCROLL_AREA &&
      !plainroot::ui::widgets::scroll_area_viewport_contains_internal(
          widget, x, y))
    return nullptr;
  if (widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
      widget->role == PLAINROOT_UI_WIDGET_TABS) {
    if (widget->active_index < widget->children.size()) {
      if (auto* child = hover_test(widget->children[widget->active_index], x, y))
        return child;
    }
  } else {
    plainroot::ui::widgets::scroll_unproject_point_internal(widget, x, y);
    for (auto child = widget->children.rbegin();
         child != widget->children.rend(); ++child) {
      if (auto* hit = hover_test(*child, x, y)) return hit;
    }
  }
  return widget;
}

void update_hover(plainroot_ui_context* context, float x, float y) {
  plainroot::ui::widgets::update_table_header_hover_internal(context, x, y);
  auto* previous = context->hovered;
  const bool modality_changed = !context->pointer_modality;
  context->pointer_modality = true;
  if (previous != nullptr && context->tooltip_visible == previous)
    context->tooltip_refresh_pending = true;
  auto* modal_dropdown_option = modal_dropdown_option_at(context, x, y);
  if (context->modal_root != nullptr &&
      !contains(context->modal_panel_bounds, x, y) &&
      modal_dropdown_option == nullptr) {
    context->hovered = nullptr;
  } else {
    auto* root = context->modal_root == nullptr ? context->root
                                                : context->modal_root;
    const bool inside_menu =
        plainroot::ui::widgets::menu_chain_contains_point_internal(context, x, y);
    auto* menu_item =
        plainroot::ui::widgets::menu_hit_item_any_internal(context, x, y);
    if (menu_item != nullptr)
      plainroot::ui::widgets::menu_hover_item_internal(context, menu_item);
    auto* option = menu_item != nullptr ? nullptr
        : modal_dropdown_option != nullptr ? modal_dropdown_option
        : plainroot::ui::widgets::dropdown_hit_option_internal(root, x, y);
    const bool inside_snackbar =
        plainroot::ui::widgets::snackbar_contains_point_internal(context, x, y);
    context->hovered = inside_menu ? menu_item
        : menu_item != nullptr ? menu_item
        : inside_snackbar ? hover_test(context->snackbar_widget, x, y)
        : option == nullptr ? hover_test(root, x, y) : option;
  }
  if (context->hovered != previous || modality_changed) {
    context->has_active_animations = true;
    context->tooltip_refresh_pending = true;
    plainroot::ui::widgets::mark_dirty(context);
  }
}

void collect_focusable(plainroot_ui_widget* widget,
                       std::vector<FocusTarget>& output) {
  if (widget == nullptr || !widget->enabled || !widget->presence_visible ||
      widget->pending_destroy || widget->bounds.width <= 0.0F ||
      widget->bounds.height <= 0.0F)
    return;
  if (widget->role == PLAINROOT_UI_WIDGET_RADIO_GROUP ||
      widget->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP ||
      widget->role == PLAINROOT_UI_WIDGET_LIST_BOX) {
    auto selected = std::find_if(widget->children.begin(), widget->children.end(),
        [widget](const plainroot_ui_widget* option) {
          return option->enabled && !option->pending_destroy &&
                 option->presence_visible && option->bounds.width > 0.0F &&
                 option->bounds.height > 0.0F && widget->has_selected_value &&
                 option->radio_value == widget->selected_value;
        });
    if (selected == widget->children.end())
      selected = std::find_if(widget->children.begin(), widget->children.end(),
          [](const plainroot_ui_widget* option) {
            return option->enabled && !option->pending_destroy &&
                   option->presence_visible && option->bounds.width > 0.0F &&
                   option->bounds.height > 0.0F;
          });
    if (selected != widget->children.end()) output.push_back({*selected});
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_RICH_TEXT) {
    bool has_links = false;
    for (size_t index = 0; index < widget->rich_text_runs.size(); ++index) {
      const auto& run = widget->rich_text_runs[index];
      if (run.link_start == index) {
        output.push_back({widget, index});
        has_links = true;
      }
    }
    if (!has_links) output.push_back({widget});
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_TREE) {
    output.push_back({widget});
    return;
  }
  if (focusable(widget)) output.push_back({widget});
  if (widget->role == PLAINROOT_UI_WIDGET_DISCLOSURE && !widget->expanded) {
    if (widget->disclosure_header_action != nullptr)
      collect_focusable(widget->disclosure_header_action, output);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_DROPDOWN) return;
  if (widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
      widget->role == PLAINROOT_UI_WIDGET_TABS) {
    if (widget->active_index < widget->children.size())
      collect_focusable(widget->children[widget->active_index], output);
    return;
  }
  for (auto* child : widget->children) collect_focusable(child, output);
}

void focus_next(plainroot_ui_context* context, bool backwards) {
  if (context->open_menu != nullptr) {
    auto* menu = context->open_menu;
    auto* current = context->focused;
    for (size_t step = 0; step < menu->children.size(); ++step) {
      if (backwards) {
        if (current == nullptr || current->parent != menu)
          current = menu->children.front();
        else {
          const auto found = std::find(menu->children.begin(), menu->children.end(), current);
          current = found == menu->children.begin() ? menu->children.back() : *(found - 1);
        }
      } else {
        if (current == nullptr || current->parent != menu)
          current = menu->children.back();
        else {
          const auto found = std::find(menu->children.begin(), menu->children.end(), current);
          current = found == menu->children.end() - 1 ? menu->children.front() : *(found + 1);
        }
      }
      if (current->role == PLAINROOT_UI_WIDGET_MENU_ITEM && current->enabled) {
        context->focused = current;
        context->has_active_animations = true;
        context->tooltip_refresh_pending = true;
        return;
      }
    }
    plainroot::ui::widgets::menu_close_internal(context, true);
  }
  std::vector<FocusTarget> focusables;
  collect_focusable(context->modal_root == nullptr ? context->root
                                                    : context->modal_root,
                    focusables);
  if (context->modal_root == nullptr)
    collect_focusable(context->snackbar_widget, focusables);
  if (focusables.empty()) {
    context->focused = nullptr;
    context->focused_link_run = static_cast<size_t>(-1);
    return;
  }
  auto* logical_focus = context->focused;
  auto* focused_tree =
      plainroot::ui::widgets::tree_view_root_for_widget_internal(logical_focus);
  if (focused_tree != nullptr && logical_focus != focused_tree)
    logical_focus = focused_tree;
  auto current = std::find_if(focusables.begin(), focusables.end(),
      [logical_focus, context](const FocusTarget& target) {
        return target.widget == logical_focus &&
               target.link_run == context->focused_link_run;
      });
  if (current == focusables.end()) {
    const auto& target = backwards ? focusables.back() : focusables.front();
    context->focused = target.widget;
    context->focused_link_run = target.link_run;
    if (target.link_run != static_cast<size_t>(-1))
      target.widget->active_link_run = target.link_run;
    plainroot::ui::widgets::scroll_area_keep_visible_internal(
        context, context->focused);
    if (target.widget->role == PLAINROOT_UI_WIDGET_TREE)
      plainroot::ui::widgets::tree_view_focus_initial_internal(target.widget);
    return;
  }
  const auto index = static_cast<size_t>(current - focusables.begin());
  const auto next = backwards
                        ? (index + focusables.size() - 1) % focusables.size()
                        : (index + 1) % focusables.size();
  const auto& target = focusables[next];
  context->focused = target.widget;
  context->focused_link_run = target.link_run;
  if (target.link_run != static_cast<size_t>(-1))
    target.widget->active_link_run = target.link_run;
  plainroot::ui::widgets::scroll_area_keep_visible_internal(
      context, context->focused);
  if (focused_tree != nullptr && focused_tree->tree_state != nullptr)
    focused_tree->tree_state->focused_action_id = 0;
  if (target.widget->role == PLAINROOT_UI_WIDGET_TREE)
    plainroot::ui::widgets::tree_view_focus_initial_internal(target.widget);
}

void advance_tab_focus(plainroot_ui_context* context, bool backwards) {
  auto* focused = context->focused;
  if (focused != nullptr && focused->parent != nullptr &&
      focused->parent->role == PLAINROOT_UI_WIDGET_DROPDOWN &&
      context->open_dropdown == focused->parent)
    (void)plainroot_ui_dropdown_set_open_v1(focused->parent, 0);
  if (context->open_menu != nullptr)
    plainroot::ui::widgets::menu_close_internal(context, true);
  context->pointer_modality = false;
  context->tooltip_refresh_pending = true;
  focus_next(context, backwards);
}

bool arrow_key(uint32_t key) {
  return key == PLAINROOT_UI_KEY_LEFT || key == PLAINROOT_UI_KEY_RIGHT ||
         key == PLAINROOT_UI_KEY_UP || key == PLAINROOT_UI_KEY_DOWN;
}

void focus_directional(plainroot_ui_context* context, uint32_t key) {
  std::vector<FocusTarget> focusables;
  collect_focusable(context->modal_root == nullptr ? context->root
                                                    : context->modal_root,
                    focusables);
  if (context->modal_root == nullptr)
    collect_focusable(context->snackbar_widget, focusables);
  focusables.erase(std::remove_if(focusables.begin(), focusables.end(),
      [](const FocusTarget& target) {
        return target.widget == nullptr || target.widget->bounds.width <= 0.0F ||
               target.widget->bounds.height <= 0.0F;
      }), focusables.end());
  if (focusables.empty()) return;

  const float dx = key == PLAINROOT_UI_KEY_LEFT ? -1.0F
      : key == PLAINROOT_UI_KEY_RIGHT ? 1.0F : 0.0F;
  const float dy = key == PLAINROOT_UI_KEY_UP ? -1.0F
      : key == PLAINROOT_UI_KEY_DOWN ? 1.0F : 0.0F;
  const auto center = [](const plainroot_ui_widget* widget) {
    return std::pair<float, float>{
        widget->bounds.x + widget->bounds.width * 0.5F,
        widget->bounds.y + widget->bounds.height * 0.5F};
  };
  const auto current = std::find_if(focusables.begin(), focusables.end(),
      [context](const FocusTarget& target) {
        return target.widget == context->focused &&
               target.link_run == context->focused_link_run;
      });
  if (current == focusables.end()) {
    const auto first = std::min_element(focusables.begin(), focusables.end(),
        [&](const FocusTarget& a, const FocusTarget& b) {
          const auto [ax, ay] = center(a.widget);
          const auto [bx, by] = center(b.widget);
          return ax * dx + ay * dy < bx * dx + by * dy;
        });
    context->focused = first->widget;
    context->focused_link_run = first->link_run;
  } else {
    const auto [source_x, source_y] = center(current->widget);
    const FocusTarget* best = nullptr;
    float best_score = std::numeric_limits<float>::infinity();
    for (const auto& candidate : focusables) {
      if (candidate.widget == current->widget) continue;
      const auto [x, y] = center(candidate.widget);
      const float delta_x = x - source_x;
      const float delta_y = y - source_y;
      const float primary = delta_x * dx + delta_y * dy;
      if (primary <= 0.5F) continue;
      const float cross = std::abs(delta_x * dy - delta_y * dx);
      const float score = primary + cross * 1.5F;
      if (score < best_score) {
        best = &candidate;
        best_score = score;
      }
    }
    if (best == nullptr) {
      // Wrap within the nearest visual row or column when no control lies
      // farther in the requested direction.
      for (const auto& candidate : focusables) {
        if (candidate.widget == current->widget) continue;
        const auto [x, y] = center(candidate.widget);
        const float delta_x = x - source_x;
        const float delta_y = y - source_y;
        const float primary = delta_x * dx + delta_y * dy;
        if (primary >= -0.5F) continue;
        const float cross = std::abs(delta_x * dy - delta_y * dx);
        const float score = cross * 2.0F - primary * 0.01F;
        if (score < best_score) {
          best = &candidate;
          best_score = score;
        }
      }
    }
    if (best == nullptr) return;
    context->focused = best->widget;
    context->focused_link_run = best->link_run;
  }
  if (context->focused_link_run != static_cast<size_t>(-1))
    context->focused->active_link_run = context->focused_link_run;
  plainroot::ui::widgets::scroll_area_keep_visible_internal(
      context, context->focused);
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

size_t cursor_from_x(const plainroot_ui_widget* field, float x,
                     uint32_t* affinity = nullptr) {
  using namespace plainroot::ui::widgets;
  const auto view = text_field_view_internal(field);
  const auto length = text_field_display_offset_internal(field, field->text.size());
  plainroot_render_text_caret_stop_v1 stop{};
  stop.struct_size = sizeof(stop);
  if (!text_layout_caret_from_x_internal(view.layout, length, x - view.origin_x, &stop))
    return 0;
  if (affinity != nullptr) *affinity = stop.affinity;
  return text_field_source_offset_internal(field, stop.utf8_offset);
}

size_t cursor_from_xy(const plainroot_ui_widget* field, float x, float y,
                      uint32_t* affinity = nullptr) {
  if (field->role == PLAINROOT_UI_WIDGET_RICH_TEXT)
    return plainroot::ui::widgets::rich_text_cursor_from_xy_internal(
        field, x, y);
  if (field->role == PLAINROOT_UI_WIDGET_TEXT_AREA)
    return plainroot::ui::widgets::text_area_cursor_from_xy_internal(
        const_cast<plainroot_ui_widget*>(field), x, y, affinity);
  return cursor_from_x(field, x, affinity);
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

void word_bounds(const std::string& text, size_t position, size_t* begin_out,
                 size_t* end_out) {
  if (text.empty()) {
    *begin_out = *end_out = 0;
    return;
  }
  position = std::min(position, text.size());
  if (position == text.size()) position = previous_character(text, position);
  while (position > 0 &&
         (static_cast<unsigned char>(text[position]) & 0xC0u) == 0x80u)
    --position;
  if (position > 0 && !word_character(text, position) &&
      word_character(text, previous_character(text, position)))
    position = previous_character(text, position);

  size_t begin = position;
  size_t end = next_character(text, begin);
  if (word_character(text, begin)) {
    while (begin > 0) {
      const size_t previous = previous_character(text, begin);
      if (!word_character(text, previous)) break;
      begin = previous;
    }
    while (end < text.size() && word_character(text, end))
      end = next_character(text, end);
  }
  *begin_out = begin;
  *end_out = end;
}

void select_word(plainroot_ui_widget* field, size_t position) {
  size_t begin = 0;
  size_t end = 0;
  word_bounds(field->text, position, &begin, &end);
  field->selection_anchor = begin;
  field->cursor = end;
  field->selection_anchor_affinity =
      PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
  field->cursor_affinity = PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING;
  plainroot::ui::widgets::text_area_reset_preferred_x_internal(field);
}

void extend_word_selection(plainroot_ui_widget* field, float x, float y,
                           size_t original_start, size_t original_end) {
  size_t hovered_start = 0;
  size_t hovered_end = 0;
  word_bounds(field->text, cursor_from_xy(field, x, y), &hovered_start,
              &hovered_end);
  if (hovered_start >= original_end) {
    field->selection_anchor = original_start;
    field->cursor = hovered_end;
  } else if (hovered_end <= original_start) {
    field->selection_anchor = original_end;
    field->cursor = hovered_start;
  } else {
    field->selection_anchor = original_start;
    field->cursor = original_end;
  }
  field->selection_anchor_affinity =
      field->selection_anchor <= field->cursor
          ? PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING
          : PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING;
  field->cursor_affinity =
      field->cursor >= field->selection_anchor
          ? PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING
          : PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
  plainroot::ui::widgets::text_area_reset_preferred_x_internal(field);
}

plainroot_ui_result_v1 update_field(plainroot_ui_widget* field,
                                    std::string next_text,
                                    size_t next_cursor) {
  const auto result = field->role == PLAINROOT_UI_WIDGET_TEXT_AREA
      ? plainroot::ui::widgets::set_text_area_internal(
            field, std::move(next_text))
      : plainroot::ui::widgets::set_widget_text_internal(field, next_text);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  field->cursor = field->selection_anchor = next_cursor;
  if (field->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
    field->cursor_affinity = PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING;
    field->selection_anchor_affinity = field->cursor_affinity;
    plainroot::ui::widgets::text_area_reset_preferred_x_internal(field);
    plainroot::ui::widgets::ensure_text_area_cursor_visible_internal(field);
  }
  plainroot::ui::widgets::notify_value_changed_internal(field);
  return PLAINROOT_UI_RESULT_OK;
}

void activate(plainroot_ui_widget* widget, bool secondary = false) {
  if (widget == nullptr) return;
  if (widget->role == PLAINROOT_UI_WIDGET_MENU_ITEM) {
    if (!widget->enabled) return;
    auto* context = widget->owner;
    if (widget->menu_submenu != nullptr) {
      if (context->open_menu == widget->menu_submenu) {
        // Activating the parent row while its submenu is open acts as a
        // pointer-accessible Back action, especially when compact layouts stack
        // submenu panels instead of cascading them horizontally.
        plainroot::ui::widgets::menu_close_deepest_internal(context);
        return;
      }
      plainroot::ui::widgets::menu_open_submenu_internal(context, widget);
      return;
    }
    if (widget->menu_item_radio)
      plainroot::ui::widgets::set_menu_radio_selection_internal(widget, true);
    if (widget->menu_item_check) {
      widget->checked = !widget->checked;
      plainroot::ui::widgets::queue_accessibility_change_internal(
          context, widget->accessibility_id, PLAINROOT_UI_ACCESSIBILITY_CHANGE_STATE);
    }
    auto callback = widget->callback;
    void* user_data = widget->callback_data;
    plainroot::ui::widgets::menu_close_internal(context, true);
    if (callback != nullptr) callback(user_data, widget);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_DROPDOWN) {
    (void)plainroot_ui_dropdown_set_open_v1(widget,
                                          widget->dropdown_open ? 0u : 1u);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_RICH_TEXT) {
    (void)plainroot::ui::widgets::rich_text_activate_link_internal(
        widget, widget->active_link_run);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_LINK) {
    if (widget->link_activated != nullptr)
      widget->link_activated(widget->callback_data, widget->link_uri.data(),
                             static_cast<uint32_t>(widget->link_uri.size()));
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_DISCLOSURE) {
    (void)plainroot_ui_disclosure_set_expanded_v1(widget,
                                               widget->expanded ? 0u : 1u);
    return;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_CHECKBOX ||
      widget->role == PLAINROOT_UI_WIDGET_SWITCH) {
    widget->checked = !widget->checked;
    plainroot::ui::widgets::mark_dirty(widget->owner);
    plainroot::ui::widgets::notify_value_changed_internal(widget);
  } else if ((widget->role == PLAINROOT_UI_WIDGET_RADIO_BUTTON ||
              widget->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION ||
              widget->role == PLAINROOT_UI_WIDGET_LIST_BOX_OPTION) &&
             widget->parent != nullptr) {
    if (widget->parent->role == PLAINROOT_UI_WIDGET_DROPDOWN) {
      plainroot::ui::widgets::dropdown_select_option_internal(widget);
      return;
    }
    auto* group = widget->parent;
    if (group->navigation_drawer || !group->has_selected_value ||
        group->selected_value != widget->radio_value) {
      group->selected_value = widget->radio_value;
      group->has_selected_value = true;
      plainroot::ui::widgets::mark_dirty(group->owner);
      plainroot::ui::widgets::notify_value_changed_internal(group);
    }
  } else if (widget->role == PLAINROOT_UI_WIDGET_CHIP) {
    if (!widget->enabled) return;
    if (widget->chip_type == PLAINROOT_UI_CHIP_FILTER)
      (void)plainroot_ui_chip_set_selected_v1(widget, widget->checked ? 0U : 1U);
    if (widget->callback != nullptr)
      widget->callback(widget->callback_data, widget);
  } else if (widget->role == PLAINROOT_UI_WIDGET_BUTTON ||
             widget->role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON) {
    if (widget->toggle_icon_button) {
      (void)plainroot_ui_icon_button_set_checked_v1(
          widget, widget->checked ? 0u : 1u);
      return;
    }
    auto* context = widget->owner;
    auto* snackbar = widget->parent != nullptr &&
                             widget->parent->role == PLAINROOT_UI_WIDGET_SNACKBAR
                         ? widget->parent
                         : nullptr;
    auto callback = secondary ? widget->secondary_callback : widget->callback;
    if (callback != nullptr) callback(widget->callback_data, widget);
    if (snackbar != nullptr)
      (void)plainroot_ui_context_dismiss_snackbar_v1(context, snackbar);
  }
}

void adjust_range(plainroot_ui_widget* widget, double direction) {
  if (widget == nullptr ||
      (widget->role != PLAINROOT_UI_WIDGET_SLIDER &&
       widget->role != PLAINROOT_UI_WIDGET_NUMBER_STEPPER))
    return;
  const double step = widget->range_step > 0.0
                          ? widget->range_step
                          : (widget->range_maximum - widget->range_minimum) / 100.0;
  const double value = std::clamp(widget->range_value + direction * step,
                                  widget->range_minimum,
                                  widget->range_maximum);
  if (widget->role == PLAINROOT_UI_WIDGET_SLIDER)
    (void)plainroot_ui_slider_set_value_v1(widget, value);
  else
    (void)plainroot_ui_number_stepper_set_value_v1(widget, value);
}

void set_slider_from_pointer(plainroot_ui_widget* widget, float x) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_SLIDER) return;
  const double ratio = std::clamp(
      (static_cast<double>(x) - widget->bounds.x - 7.0) /
          std::max(1.0, static_cast<double>(widget->bounds.width) - 14.0),
      0.0, 1.0);
  (void)plainroot_ui_slider_set_value_v1(
      widget, widget->range_minimum + ratio *
              (widget->range_maximum - widget->range_minimum));
}

void move_radio(plainroot_ui_context* context, bool backwards) {
  auto* focused = context->focused;
  if (focused == nullptr ||
      (focused->role != PLAINROOT_UI_WIDGET_RADIO_BUTTON &&
       focused->role != PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION &&
       focused->role != PLAINROOT_UI_WIDGET_LIST_BOX_OPTION) ||
      focused->parent == nullptr)
    return;
  const auto& options = focused->parent->children;
  const auto current = std::find(options.begin(), options.end(), focused);
  if (current == options.end() || options.empty()) return;
  const size_t index = static_cast<size_t>(current - options.begin());
  for (size_t step = 1; step <= options.size(); ++step) {
    auto* next = options[backwards ? (index + options.size() - step) % options.size()
                                   : (index + step) % options.size()];
    if (!next->enabled || next->pending_destroy) continue;
    context->focused = next;
    plainroot::ui::widgets::scroll_area_keep_visible_internal(context, next);
    // Navigation uses explicit activation, so browsing a modal drawer does not
    // select a destination or close the drawer on the first arrow press.
    if (!focused->parent->navigation_drawer) activate(next);
    return;
  }
}

void move_group_to_edge(plainroot_ui_context* context, bool last) {
  auto* focused = context->focused;
  if (focused == nullptr || focused->parent == nullptr ||
      (focused->role != PLAINROOT_UI_WIDGET_RADIO_BUTTON &&
       focused->role != PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION &&
       focused->role != PLAINROOT_UI_WIDGET_LIST_BOX_OPTION))
    return;
  const auto& options = focused->parent->children;
  if (last) {
    for (auto option = options.rbegin(); option != options.rend(); ++option) {
      auto* candidate = *option;
      if (!candidate->enabled || candidate->pending_destroy ||
          !candidate->presence_visible || candidate->bounds.width <= 0.0F ||
          candidate->bounds.height <= 0.0F)
        continue;
      context->focused = candidate;
      plainroot::ui::widgets::scroll_area_keep_visible_internal(context, candidate);
      if (!focused->parent->navigation_drawer) activate(candidate);
      break;
    }
  } else {
    for (auto* candidate : options) {
      if (!candidate->enabled || candidate->pending_destroy ||
          !candidate->presence_visible || candidate->bounds.width <= 0.0F ||
          candidate->bounds.height <= 0.0F)
        continue;
      context->focused = candidate;
      plainroot::ui::widgets::scroll_area_keep_visible_internal(context, candidate);
      if (!focused->parent->navigation_drawer) activate(candidate);
      break;
    }
  }
}

bool word_character(unsigned char value) {
  return value >= 0x80U || std::isalnum(value) != 0 || value == '_';
}

size_t previous_word(const std::string& text, size_t position) {
  position = std::min(position, text.size());
  while (position > 0) {
    const size_t previous = previous_character(text, position);
    if (word_character(static_cast<unsigned char>(text[previous]))) break;
    position = previous;
  }
  while (position > 0) {
    const size_t previous = previous_character(text, position);
    if (!word_character(static_cast<unsigned char>(text[previous]))) break;
    position = previous;
  }
  return position;
}

size_t next_word(const std::string& text, size_t position) {
  position = std::min(position, text.size());
  while (position < text.size() &&
         word_character(static_cast<unsigned char>(text[position])))
    position = next_character(text, position);
  while (position < text.size() &&
         !word_character(static_cast<unsigned char>(text[position])))
    position = next_character(text, position);
  return position;
}

bool submits_field(const plainroot_ui_widget* widget, const plainroot_ui_event_v1* event) {
  return widget && widget->enabled && widget->text_submitted &&
      event->key == PLAINROOT_UI_KEY_ENTER && event->modifiers == 0;
}

bool scroll_area_navigation_key(const plainroot_ui_widget* widget, uint32_t key) {
  if (widget == nullptr || widget->role != PLAINROOT_UI_WIDGET_SCROLL_AREA ||
      !widget->scroll_keyboard_navigation)
    return false;
  if (key == PLAINROOT_UI_KEY_HOME || key == PLAINROOT_UI_KEY_END) return true;
  if (key == PLAINROOT_UI_KEY_LEFT || key == PLAINROOT_UI_KEY_RIGHT)
    return !widget->vertical_scroll_only;
  if (key == PLAINROOT_UI_KEY_UP || key == PLAINROOT_UI_KEY_DOWN)
    return !widget->horizontal_scroll_only;
  return false;
}

void scroll_area_navigate(plainroot_ui_widget* widget, uint32_t key) {
  using namespace plainroot::ui::widgets;
  const float step = spacing_token_internal(widget->owner, PLAINROOT_UI_SPACE_6);
  const bool rtl = text_direction_internal(widget) == PLAINROOT_UI_TEXT_RTL;
  switch (key) {
    case PLAINROOT_UI_KEY_LEFT:
      scroll_area_by_internal(widget, rtl ? step : -step, 0.0F);
      break;
    case PLAINROOT_UI_KEY_RIGHT:
      scroll_area_by_internal(widget, rtl ? -step : step, 0.0F);
      break;
    case PLAINROOT_UI_KEY_UP:
    case PLAINROOT_UI_KEY_DOWN:
      scroll_area_by_internal(widget, 0.0F, key == PLAINROOT_UI_KEY_UP ? -step : step);
      break;
    case PLAINROOT_UI_KEY_HOME:
    case PLAINROOT_UI_KEY_END: {
      const bool end = key == PLAINROOT_UI_KEY_END;
      const bool horizontal = widget->content_bounds.height <= widget->viewport_bounds.height;
      const float x = end ? widget->content_bounds.width : -widget->scroll_x;
      const float y = end ? widget->content_bounds.height : -widget->scroll_y;
      scroll_area_by_internal(widget, horizontal ? x : 0.0F, horizontal ? 0.0F : y);
      break;
    }
  }
}

bool key_consumed_by_ui(const plainroot_ui_context* context,
                        const plainroot_ui_event_v1* event) {
  if (context == nullptr || event == nullptr)
    return false;
  if (event->type == PLAINROOT_UI_EVENT_KEY_UP)
    return context->keyboard_pressed != nullptr &&
           context->keyboard_pressed_key == event->key;
  if (event->type != PLAINROOT_UI_EVENT_KEY_DOWN) return false;
  const auto key = event->key;
  const auto* focused = context->focused;
  if (submits_field(focused, event) || scroll_area_navigation_key(focused, key))
    return true;
  if (focused != nullptr && focused->navigation_drawer_item &&
      (key == PLAINROOT_UI_KEY_HOME || key == PLAINROOT_UI_KEY_END))
    return true;
  if (focused != nullptr &&
      plainroot::ui::widgets::tree_view_root_for_widget_internal(focused) !=
          nullptr &&
      (key == PLAINROOT_UI_KEY_F2 || key == PLAINROOT_UI_KEY_ESCAPE ||
       key == PLAINROOT_UI_KEY_LEFT || key == PLAINROOT_UI_KEY_RIGHT ||
       key == PLAINROOT_UI_KEY_UP || key == PLAINROOT_UI_KEY_DOWN ||
       key == PLAINROOT_UI_KEY_HOME || key == PLAINROOT_UI_KEY_END ||
       key == PLAINROOT_UI_KEY_ENTER || key == PLAINROOT_UI_KEY_SPACE))
    return true;
  if (key == PLAINROOT_UI_KEY_TAB) return true;
  if (plainroot::ui::widgets::date_time_picker_consumes_key_internal(focused, key))
    return true;
  if (focused != nullptr && focused->role == PLAINROOT_UI_WIDGET_DROPDOWN &&
      (key == PLAINROOT_UI_KEY_UP || key == PLAINROOT_UI_KEY_DOWN))
    return !focused->children.empty();
  if (focused != nullptr && context->open_dropdown != nullptr &&
      focused->parent == context->open_dropdown &&
      (key == PLAINROOT_UI_KEY_HOME || key == PLAINROOT_UI_KEY_END))
    return true;
  if (context->open_dropdown != nullptr &&
      (key == PLAINROOT_UI_KEY_ESCAPE || key == PLAINROOT_UI_KEY_ENTER ||
       key == PLAINROOT_UI_KEY_SPACE || key == PLAINROOT_UI_KEY_UP ||
       key == PLAINROOT_UI_KEY_DOWN || key == PLAINROOT_UI_KEY_LEFT ||
       key == PLAINROOT_UI_KEY_RIGHT))
    return true;
  if (context->open_menu != nullptr &&
      (key == PLAINROOT_UI_KEY_ESCAPE || key == PLAINROOT_UI_KEY_ENTER ||
       key == PLAINROOT_UI_KEY_SPACE || key == PLAINROOT_UI_KEY_UP ||
       key == PLAINROOT_UI_KEY_DOWN || key == PLAINROOT_UI_KEY_HOME ||
       key == PLAINROOT_UI_KEY_END))
    return true;
  if (context->snackbar_widget != nullptr && key == PLAINROOT_UI_KEY_ESCAPE)
    return true;
  if (focused != nullptr && focused->role == PLAINROOT_UI_WIDGET_TABS &&
      (key == PLAINROOT_UI_KEY_LEFT || key == PLAINROOT_UI_KEY_RIGHT))
    return true;
  if (focused != nullptr && focused->role == PLAINROOT_UI_WIDGET_TABLE &&
      focused->table_sort_changed != nullptr &&
      (key == PLAINROOT_UI_KEY_LEFT || key == PLAINROOT_UI_KEY_RIGHT ||
       key == PLAINROOT_UI_KEY_ENTER || key == PLAINROOT_UI_KEY_SPACE))
    return true;
  if (input_chip_removal_key(focused, key)) return true;
  if (focused != nullptr && focused->role == PLAINROOT_UI_WIDGET_RICH_TEXT &&
      (key == PLAINROOT_UI_KEY_ENTER || key == PLAINROOT_UI_KEY_SPACE ||
       key == PLAINROOT_UI_KEY_LEFT || key == PLAINROOT_UI_KEY_RIGHT ||
       key == PLAINROOT_UI_KEY_UP || key == PLAINROOT_UI_KEY_DOWN ||
       key == PLAINROOT_UI_KEY_HOME || key == PLAINROOT_UI_KEY_END ||
       key == PLAINROOT_UI_KEY_SELECT_ALL))
    return true;
  if (key == PLAINROOT_UI_KEY_ESCAPE)
    return context->tooltip_visible != nullptr ||
           (context->modal_root != nullptr &&
            context->modal_options.dismiss_on_escape != 0);
  if (focused != nullptr && focused->role == PLAINROOT_UI_WIDGET_CONTAINER &&
      (focused->input_callback != nullptr ||
       focused->text_input_callback != nullptr))
    return false;
  if ((key == PLAINROOT_UI_KEY_PAGE_UP || key == PLAINROOT_UI_KEY_PAGE_DOWN) &&
      focused != nullptr)
    return true;
  if (focused != nullptr && focused->role == PLAINROOT_UI_WIDGET_SPLIT_PANE) {
    const bool horizontal = focused->axis == PLAINROOT_UI_AXIS_HORIZONTAL;
    return horizontal ? key == PLAINROOT_UI_KEY_LEFT || key == PLAINROOT_UI_KEY_RIGHT
                      : key == PLAINROOT_UI_KEY_UP || key == PLAINROOT_UI_KEY_DOWN;
  }
  if (focused != nullptr && focused->role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON &&
      key == PLAINROOT_UI_KEY_DOWN)
    return true;
  if (focused != nullptr && focused->role != PLAINROOT_UI_WIDGET_TEXT_FIELD &&
      focused->role != PLAINROOT_UI_WIDGET_TEXT_AREA &&
      focused->role != PLAINROOT_UI_WIDGET_LINK &&
      (key == PLAINROOT_UI_KEY_ENTER || key == PLAINROOT_UI_KEY_SPACE))
    return true;
  if (focused != nullptr && focused->role == PLAINROOT_UI_WIDGET_LINK &&
      key == PLAINROOT_UI_KEY_ENTER)
    return true;
  if (focused != nullptr && focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA &&
      (key == PLAINROOT_UI_KEY_UP || key == PLAINROOT_UI_KEY_DOWN))
    return true;
  if (focused != nullptr &&
      (focused->role == PLAINROOT_UI_WIDGET_RADIO_BUTTON ||
       focused->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION ||
       focused->role == PLAINROOT_UI_WIDGET_LIST_BOX_OPTION) &&
      (key == PLAINROOT_UI_KEY_UP || key == PLAINROOT_UI_KEY_DOWN ||
       key == PLAINROOT_UI_KEY_LEFT || key == PLAINROOT_UI_KEY_RIGHT ||
       key == PLAINROOT_UI_KEY_HOME || key == PLAINROOT_UI_KEY_END))
    return true;
  if (focused != nullptr &&
      (focused->role == PLAINROOT_UI_WIDGET_SLIDER ||
       focused->role == PLAINROOT_UI_WIDGET_NUMBER_STEPPER) &&
      (key == PLAINROOT_UI_KEY_UP || key == PLAINROOT_UI_KEY_DOWN ||
       key == PLAINROOT_UI_KEY_LEFT || key == PLAINROOT_UI_KEY_RIGHT))
    return true;
  if (focused != nullptr &&
      (focused->role == PLAINROOT_UI_WIDGET_TEXT_FIELD ||
       focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA)) {
    const bool alt_or_super =
        (event->modifiers & (PLAINROOT_UI_MODIFIER_ALT |
                             PLAINROOT_UI_MODIFIER_SUPER)) != 0;
    if (key == PLAINROOT_UI_KEY_PASTE || key == PLAINROOT_UI_KEY_COPY ||
        key == PLAINROOT_UI_KEY_CUT || key == PLAINROOT_UI_KEY_BACKSPACE ||
        key == PLAINROOT_UI_KEY_DELETE || key == PLAINROOT_UI_KEY_LEFT ||
        key == PLAINROOT_UI_KEY_RIGHT || key == PLAINROOT_UI_KEY_HOME ||
        key == PLAINROOT_UI_KEY_END || key == PLAINROOT_UI_KEY_SELECT_ALL)
      return true;
    if (key == PLAINROOT_UI_KEY_SPACE && !alt_or_super &&
        (event->modifiers & PLAINROOT_UI_MODIFIER_CONTROL) == 0)
      return true;
    if (key == PLAINROOT_UI_KEY_ENTER &&
        focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA && !alt_or_super &&
        (event->modifiers & PLAINROOT_UI_MODIFIER_CONTROL) == 0)
      return true;
  }
  return false;
}

}  // namespace

namespace plainroot::ui::widgets {

void cancel_rubber_band_internal(plainroot_ui_context* context) {
  const auto cancelled = context->rubber_band;
  context->rubber_band = {};
  if (!cancelled.active) return;
  mark_dirty(context);
  if (cancelled.area->rubber_band_update && !cancelled.area->pending_destroy)
    cancelled.area->rubber_band_update(cancelled.area->rubber_band_data, cancelled.area,
        PLAINROOT_UI_RUBBER_BAND_CANCEL, nullptr, cancelled.modifiers);
}

bool cancel_hidden_rubber_band_internal(plainroot_ui_context* context) {
  const auto* area = context->rubber_band.area;
  if (area == nullptr) return false;
  const auto* root = context->modal_root ? context->modal_root : context->root;
  if (widget_in_active_branch(area, root) ||
      (context->modal_root == nullptr &&
       widget_in_active_branch(area, context->snackbar_widget)))
    return false;
  context_operation_scope operation(context);
  cancel_rubber_band_internal(context);
  return true;
}

bool accessible_focusable(const plainroot_ui_widget *widget) {
  if (focusable(widget)) return true;
  return widget && widget->role == PLAINROOT_UI_WIDGET_RICH_TEXT &&
      std::any_of(widget->rich_text_runs.begin(), widget->rich_text_runs.end(),
                  [](const auto &run) { return run.activated && !run.link_uri.empty(); });
}

void responsive_branch_changed_internal(plainroot_ui_context* context,
                                        plainroot_ui_widget* view,
                                        plainroot_ui_widget* old_branch,
                                        plainroot_ui_widget* new_branch) {
  if (context == nullptr || view == nullptr || old_branch == new_branch)
    return;

  const auto in_branch = [](const plainroot_ui_widget* branch,
                            const plainroot_ui_widget* candidate,
                            const auto& self) -> bool {
    if (branch == nullptr || candidate == nullptr) return false;
    if (branch == candidate) return true;
    for (const auto* child : branch->children)
      if (self(child, candidate, self)) return true;
    return false;
  };

  bool closing_menu = false;
  plainroot_ui_widget* menu_anchor = nullptr;
  if (old_branch != nullptr && context->open_menu != nullptr) {
    for (auto* menu = context->open_menu; menu != nullptr;
         menu = menu->menu_parent) {
      if (in_branch(old_branch, menu, in_branch) ||
          in_branch(old_branch, menu->menu_anchor, in_branch) ||
          in_branch(old_branch, menu->menu_parent_item, in_branch)) {
        closing_menu = true;
        menu_anchor = menu->menu_anchor;
        break;
      }
    }
  }
  if (closing_menu) {
    menu_close_internal(context, false);
    if (in_branch(old_branch, menu_anchor, in_branch))
      context->focused = menu_anchor;
  }

  if (old_branch != nullptr && context->open_dropdown != nullptr &&
      in_branch(old_branch, context->open_dropdown, in_branch))
    (void)plainroot_ui_dropdown_set_open_v1(context->open_dropdown, 0);

  const bool focus_leaves_branch =
      old_branch != nullptr && in_branch(old_branch, context->focused, in_branch);
  if (focus_leaves_branch)
    old_branch->responsive_saved_focus = context->focused;

  const auto clear_if_in_branch = [&](plainroot_ui_widget*& candidate) {
    if (old_branch != nullptr && in_branch(old_branch, candidate, in_branch))
      candidate = nullptr;
  };
  clear_if_in_branch(context->hovered);
  clear_if_in_branch(context->tooltip_target);
  clear_if_in_branch(context->tooltip_visible);
  clear_if_in_branch(context->pressed);
  clear_if_in_branch(context->keyboard_pressed);
  clear_if_in_branch(context->scroll_drag_widget);
  clear_if_in_branch(context->last_text_click_widget);
  clear_if_in_branch(context->focus_before_modal);
  clear_if_in_branch(context->focus_before_snackbar);
  clear_if_in_branch(context->menu_focus_before);
  clear_if_in_branch(context->snackbar_widget);

  if (focus_leaves_branch) {
    context->focused = nullptr;
    context->focused_link_run = static_cast<size_t>(-1);
  }
  if (context->keyboard_pressed == nullptr)
    context->keyboard_pressed_key = 0;
  if (context->scroll_drag_widget == nullptr)
    context->scroll_drag_horizontal = false;
  if (context->last_text_click_widget == nullptr) {
    context->text_click_count = 0;
    context->text_selection_dragging = false;
    context->text_drag_mode = 0;
  }
  context->tab_navigation_pending = false;
  context->tab_navigation_held = false;
  context->dropdown_dismissed_on_pointer_down = false;
  context->menu_dismissed_on_pointer_down = false;
  context->tooltip_refresh_pending = true;

  if (focus_leaves_branch && new_branch != nullptr) {
    auto* restored = new_branch->responsive_saved_focus;
    if (!widget_in_active_branch(restored, new_branch)) restored = nullptr;

    if (restored == nullptr) {
      const auto find_first = [&](plainroot_ui_widget* current,
                                  const auto& self) -> plainroot_ui_widget* {
        if (current == nullptr || current->pending_destroy ||
            !current->enabled || !current->presence_visible)
          return nullptr;
        if (current->role == PLAINROOT_UI_WIDGET_RADIO_GROUP ||
            current->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP ||
            current->role == PLAINROOT_UI_WIDGET_LIST_BOX) {
          for (auto* option : current->children) {
            if (option->enabled && option->presence_visible &&
                !option->pending_destroy && focusable(option))
              return option;
          }
          return nullptr;
        }
        if (current->role == PLAINROOT_UI_WIDGET_RICH_TEXT) {
          for (const auto& run : current->rich_text_runs)
            if (run.activated != nullptr && !run.link_uri.empty())
              return current;
        } else if (focusable(current)) {
          return current;
        }
        if (current->role == PLAINROOT_UI_WIDGET_DISCLOSURE &&
            !current->expanded) {
          if (current->disclosure_header_action != nullptr)
            return self(current->disclosure_header_action, self);
          return nullptr;
        }
        if (current->role == PLAINROOT_UI_WIDGET_DROPDOWN) return nullptr;
        if (current->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
            current->role == PLAINROOT_UI_WIDGET_TABS) {
          if (current->active_index < current->children.size())
            return self(current->children[current->active_index], self);
          return nullptr;
        }
        for (auto* child : current->children)
          if (auto* found = self(child, self)) return found;
        return nullptr;
      };
      restored = find_first(new_branch, find_first);
    }
    context->focused = restored;
    context->focused_link_run = static_cast<size_t>(-1);
    if (restored != nullptr) new_branch->responsive_saved_focus = restored;
  }

  if (focus_leaves_branch) {
    queue_accessibility_change_internal(
        context, old_branch->responsive_saved_focus->accessibility_id,
        PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS);
    if (context->focused != nullptr)
      queue_accessibility_change_internal(
          context, context->focused->accessibility_id,
          PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS);
  }
  mark_dirty(context);
}

}  // namespace plainroot::ui::widgets

extern "C" uint32_t plainroot_ui_context_request_context_menu_v1(
    plainroot_ui_context* context, uint32_t keyboard, float x, float y) {
  if (!context || !context->has_layout || context->modal_sheet_dismissing ||
      (!keyboard && (!std::isfinite(x) || !std::isfinite(y))))
    return 0;

  plainroot::ui::widgets::context_operation_scope operation(context);
  accessibility_focus_change_scope focus_changes(context);
  bool dismissed = context->rubber_band.active;
  plainroot::ui::widgets::cancel_rubber_band_internal(context);
  if (context->open_menu) {
    if (keyboard || plainroot::ui::widgets::menu_chain_contains_point_internal(context, x, y))
      return 0;
    const bool allow_request = context->open_menu->menu_click_through;
    plainroot::ui::widgets::menu_close_internal(context, true);
    if (!allow_request) return 1;
    dismissed = true;
  }
  if (context->open_dropdown) return dismissed;
  auto* root = context->modal_root ? context->modal_root : context->root;
  if (!keyboard && context->modal_root && !contains(context->modal_panel_bounds, x, y))
    return dismissed;
  auto* hit = keyboard ? context->focused : hover_test(root, x, y);
  for (auto* widget = hit; widget; widget = widget->parent) {
    if (!widget->enabled || !widget->presence_visible || widget->pending_destroy)
      break;
    if (widget->context_menu_callback) {
      context->pending_clicks.clear();
      if (!keyboard && focusable(hit)) {
        context->focused = hit;
        context->focused_link_run = static_cast<size_t>(-1);
      }
      widget->context_menu_callback(widget->context_menu_data, widget);
      return 1;
    }
    if (widget == root) break;
  }
  return dismissed;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_context_handle_event_v1(
    plainroot_ui_context* context, const plainroot_ui_event_v1* event) {
  if (context == nullptr || event == nullptr ||
      event->struct_size < sizeof(*event) ||
      event->type < PLAINROOT_UI_EVENT_POINTER_DOWN ||
      event->type > PLAINROOT_UI_EVENT_KEY_UP)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  context->last_custom_event_handling = PLAINROOT_UI_EVENT_UNHANDLED;
  plainroot::ui::widgets::context_operation_scope operation(context);
  accessibility_focus_change_scope focus_changes(context);
  text_selection_change_scope selection_changes(context);
  if (event->type == PLAINROOT_UI_EVENT_FOCUS_LOST) {
    plainroot::ui::widgets::cancel_middle_internal(context);
    plainroot::ui::widgets::cancel_rubber_band_internal(context);
    if (has_input_handler(context->focused)) {
      bool ignored = false;
      (void)plainroot::ui::widgets::dispatch_custom_input_internal(
          context, context->focused, event, &ignored);
    }
    if (context->modal_sheet_dragging) {
      context->modal_sheet_dragging = false;
      context->modal_sheet_transition.progress = 1.0F;
      context->modal_sheet_transition.from_progress = 1.0F;
      context->modal_sheet_transition.to_progress = 1.0F;
      context->modal_sheet_transition.status =
          PLAINROOT_UI_TRANSITION_COMPLETED;
      context->modal_sheet_animating = false;
      context->modal_sheet_dismissing = false;
    }
    context->tab_navigation_pending = false;
    context->tab_navigation_held = false;
    context->focused = nullptr;
    context->focused_link_run = static_cast<size_t>(-1);
    context->pressed = nullptr;
    context->pressed_link_run = static_cast<size_t>(-1);
    context->keyboard_pressed = nullptr;
    context->keyboard_pressed_key = 0;
    context->text_selection_dragging = false;
    context->text_drag_mode = 0;
    context->text_click_count = 0;
    context->last_text_click_widget = nullptr;
    context->scroll_drag_widget = nullptr;
    context->scroll_drag_horizontal = false;
    context->hovered = nullptr;
    for (const auto& owned : context->widgets) {
      if (owned->role != PLAINROOT_UI_WIDGET_TREE ||
          owned->tree_state == nullptr)
        continue;
      owned->tree_state->hovered_id = 0;
      owned->tree_state->pointer_press_id = 0;
      owned->tree_state->pointer_press_kind = 0;
      owned->tree_state->f2_down = false;
      owned->tree_state->activation_key_down = 0;
      owned->tree_state->focused_action_id = 0;
    }
    context->dropdown_dismissed_on_pointer_down = false;
    context->menu_dismissed_on_pointer_down = false;
    if (context->open_dropdown != nullptr)
      (void)plainroot_ui_dropdown_set_open_v1(context->open_dropdown, 0);
    plainroot::ui::widgets::menu_close_internal(context, false);
    context->tooltip_target = nullptr;
    context->tooltip_visible = nullptr;
    context->tooltip_refresh_pending = false;
    context->has_active_animations = true;
    plainroot::ui::widgets::mark_dirty(context);
    return PLAINROOT_UI_RESULT_OK;
  }
  if (context->root == nullptr || !context->has_layout)
    return PLAINROOT_UI_RESULT_INSUFFICIENT_SPACE;
  if (context->modal_sheet_dismissing)
    return PLAINROOT_UI_RESULT_OK;

  if (event->type == PLAINROOT_UI_EVENT_POINTER_DOWN ||
      event->type == PLAINROOT_UI_EVENT_POINTER_UP ||
      event->type == PLAINROOT_UI_EVENT_POINTER_MOVE) {
    if (!std::isfinite(event->x) || !std::isfinite(event->y))
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    if (drag_rubber_band(context, *event)) {
      context->last_custom_event_handling = PLAINROOT_UI_EVENT_HANDLED;
      return PLAINROOT_UI_RESULT_OK;
    }
    if (plainroot::ui::widgets::popup_scroll_pointer_internal(context, *event)) {
      context->last_custom_event_handling = PLAINROOT_UI_EVENT_HANDLED;
      return PLAINROOT_UI_RESULT_OK;
    }
    auto* root = context->modal_root == nullptr ? context->root
                                                : context->modal_root;
    update_hover(context, event->x, event->y);
    auto* tree_hit = context->open_menu == nullptr && context->open_dropdown == nullptr
        ? context->hovered : nullptr;
    plainroot_ui_widget* tree_custom_target = nullptr;
    bool handled = false;
    (void)plainroot::ui::widgets::tree_view_handle_pointer_internal(
        context, event, tree_hit, &tree_custom_target, &handled);
    if (handled) return PLAINROOT_UI_RESULT_OK;
    auto* popup_option = context->open_dropdown == nullptr
        ? nullptr
        : plainroot::ui::widgets::dropdown_hit_option_internal(
              root, event->x, event->y);
    const bool captured_custom_input =
        (event->type == PLAINROOT_UI_EVENT_POINTER_MOVE ||
         event->type == PLAINROOT_UI_EVENT_POINTER_UP) &&
        has_input_handler(context->pressed);
    // Dropdown options are rendered as a popup over the ordinary widget tree.
    // Give those rows hit-test priority over custom controls underneath them,
    // such as an interactive graph. Preserve pointer capture for an already
    // pressed custom control during move/up events.
    auto* target = captured_custom_input
        ? context->pressed
        : popup_option != nullptr ? popup_option
        : tree_custom_target != nullptr ? tree_custom_target
                                  : hit_test(root, event->x, event->y);
    if (has_input_handler(target)) {
      bool custom_handled = false;
      const auto result = plainroot::ui::widgets::
          dispatch_custom_input_internal(context, target, event,
                                         &custom_handled);
      if (result != PLAINROOT_UI_RESULT_OK) return result;
      if (event->type == PLAINROOT_UI_EVENT_POINTER_DOWN && custom_handled) {
        context->focused = target;
        context->focused_link_run = static_cast<size_t>(-1);
        context->pressed = target;
        context->pressed_link_run = static_cast<size_t>(-1);
        context->pointer_modality = true;
        if (context->last_custom_event_handling !=
            PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT_NO_REDRAW)
          plainroot::ui::widgets::mark_dirty(context);
        return PLAINROOT_UI_RESULT_OK;
      }
      if (custom_handled && event->type == PLAINROOT_UI_EVENT_POINTER_UP &&
          context->pressed == target) {
        context->pressed = nullptr;
        context->pressed_link_run = static_cast<size_t>(-1);
      }
      if (custom_handled) return PLAINROOT_UI_RESULT_OK;
    }
  }

  try {
    if (event->type == PLAINROOT_UI_EVENT_KEY_UP) {
      plainroot_ui_widget* pressed_field = nullptr;
      if (event->key == PLAINROOT_UI_KEY_ENTER &&
          context->keyboard_pressed_key == event->key && context->keyboard_pressed &&
          context->keyboard_pressed->text_submitted) {
        pressed_field = context->keyboard_pressed;
        context->keyboard_pressed = nullptr;
        context->keyboard_pressed_key = 0;
      }
      if (has_input_handler(context->focused)) {
        bool custom_handled = false;
        const auto result = plainroot::ui::widgets::
            dispatch_custom_input_internal(context, context->focused, event,
                                           &custom_handled);
        if (result != PLAINROOT_UI_RESULT_OK) return result;
        if (custom_handled) {
          if (event->key == PLAINROOT_UI_KEY_TAB) {
            context->tab_navigation_pending = false;
            context->tab_navigation_held = false;
          }
          return PLAINROOT_UI_RESULT_OK;
        }
      }
      if (event->key == PLAINROOT_UI_KEY_TAB) {
        const auto elapsed = std::chrono::steady_clock::now() -
                             context->tab_navigation_started_at;
        if (context->tab_navigation_pending &&
            !context->tab_navigation_held &&
            elapsed < kTabHoldNavigationDelay)
          advance_tab_focus(context, context->tab_navigation_backwards);
        context->tab_navigation_pending = false;
        context->tab_navigation_held = false;
        return PLAINROOT_UI_RESULT_OK;
      }
      if (plainroot::ui::widgets::tree_view_handle_key_internal(context, event))
        return PLAINROOT_UI_RESULT_OK;
      if (pressed_field) {
        if (context->focused == pressed_field && !context->open_menu && !context->open_dropdown &&
            submits_field(pressed_field, event))
          pressed_field->text_submitted(pressed_field->text_submit_data, pressed_field);
        return PLAINROOT_UI_RESULT_OK;
      }
      auto* keyboard_pressed = context->keyboard_pressed;
      if (keyboard_pressed == nullptr ||
          context->keyboard_pressed_key != event->key)
        return PLAINROOT_UI_RESULT_OK;
      const bool activate_space =
          event->key == PLAINROOT_UI_KEY_SPACE &&
          context->focused == keyboard_pressed && keyboard_pressed->enabled;
      context->keyboard_pressed = nullptr;
      context->keyboard_pressed_key = 0;
      context->has_active_animations = true;
      plainroot::ui::widgets::mark_dirty(context);
      if (activate_space) activate(keyboard_pressed);
      return PLAINROOT_UI_RESULT_OK;
    }
    switch (event->type) {
      case PLAINROOT_UI_EVENT_POINTER_DOWN: {
        plainroot::ui::widgets::cancel_rubber_band_internal(context);
        if (!std::isfinite(event->x) || !std::isfinite(event->y))
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
        update_hover(context, event->x, event->y);
        if (auto* option = modal_dropdown_option_at(context, event->x,
                                                   event->y)) {
          context->focused = option;
          context->focused_link_run = static_cast<size_t>(-1);
          context->pressed = option;
          context->pressed_link_run = static_cast<size_t>(-1);
          context->menu_dismissed_on_pointer_down = false;
          context->dropdown_dismissed_on_pointer_down = false;
          context->scroll_drag_widget = nullptr;
          context->scroll_drag_horizontal = false;
          context->text_selection_dragging = false;
          context->has_active_animations = true;
          plainroot::ui::widgets::mark_dirty(context);
          return PLAINROOT_UI_RESULT_OK;
        }
        if (context->modal_sheet_drag_enabled &&
            !context->modal_sheet_dragging &&
            context->modal_root != nullptr &&
            contains(context->modal_sheet_handle_bounds, event->x, event->y)) {
          context->modal_sheet_dragging = true;
          context->modal_sheet_drag_start_x = event->x;
          context->modal_sheet_drag_start_y = event->y;
          (void)plainroot_ui_transition_cancel_v1(
              &context->modal_sheet_transition);
          context->modal_sheet_transition.progress = 1.0F;
          context->modal_sheet_transition.from_progress = 1.0F;
          context->modal_sheet_transition.to_progress = 1.0F;
          context->modal_sheet_animating = false;
          context->modal_sheet_dismissing = false;
          context->pressed = nullptr;
          return PLAINROOT_UI_RESULT_OK;
        }
        if (context->modal_root != nullptr &&
            !contains(context->modal_panel_bounds, event->x, event->y)) {
          context->focused = nullptr;
          context->pressed = nullptr;
          if (context->modal_options.dismiss_on_backdrop != 0)
            return plainroot::ui::widgets::dismiss_modal(
                context, PLAINROOT_UI_MODAL_DISMISS_BACKDROP);
          return PLAINROOT_UI_RESULT_OK;
        }
        if (context->open_menu != nullptr &&
            !plainroot::ui::widgets::menu_chain_contains_point_internal(
                context, event->x, event->y)) {
          const bool allow_gesture = context->open_menu->menu_click_through;
          context->pressed = nullptr;
          plainroot::ui::widgets::menu_close_internal(context, true);
          auto *root = context->modal_root ? context->modal_root : context->root;
          auto *next = allow_gesture ? hit_test(root, event->x, event->y) : nullptr;
          if (!next || !next->enabled || !(next->pointer_clicked || next->pointer_double_clicked || next->pointer_click_v2)) {
            context->menu_dismissed_on_pointer_down = true;
            return PLAINROOT_UI_RESULT_OK;
          }
        }
        if (context->open_menu != nullptr &&
            plainroot::ui::widgets::menu_chain_contains_point_internal(
                context, event->x, event->y) &&
            plainroot::ui::widgets::menu_hit_item_any_internal(
                context, event->x, event->y) == nullptr) {
          context->pressed = nullptr;
          return PLAINROOT_UI_RESULT_OK;
        }
        context->menu_dismissed_on_pointer_down = false;
        if (context->open_dropdown != nullptr &&
            !plainroot::ui::widgets::dropdown_contains_point_internal(
                context->open_dropdown, event->x, event->y)) {
          context->dropdown_dismissed_on_pointer_down = true;
          context->pressed = nullptr;
          return PLAINROOT_UI_RESULT_OK;
        }
        context->dropdown_dismissed_on_pointer_down = false;
        auto* hit = context->modal_root == nullptr ? context->root
                                                   : context->modal_root;
        auto* menu_hit = plainroot::ui::widgets::menu_hit_item_any_internal(
            context, event->x, event->y);
        auto* option_hit = menu_hit == nullptr
            ? plainroot::ui::widgets::dropdown_hit_option_internal(
                  hit, event->x, event->y)
            : nullptr;
        if (menu_hit != nullptr) hit = menu_hit;
        else if (option_hit != nullptr) hit = option_hit;
        else if (plainroot::ui::widgets::snackbar_contains_point_internal(
                     context, event->x, event->y))
          hit = hit_test(context->snackbar_widget, event->x, event->y);
        else hit = hit_test(hit, event->x, event->y);
        const auto local_event = plainroot::ui::widgets::local_pointer_event_internal(hit, *event);
        if (hit == nullptr || hit->role != PLAINROOT_UI_WIDGET_SCROLL_AREA) {
          context->focused = hit;
          context->focused_link_run = static_cast<size_t>(-1);
          if (hit != nullptr && hit->role == PLAINROOT_UI_WIDGET_RICH_TEXT) {
            const auto link =
                plainroot::ui::widgets::rich_text_link_at_internal(
                    hit, local_event.x, local_event.y);
            if (link != static_cast<size_t>(-1)) {
              context->focused_link_run = link;
              hit->active_link_run = link;
            }
          }
        }
        if (hit != nullptr && hit->role == PLAINROOT_UI_WIDGET_SCROLL_AREA) {
          const bool rtl =
              plainroot::ui::widgets::text_direction_internal(hit) ==
              PLAINROOT_UI_TEXT_RTL;
          const float horizontal_thumb_width =
              plainroot::ui::widgets::scroll_area_thumb_width_internal(hit);
          if (horizontal_thumb_width > 0.0F &&
              local_event.y >= hit->viewport_bounds.y +
                              hit->viewport_bounds.height &&
              local_event.x >= hit->viewport_bounds.x &&
              local_event.x < hit->viewport_bounds.x +
                             hit->viewport_bounds.width) {
            const float thumb_left =
                plainroot::ui::widgets::scroll_area_thumb_left_internal(hit);
            context->scroll_drag_widget = hit;
            context->scroll_drag_horizontal = true;
            context->scroll_drag_grab_offset =
                local_event.x >= thumb_left &&
                        local_event.x <= thumb_left + horizontal_thumb_width
                    ? local_event.x - thumb_left : horizontal_thumb_width * 0.5F;
            plainroot::ui::widgets::scroll_area_set_from_pointer_internal(
                context, local_event.x, local_event.y);
          } else if ((rtl ? local_event.x < hit->viewport_bounds.x
                          : local_event.x >= hit->viewport_bounds.x +
                                hit->viewport_bounds.width) &&
              local_event.y < hit->viewport_bounds.y +
                             hit->viewport_bounds.height &&
              plainroot::ui::widgets::scroll_area_thumb_height_internal(hit) >
                  0.0F) {
            const float thumb_top =
                plainroot::ui::widgets::scroll_area_thumb_top_internal(hit);
            const float thumb_height =
                plainroot::ui::widgets::scroll_area_thumb_height_internal(hit);
            context->scroll_drag_widget = hit;
            context->scroll_drag_horizontal = false;
            context->scroll_drag_grab_offset =
                local_event.y >= thumb_top && local_event.y <= thumb_top + thumb_height
                    ? local_event.y - thumb_top
                    : thumb_height * 0.5F;
            plainroot::ui::widgets::scroll_area_set_from_pointer_internal(
                context, local_event.x, local_event.y);
          }
        }
        if (hit != nullptr && hit->role == PLAINROOT_UI_WIDGET_TEXT_AREA &&
            (plainroot::ui::widgets::text_direction_internal(hit) ==
                     PLAINROOT_UI_TEXT_RTL
                 ? local_event.x < hit->bounds.x +
                       plainroot::ui::widgets::kTextAreaScrollBarGutter
                 : local_event.x >= hit->bounds.x + hit->bounds.width -
                       plainroot::ui::widgets::kTextAreaScrollBarGutter)) {
          const float thumb_height =
              plainroot::ui::widgets::text_area_thumb_height_internal(hit);
          if (thumb_height > 0.0F) {
            const float thumb_top =
                plainroot::ui::widgets::text_area_thumb_top_internal(hit);
            context->scroll_drag_widget = hit;
            context->scroll_drag_horizontal = false;
            context->scroll_drag_grab_offset =
                local_event.y >= thumb_top && local_event.y <= thumb_top + thumb_height
                    ? local_event.y - thumb_top
                    : thumb_height * 0.5F;
            plainroot::ui::widgets::scroll_area_set_from_pointer_internal(
                context, local_event.x, local_event.y);
          }
        }
        context->pressed =
            hit != nullptr && hit->role == PLAINROOT_UI_WIDGET_CHIP &&
                    hit->chip_type == PLAINROOT_UI_CHIP_INPUT &&
                    !plainroot::ui::widgets::input_chip_remove_hit_internal(
                        hit, local_event.x, local_event.y)
                ? nullptr
                : hit;
        if (context->pressed && context->pressed->pointer_click_v2)
          context->pressed->pointer_press_modifiers = event->modifiers;
        context->pressed_link_run =
            hit != nullptr && hit->role == PLAINROOT_UI_WIDGET_RICH_TEXT
                ? plainroot::ui::widgets::rich_text_link_at_internal(
                      hit, local_event.x, local_event.y)
                : static_cast<size_t>(-1);
        context->has_active_animations = true;
        if (hit != nullptr && hit->role == PLAINROOT_UI_WIDGET_SPLIT_PANE)
          set_split_from_pointer(hit, local_event.x, local_event.y);
        set_slider_from_pointer(hit, local_event.x);
        if (!context->scroll_drag_widget && !context->open_menu && !context->open_dropdown) {
          auto* root = context->modal_root ? context->modal_root : context->root;
          for (auto* area = hit ? hit : hover_test(root, event->x, event->y); area; area = area->parent) {
            if (area->rubber_band_callback || area->rubber_band_update) {
              const auto geometry = rubber_band_geometry(area);
              if (geometry.showing && contains(geometry.visible, event->x, event->y)) {
                context->rubber_band.area = area;
                context->rubber_band.modal_scope = context->modal_root;
                context->rubber_band.start_x = event->x;
                context->rubber_band.start_y = event->y;
                context->rubber_band.modifiers = event->modifiers;
              }
              break;
            }
            if (area == root) break;
          }
        }
        context->text_selection_dragging =
            context->scroll_drag_widget == nullptr &&
            hit != nullptr &&
            (hit->role == PLAINROOT_UI_WIDGET_TEXT_FIELD ||
             hit->role == PLAINROOT_UI_WIDGET_TEXT_AREA ||
             hit->role == PLAINROOT_UI_WIDGET_RICH_TEXT);
        if (context->text_selection_dragging) {
          uint32_t affinity = PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
          hit->cursor = hit->selection_anchor =
              cursor_from_xy(hit, local_event.x, local_event.y, &affinity);
          hit->cursor_affinity = hit->selection_anchor_affinity = affinity;
          plainroot::ui::widgets::text_area_reset_preferred_x_internal(hit);
          const auto now = std::chrono::steady_clock::now();
          const auto elapsed = now - context->last_text_click_time;
          const bool is_consecutive_click =
              context->last_text_click_widget == hit &&
              elapsed <= std::chrono::milliseconds(500) &&
              std::abs(local_event.x - context->last_text_click_x) <= 8.0F &&
              std::abs(local_event.y - context->last_text_click_y) <= 8.0F;
          context->text_click_count = is_consecutive_click
              ? context->text_click_count + 1
              : 1;
          if (context->text_click_count > 3) context->text_click_count = 1;
          context->text_drag_mode = 1;
          if (context->text_click_count == 2) {
            select_word(hit, hit->cursor);
            context->text_drag_mode = 2;
            word_bounds(hit->text, hit->cursor, &context->text_drag_word_start,
                        &context->text_drag_word_end);
          } else if (context->text_click_count == 3) {
            context->text_drag_mode = 3;
            if (hit->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
              context->text_drag_line_index =
                  plainroot::ui::widgets::text_area_line_at_y_internal(
                      hit, local_event.y);
              plainroot::ui::widgets::text_area_line_bounds_internal(
                  hit, context->text_drag_line_index,
                  &context->text_drag_line_start,
                  &context->text_drag_line_end);
            } else {
              context->text_drag_line_index = 0;
              context->text_drag_line_start = 0;
              context->text_drag_line_end = hit->text.size();
            }
            hit->selection_anchor = context->text_drag_line_start;
            hit->cursor = context->text_drag_line_end;
            hit->selection_anchor_affinity =
                PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
            hit->cursor_affinity = PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING;
          }
          context->last_text_click_widget = hit;
          context->last_text_click_x = local_event.x;
          context->last_text_click_y = local_event.y;
          context->last_text_click_time = now;
        } else {
          context->last_text_click_widget = nullptr;
          context->text_click_count = 0;
          context->text_drag_mode = 0;
        }
        return PLAINROOT_UI_RESULT_OK;
      }
      case PLAINROOT_UI_EVENT_POINTER_UP: {
        if (!std::isfinite(event->x) || !std::isfinite(event->y))
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
        update_hover(context, event->x, event->y);
        if (context->modal_sheet_dragging) {
          const auto edge = context->modal_sheet_edge;
          const bool rtl = context->text_direction == PLAINROOT_UI_TEXT_RTL;
          const bool at_left = edge == PLAINROOT_UI_SHEET_END
              ? rtl : !rtl;
          float distance = edge == PLAINROOT_UI_SHEET_BOTTOM
              ? event->y - context->modal_sheet_drag_start_y
              : (event->x - context->modal_sheet_drag_start_x) *
                    (at_left ? -1.0F : 1.0F);
          const float extent = edge == PLAINROOT_UI_SHEET_BOTTOM
              ? context->modal_panel_bounds.height
              : context->modal_panel_bounds.width;
          context->modal_sheet_dragging = false;
          context->pressed = nullptr;
          if (distance >= std::max(48.0F, extent * 0.25F)) {
            return plainroot::ui::widgets::start_modal_sheet_transition(
                context, false, PLAINROOT_UI_MODAL_DISMISS_DRAG);
          } else {
            return plainroot::ui::widgets::start_modal_sheet_transition(
                context, true, 0U);
          }
        }
        if (context->menu_dismissed_on_pointer_down) {
          context->menu_dismissed_on_pointer_down = false;
          return PLAINROOT_UI_RESULT_OK;
        }
        if (context->dropdown_dismissed_on_pointer_down) {
          context->dropdown_dismissed_on_pointer_down = false;
          if (context->open_dropdown != nullptr)
            (void)plainroot_ui_dropdown_set_open_v1(context->open_dropdown, 0);
          return PLAINROOT_UI_RESULT_OK;
        }
        auto* hit = context->modal_root == nullptr ? context->root
                                                   : context->modal_root;
        auto* menu_hit = plainroot::ui::widgets::menu_hit_item_any_internal(
            context, event->x, event->y);
        auto* option_hit = menu_hit == nullptr
            ? plainroot::ui::widgets::dropdown_hit_option_internal(
                  hit, event->x, event->y)
            : nullptr;
        if (menu_hit != nullptr) hit = menu_hit;
        else if (option_hit != nullptr) hit = option_hit;
        else if (plainroot::ui::widgets::snackbar_contains_point_internal(
                     context, event->x, event->y))
          hit = hit_test(context->snackbar_widget, event->x, event->y);
        else hit = hit_test(hit, event->x, event->y);
        const auto local_event = plainroot::ui::widgets::local_pointer_event_internal(hit, *event);
        auto* activated = context->pressed == hit ? hit : nullptr;
        const bool split_button_rtl = activated != nullptr &&
            activated->role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON &&
            plainroot::ui::widgets::text_direction_internal(activated) ==
                PLAINROOT_UI_TEXT_RTL;
        const float split_button_secondary_width = activated == nullptr
            ? 0.0F
            : std::max(24.0F,
                plainroot::ui::widgets::spacing_token_internal(
                    activated->owner, PLAINROOT_UI_SPACE_6));
        const bool activate_secondary = activated != nullptr &&
            activated->role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON &&
            (split_button_rtl
                 ? local_event.x <= activated->bounds.x + split_button_secondary_width
                 : local_event.x >= activated->bounds.x + activated->bounds.width -
                                   split_button_secondary_width);
        const size_t pressed_link_run = context->pressed_link_run;
        context->pressed = nullptr;
        context->pressed_link_run = static_cast<size_t>(-1);
        context->has_active_animations = true;
        context->scroll_drag_widget = nullptr;
        context->scroll_drag_horizontal = false;
        context->text_selection_dragging = false;
        if (activated != nullptr &&
            activated->role == PLAINROOT_UI_WIDGET_NUMBER_STEPPER) {
          const double direction = local_event.x < activated->bounds.x +
                  activated->bounds.width * 0.5F ? -1.0 : 1.0;
          adjust_range(activated, direction);
        } else if (activated != nullptr &&
                   activated->role == PLAINROOT_UI_WIDGET_TABS) {
          plainroot::ui::widgets::tabs_select_pointer_internal(activated,
                                                              local_event.x);
        } else if (activated != nullptr &&
                   activated->role == PLAINROOT_UI_WIDGET_RICH_TEXT) {
          const auto link =
              plainroot::ui::widgets::rich_text_link_at_internal(
                  activated, local_event.x, local_event.y);
          if (link != static_cast<size_t>(-1) && link == pressed_link_run)
            (void)plainroot::ui::widgets::rich_text_activate_link_internal(
                activated, link);
        } else if (activated != nullptr &&
                   (activated->role == PLAINROOT_UI_WIDGET_DATE_PICKER ||
                    activated->role == PLAINROOT_UI_WIDGET_TIME_PICKER)) {
          (void)plainroot::ui::widgets::date_time_picker_pointer_internal(
              context, activated, event->type, local_event.x, local_event.y);
        } else if (activated != nullptr &&
                   activated->role == PLAINROOT_UI_WIDGET_CHIP &&
                   activated->chip_type == PLAINROOT_UI_CHIP_INPUT) {
          if (plainroot::ui::widgets::input_chip_remove_hit_internal(
                  activated, local_event.x, local_event.y))
            activate(activated);
        } else if (activated != nullptr && activated->enabled && activated->pointer_click_v2) {
          const auto now = std::chrono::steady_clock::now();
          auto& pending = context->pending_clicks;
          const auto previous = std::find_if(pending.begin(), pending.end(),
              [&](const auto& click) {
                return click.widget == activated &&
                    now - click.at <= std::chrono::milliseconds(400) &&
                    std::abs(event->x - click.x) <= 8.0F &&
                    std::abs(event->y - click.y) <= 8.0F;
              });
          const auto modifiers = activated->pointer_press_modifiers;
          const bool double_click = !modifiers && previous != pending.end();
          std::erase_if(pending, [](const auto& click) { return click.widget->pointer_click_v2 != nullptr; });
          if (!modifiers && !double_click)
            pending.push_back({activated, event->x, event->y, now});
          activated->pointer_click_v2(activated->pointer_click_data, activated,
                                      modifiers, double_click ? 2U : 1U);
        } else if (activated != nullptr && activated->enabled &&
                   (activated->pointer_clicked || activated->pointer_double_clicked)) {
          const auto now = std::chrono::steady_clock::now();
          auto& pending = context->pending_clicks;
          const auto match = std::find_if(pending.begin(), pending.end(),
              [&](const auto& click) {
                return click.widget == activated &&
                    now - click.at <= std::chrono::milliseconds(400) &&
                    std::abs(event->x - click.x) <= 8.0F &&
                    std::abs(event->y - click.y) <= 8.0F;
              });
          if (match != pending.end() && activated->pointer_double_clicked) {
            pending.erase(match);
            const auto callback = activated->pointer_double_clicked;
            void* data = activated->pointer_click_data;
            callback(data, activated);
          } else {
            pending.push_back({activated, event->x, event->y, now});
            context->has_active_animations = true;
          }
        } else {
          activate(activated, activate_secondary);
        }
        return PLAINROOT_UI_RESULT_OK;
      }
      case PLAINROOT_UI_EVENT_POINTER_MOVE:
        if (!std::isfinite(event->x) || !std::isfinite(event->y))
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
        update_hover(context, event->x, event->y);
        if (context->modal_sheet_dragging) {
          const auto edge = context->modal_sheet_edge;
          const bool rtl = context->text_direction == PLAINROOT_UI_TEXT_RTL;
          const bool at_left = edge == PLAINROOT_UI_SHEET_END
              ? rtl : !rtl;
          const float distance = edge == PLAINROOT_UI_SHEET_BOTTOM
              ? event->y - context->modal_sheet_drag_start_y
              : (event->x - context->modal_sheet_drag_start_x) *
                    (at_left ? -1.0F : 1.0F);
          const float extent = edge == PLAINROOT_UI_SHEET_BOTTOM
              ? context->modal_panel_bounds.height
              : context->modal_panel_bounds.width;
          const float progress = 1.0F - std::clamp(
              std::max(0.0F, distance) / std::max(1.0F, extent), 0.0F, 1.0F);
          context->modal_sheet_transition.progress = progress;
          context->modal_sheet_transition.from_progress = progress;
          context->modal_sheet_transition.to_progress = progress;
          context->modal_sheet_transition.status =
              PLAINROOT_UI_TRANSITION_CANCELLED;
          context->modal_sheet_animating = false;
          plainroot::ui::widgets::mark_dirty(context);
          return PLAINROOT_UI_RESULT_OK;
        }
        if (context->hovered != nullptr &&
            (context->hovered->role == PLAINROOT_UI_WIDGET_DATE_PICKER ||
             context->hovered->role == PLAINROOT_UI_WIDGET_TIME_PICKER)) {
          const auto local = plainroot::ui::widgets::local_pointer_event_internal(context->hovered, *event);
          (void)plainroot::ui::widgets::date_time_picker_pointer_internal(
              context, context->hovered, event->type, local.x, local.y);
        }
        plainroot::ui::widgets::mark_dirty(context);
        if (context->pressed != nullptr) {
          const auto local = plainroot::ui::widgets::local_pointer_event_internal(context->pressed, *event);
          if (context->pressed->role == PLAINROOT_UI_WIDGET_SLIDER)
            set_slider_from_pointer(context->pressed, local.x);
          if (context->pressed->role == PLAINROOT_UI_WIDGET_SPLIT_PANE)
            set_split_from_pointer(context->pressed, local.x, local.y);
        }
        if (context->scroll_drag_widget != nullptr) {
          const auto local = plainroot::ui::widgets::local_pointer_event_internal(
              context->scroll_drag_widget, *event);
          plainroot::ui::widgets::scroll_area_set_from_pointer_internal(
              context, local.x, local.y);
        }
        if (context->text_selection_dragging && context->focused != nullptr &&
            (context->focused->role == PLAINROOT_UI_WIDGET_TEXT_FIELD ||
             context->focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA ||
             context->focused->role == PLAINROOT_UI_WIDGET_RICH_TEXT)) {
          const auto local = plainroot::ui::widgets::local_pointer_event_internal(context->focused, *event);
          if (context->focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA)
            plainroot::ui::widgets::text_area_auto_scroll_internal(
                context->focused, local.y);
          else if (context->focused->role == PLAINROOT_UI_WIDGET_TEXT_FIELD)
            plainroot::ui::widgets::text_field_drag_scroll_internal(
                context->focused, local.x);
          if (context->text_drag_mode == 2) {
            extend_word_selection(
                context->focused, local.x, local.y,
                context->text_drag_word_start, context->text_drag_word_end);
          } else if (context->text_drag_mode == 3 &&
                     context->focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
            const size_t hover_line =
                plainroot::ui::widgets::text_area_line_at_y_internal(
                    context->focused, local.y);
            size_t hover_start = 0;
            size_t hover_end = 0;
            plainroot::ui::widgets::text_area_line_bounds_internal(
                context->focused, hover_line, &hover_start, &hover_end);
            if (hover_line < context->text_drag_line_index) {
              context->focused->selection_anchor = context->text_drag_line_end;
              context->focused->cursor = hover_start;
              context->focused->selection_anchor_affinity =
                  PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING;
              context->focused->cursor_affinity =
                  PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
            } else {
              context->focused->selection_anchor = context->text_drag_line_start;
              context->focused->cursor = hover_end;
              context->focused->selection_anchor_affinity =
                  PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
              context->focused->cursor_affinity =
                  PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING;
            }
          } else if (context->text_drag_mode == 3) {
            context->focused->selection_anchor = 0;
            context->focused->cursor = context->focused->text.size();
            context->focused->selection_anchor_affinity =
                PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
            context->focused->cursor_affinity =
                PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING;
          } else {
            uint32_t affinity = PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
            context->focused->cursor = cursor_from_xy(
                context->focused, local.x, local.y, &affinity);
            context->focused->cursor_affinity = affinity;
          }
          plainroot::ui::widgets::text_area_reset_preferred_x_internal(
              context->focused);
          plainroot::ui::widgets::mark_dirty(context);
        }
        return PLAINROOT_UI_RESULT_OK;
      case PLAINROOT_UI_EVENT_KEY_DOWN: {
        if (event->key == PLAINROOT_UI_KEY_ESCAPE && context->rubber_band.area) {
          plainroot::ui::widgets::cancel_rubber_band_internal(context);
          context->pressed = nullptr;
          context->last_custom_event_handling = PLAINROOT_UI_EVENT_HANDLED;
          return PLAINROOT_UI_RESULT_OK;
        }
        context->pointer_modality = false;
        context->has_active_animations = true;
        context->tooltip_refresh_pending = true;
        auto* focused = context->focused;
        if (has_input_handler(focused)) {
          bool custom_handled = false;
          const auto result = plainroot::ui::widgets::
              dispatch_custom_input_internal(context, focused, event,
                                             &custom_handled);
          if (result != PLAINROOT_UI_RESULT_OK) return result;
          if (custom_handled) return PLAINROOT_UI_RESULT_OK;
        }
        if (event->key == PLAINROOT_UI_KEY_TAB && focused != nullptr &&
            focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA &&
            (event->modifiers & (PLAINROOT_UI_MODIFIER_CONTROL |
                                 PLAINROOT_UI_MODIFIER_ALT |
                                 PLAINROOT_UI_MODIFIER_SUPER |
                                 PLAINROOT_UI_MODIFIER_SHIFT)) == 0) {
          (void)plainroot_ui_context_insert_text_v1(context, "\t", 1);
          return PLAINROOT_UI_RESULT_OK;
        }
        if (context->tab_navigation_pending &&
            !context->tab_navigation_held &&
            std::chrono::steady_clock::now() -
                    context->tab_navigation_started_at >=
                kTabHoldNavigationDelay)
          context->tab_navigation_held = true;
        if (context->tab_navigation_held && arrow_key(event->key)) {
          focus_directional(context, event->key);
          return PLAINROOT_UI_RESULT_OK;
        }
        if (plainroot::ui::widgets::tree_view_handle_key_internal(context, event))
          return PLAINROOT_UI_RESULT_OK;
        if (input_chip_removal_key(focused, event->key)) {
          if (focused->enabled) activate(focused);
          return PLAINROOT_UI_RESULT_OK;
        }
        if (!context->open_menu && !context->open_dropdown && submits_field(focused, event)) {
          if (context->keyboard_pressed_key != event->key) {
            context->keyboard_pressed = focused;
            context->keyboard_pressed_key = event->key;
          }
          return PLAINROOT_UI_RESULT_OK;
        }
        const bool button_like = focused != nullptr &&
            (focused->role == PLAINROOT_UI_WIDGET_BUTTON ||
             focused->role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON ||
             focused->role == PLAINROOT_UI_WIDGET_CHIP ||
             focused->role == PLAINROOT_UI_WIDGET_MENU_ITEM);
        if (button_like &&
            (event->key == PLAINROOT_UI_KEY_ENTER ||
             event->key == PLAINROOT_UI_KEY_SPACE)) {
          if (context->keyboard_pressed == focused &&
              context->keyboard_pressed_key == event->key)
            return PLAINROOT_UI_RESULT_OK;
          context->keyboard_pressed = focused;
          context->keyboard_pressed_key = event->key;
          plainroot::ui::widgets::mark_dirty(context);
          if (event->key == PLAINROOT_UI_KEY_ENTER) activate(focused);
          return PLAINROOT_UI_RESULT_OK;
        }
        if (event->key == PLAINROOT_UI_KEY_TAB) {
          if (!context->tab_navigation_pending &&
              !context->tab_navigation_held) {
            context->tab_navigation_pending = true;
            context->tab_navigation_backwards =
                (event->modifiers & PLAINROOT_UI_MODIFIER_SHIFT) != 0;
            context->tab_navigation_started_at =
                std::chrono::steady_clock::now();
          } else if (context->tab_navigation_pending &&
                     std::chrono::steady_clock::now() -
                             context->tab_navigation_started_at >=
                         kTabHoldNavigationDelay) {
            context->tab_navigation_held = true;
          }
          return PLAINROOT_UI_RESULT_OK;
        }
        if (plainroot::ui::widgets::menu_handle_key_internal(
                context, event->key))
          return PLAINROOT_UI_RESULT_OK;
        if (plainroot::ui::widgets::dropdown_handle_key_internal(
                context, event->key))
          return PLAINROOT_UI_RESULT_OK;
        if (focused != nullptr &&
            (focused->role == PLAINROOT_UI_WIDGET_DATE_PICKER ||
             focused->role == PLAINROOT_UI_WIDGET_TIME_PICKER) &&
            plainroot::ui::widgets::date_time_picker_key_internal(
                context, focused, event))
          return PLAINROOT_UI_RESULT_OK;
        if (focused != nullptr &&
            focused->role == PLAINROOT_UI_WIDGET_RICH_TEXT &&
            (event->key == PLAINROOT_UI_KEY_ENTER ||
             event->key == PLAINROOT_UI_KEY_SPACE ||
             event->key == PLAINROOT_UI_KEY_LEFT ||
             event->key == PLAINROOT_UI_KEY_RIGHT ||
             event->key == PLAINROOT_UI_KEY_UP ||
             event->key == PLAINROOT_UI_KEY_DOWN ||
             event->key == PLAINROOT_UI_KEY_HOME ||
             event->key == PLAINROOT_UI_KEY_END ||
             event->key == PLAINROOT_UI_KEY_SELECT_ALL)) {
          const bool shift =
              (event->modifiers & PLAINROOT_UI_MODIFIER_SHIFT) != 0;
          if (event->key == PLAINROOT_UI_KEY_ENTER) {
            if (context->focused_link_run != static_cast<size_t>(-1))
              (void)plainroot::ui::widgets::rich_text_activate_link_internal(
                  focused, context->focused_link_run);
          } else if (event->key == PLAINROOT_UI_KEY_LEFT ||
                     event->key == PLAINROOT_UI_KEY_RIGHT) {
            const bool rtl = plainroot::ui::widgets::rich_text_cursor_rtl_internal(focused);
            const bool forward = (event->key == PLAINROOT_UI_KEY_RIGHT) != rtl;
            focused->cursor = forward ? next_character(focused->text, focused->cursor)
                                       : previous_character(focused->text, focused->cursor);
            if (!shift) focused->selection_anchor = focused->cursor;
          } else if (event->key == PLAINROOT_UI_KEY_HOME ||
                     event->key == PLAINROOT_UI_KEY_END) {
            size_t begin = 0;
            size_t end = 0;
            const size_t line =
                plainroot::ui::widgets::rich_text_line_index_internal(
                    focused, focused->cursor);
            plainroot::ui::widgets::rich_text_line_bounds_internal(
                focused, line, &begin, &end);
            focused->cursor = event->key == PLAINROOT_UI_KEY_HOME ? begin : end;
            if (!shift) focused->selection_anchor = focused->cursor;
          } else if (event->key == PLAINROOT_UI_KEY_UP ||
                     event->key == PLAINROOT_UI_KEY_DOWN) {
            size_t begin = 0;
            size_t end = 0;
            size_t line =
                plainroot::ui::widgets::rich_text_line_index_internal(
                    focused, focused->cursor);
            if (event->key == PLAINROOT_UI_KEY_UP && line > 0) --line;
            else if (event->key == PLAINROOT_UI_KEY_DOWN &&
                     line + 1 < focused->paragraph_metrics.line_count)
              ++line;
            plainroot::ui::widgets::rich_text_line_bounds_internal(
                focused, line, &begin, &end);
            focused->cursor = std::clamp(focused->cursor, begin, end);
            if (!shift) focused->selection_anchor = focused->cursor;
          } else if (event->key == PLAINROOT_UI_KEY_SELECT_ALL) {
            focused->selection_anchor = 0;
            focused->cursor = focused->text.size();
          }
          plainroot::ui::widgets::mark_dirty(context);
          return PLAINROOT_UI_RESULT_OK;
        }
        if (focused != nullptr && focused->role == PLAINROOT_UI_WIDGET_TABS &&
            (event->key == PLAINROOT_UI_KEY_LEFT ||
             event->key == PLAINROOT_UI_KEY_RIGHT) &&
            !focused->children.empty()) {
          const uint32_t count = static_cast<uint32_t>(focused->children.size());
          const bool move_to_previous =
              (event->key == PLAINROOT_UI_KEY_LEFT) !=
              (plainroot::ui::widgets::text_direction_internal(focused) ==
               PLAINROOT_UI_TEXT_RTL);
          const uint32_t next = move_to_previous
              ? (focused->active_index + count - 1) % count
              : (focused->active_index + 1) % count;
          plainroot::ui::widgets::view_switch_set_active_internal(focused, next);
          return PLAINROOT_UI_RESULT_OK;
        }
        if (event->key == PLAINROOT_UI_KEY_ESCAPE) {
          if (context->modal_root != nullptr &&
              context->modal_options.dismiss_on_escape != 0)
            return plainroot::ui::widgets::dismiss_modal(
                context, PLAINROOT_UI_MODAL_DISMISS_ESCAPE);
          if (context->tooltip_visible != nullptr) {
            context->tooltip_visible = nullptr;
            context->tooltip_show_at = std::chrono::steady_clock::time_point::max();
            context->last_custom_event_handling = PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT;
            plainroot::ui::widgets::mark_dirty(context);
            return PLAINROOT_UI_RESULT_OK;
          }
          if (context->snackbar_widget != nullptr)
            return plainroot_ui_context_dismiss_current_snackbar_v1(context);
        } else if (focused != nullptr &&
                   (event->key == PLAINROOT_UI_KEY_PAGE_UP ||
                    event->key == PLAINROOT_UI_KEY_PAGE_DOWN)) {
          const bool down = event->key == PLAINROOT_UI_KEY_PAGE_DOWN;
          const bool shift = (event->modifiers & PLAINROOT_UI_MODIFIER_SHIFT) != 0;
          if (focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
            const size_t rows = plainroot::ui::widgets::text_area_visible_rows_internal(focused);
            plainroot::ui::widgets::text_area_move_vertical_internal(focused, down, shift, rows);
            const size_t maximum = focused->text_lines.size() > rows
                ? focused->text_lines.size() - rows : 0;
            const size_t first = std::min(maximum, focused->first_visible_line);
            focused->first_visible_line = down
                ? first + std::min(rows, maximum - first) : first - std::min(rows, first);
            plainroot::ui::widgets::ensure_text_area_cursor_visible_internal(focused);
          } else {
            plainroot::ui::widgets::scroll_area_page_internal(context, focused, down ? 1.0F : -1.0F, shift);
          }
        } else if (scroll_area_navigation_key(focused, event->key)) {
          scroll_area_navigate(focused, event->key);
        } else if (focused != nullptr &&
                   focused->role == PLAINROOT_UI_WIDGET_SPLIT_PANE) {
          const bool horizontal = focused->axis == PLAINROOT_UI_AXIS_HORIZONTAL;
          const bool rtl = horizontal &&
              plainroot::ui::widgets::text_direction_internal(focused) ==
                  PLAINROOT_UI_TEXT_RTL;
          const bool decrease = horizontal
              ? event->key == (rtl ? PLAINROOT_UI_KEY_RIGHT
                                   : PLAINROOT_UI_KEY_LEFT)
              : event->key == PLAINROOT_UI_KEY_UP;
          const bool increase = horizontal
              ? event->key == (rtl ? PLAINROOT_UI_KEY_LEFT
                                   : PLAINROOT_UI_KEY_RIGHT)
              : event->key == PLAINROOT_UI_KEY_DOWN;
          if (decrease || increase)
            (void)plainroot_ui_split_pane_set_ratio_v1(
                focused, focused->split_ratio + (increase ? 0.02F : -0.02F));
        } else if ((event->key == PLAINROOT_UI_KEY_ENTER ||
                    event->key == PLAINROOT_UI_KEY_SPACE) &&
                   focused != nullptr &&
                   focused->role != PLAINROOT_UI_WIDGET_TEXT_FIELD &&
                   focused->role != PLAINROOT_UI_WIDGET_TEXT_AREA &&
                   focused->role != PLAINROOT_UI_WIDGET_LINK) {
          activate(focused);
        } else if (event->key == PLAINROOT_UI_KEY_DOWN && focused != nullptr &&
                   focused->role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON) {
          activate(focused, true);
        } else if (event->key == PLAINROOT_UI_KEY_ENTER && focused != nullptr &&
                   focused->role == PLAINROOT_UI_WIDGET_LINK) {
          activate(focused);
        } else if (focused != nullptr &&
                   focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA &&
                   (event->key == PLAINROOT_UI_KEY_UP ||
                    event->key == PLAINROOT_UI_KEY_DOWN)) {
          plainroot::ui::widgets::text_area_move_vertical_internal(
              focused, event->key == PLAINROOT_UI_KEY_DOWN,
              (event->modifiers & PLAINROOT_UI_MODIFIER_SHIFT) != 0);
          plainroot::ui::widgets::ensure_text_area_cursor_visible_internal(
              focused);
        } else if (focused != nullptr && focused->navigation_drawer_item &&
                   focused->parent != nullptr &&
                   (event->key == PLAINROOT_UI_KEY_HOME || event->key == PLAINROOT_UI_KEY_END)) {
          const auto& options = focused->parent->children;
          for (size_t offset = 0; offset < options.size(); ++offset) {
            auto* option = options[event->key == PLAINROOT_UI_KEY_HOME
                ? offset : options.size() - offset - 1];
            if (!option->enabled || option->pending_destroy) continue;
            context->focused = option;
            plainroot::ui::widgets::scroll_area_keep_visible_internal(context, option);
            break;
          }
        } else if (focused != nullptr &&
                   (focused->role == PLAINROOT_UI_WIDGET_RADIO_BUTTON ||
                    focused->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION ||
                    focused->role == PLAINROOT_UI_WIDGET_LIST_BOX_OPTION) &&
                   (event->key == PLAINROOT_UI_KEY_HOME ||
                    event->key == PLAINROOT_UI_KEY_END)) {
          move_group_to_edge(context, event->key == PLAINROOT_UI_KEY_END);
        } else if (focused != nullptr &&
                   (focused->role == PLAINROOT_UI_WIDGET_RADIO_BUTTON ||
                    focused->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION ||
                    focused->role == PLAINROOT_UI_WIDGET_LIST_BOX_OPTION) &&
                   (event->key == PLAINROOT_UI_KEY_UP ||
                    event->key == PLAINROOT_UI_KEY_LEFT)) {
          move_radio(context,
              focused->role != PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION ||
              event->key == PLAINROOT_UI_KEY_UP ||
              plainroot::ui::widgets::text_direction_internal(focused) !=
                  PLAINROOT_UI_TEXT_RTL);
        } else if (focused != nullptr &&
                   (focused->role == PLAINROOT_UI_WIDGET_RADIO_BUTTON ||
                    focused->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION ||
                    focused->role == PLAINROOT_UI_WIDGET_LIST_BOX_OPTION) &&
                   (event->key == PLAINROOT_UI_KEY_DOWN ||
                    event->key == PLAINROOT_UI_KEY_RIGHT)) {
          move_radio(context,
              focused->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION &&
              event->key == PLAINROOT_UI_KEY_RIGHT &&
              plainroot::ui::widgets::text_direction_internal(focused) ==
                  PLAINROOT_UI_TEXT_RTL);
        } else if (focused != nullptr &&
                   (focused->role == PLAINROOT_UI_WIDGET_SLIDER ||
                    focused->role == PLAINROOT_UI_WIDGET_NUMBER_STEPPER) &&
                   (event->key == PLAINROOT_UI_KEY_UP ||
                    event->key == PLAINROOT_UI_KEY_RIGHT)) {
          adjust_range(focused, 1.0);
        } else if (focused != nullptr &&
                   (focused->role == PLAINROOT_UI_WIDGET_SLIDER ||
                    focused->role == PLAINROOT_UI_WIDGET_NUMBER_STEPPER) &&
                   (event->key == PLAINROOT_UI_KEY_DOWN ||
                    event->key == PLAINROOT_UI_KEY_LEFT)) {
          adjust_range(focused, -1.0);
        } else if (focused != nullptr &&
                   (focused->role == PLAINROOT_UI_WIDGET_TEXT_FIELD ||
                    focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA)) {
          const bool shift = (event->modifiers & PLAINROOT_UI_MODIFIER_SHIFT) != 0;
          const bool control =
              (event->modifiers & PLAINROOT_UI_MODIFIER_CONTROL) != 0;
          const bool alt_or_super =
              (event->modifiers & (PLAINROOT_UI_MODIFIER_ALT |
                                   PLAINROOT_UI_MODIFIER_SUPER)) != 0;
          if (!alt_or_super && control &&
              (event->key == PLAINROOT_UI_KEY_LEFT ||
               event->key == PLAINROOT_UI_KEY_RIGHT)) {
            focused->cursor = event->key == PLAINROOT_UI_KEY_LEFT
                ? previous_word(focused->text, focused->cursor)
                : next_word(focused->text, focused->cursor);
            if (focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
              focused->cursor_affinity =
                  event->key == PLAINROOT_UI_KEY_LEFT
                      ? PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING
                      : PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING;
              plainroot::ui::widgets::text_area_reset_preferred_x_internal(
                  focused);
            }
            if (!shift) {
              focused->selection_anchor = focused->cursor;
              focused->selection_anchor_affinity = focused->cursor_affinity;
            }
            if (focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA)
              plainroot::ui::widgets::ensure_text_area_cursor_visible_internal(
                  focused);
          } else if (!alt_or_super && control &&
                     (event->key == PLAINROOT_UI_KEY_HOME ||
                      event->key == PLAINROOT_UI_KEY_END)) {
            focused->cursor = event->key == PLAINROOT_UI_KEY_HOME
                ? 0 : focused->text.size();
            if (focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
              focused->cursor_affinity =
                  event->key == PLAINROOT_UI_KEY_HOME
                      ? PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING
                      : PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING;
              plainroot::ui::widgets::text_area_reset_preferred_x_internal(
                  focused);
            }
            if (!shift) {
              focused->selection_anchor = focused->cursor;
              focused->selection_anchor_affinity = focused->cursor_affinity;
            }
            if (focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA)
              plainroot::ui::widgets::ensure_text_area_cursor_visible_internal(
                  focused);
          } else {
            switch (event->key) {
              case PLAINROOT_UI_KEY_ENTER:
                if (focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA &&
                    (event->modifiers & (PLAINROOT_UI_MODIFIER_CONTROL |
                                         PLAINROOT_UI_MODIFIER_ALT |
                                         PLAINROOT_UI_MODIFIER_SUPER)) == 0)
                  (void)plainroot_ui_context_insert_text_v1(context, "\n", 1);
                break;
              case PLAINROOT_UI_KEY_SPACE:
                if ((event->modifiers & (PLAINROOT_UI_MODIFIER_CONTROL |
                                         PLAINROOT_UI_MODIFIER_ALT |
                                         PLAINROOT_UI_MODIFIER_SUPER)) == 0)
                  (void)plainroot_ui_context_insert_text_v1(context, " ", 1);
                break;
              case PLAINROOT_UI_KEY_BACKSPACE:
                if (focused->cursor != focused->selection_anchor) {
                  const size_t begin =
                      std::min(focused->cursor, focused->selection_anchor);
                  const size_t end =
                      std::max(focused->cursor, focused->selection_anchor);
                  std::string next_text = focused->text;
                  next_text.erase(begin, end - begin);
                  const auto result = update_field(
                      focused, std::move(next_text), begin);
                  if (result != PLAINROOT_UI_RESULT_OK)
                    return result;
                } else if (focused->cursor > 0) {
                  const auto previous = control && !alt_or_super
                      ? previous_word(focused->text, focused->cursor)
                      : focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA
                          ? plainroot::ui::widgets::
                                text_area_previous_grapheme_internal(focused)
                          : previous_character(focused->text, focused->cursor);
                  std::string next_text = focused->text;
                  next_text.erase(previous, focused->cursor - previous);
                  if (const auto result = update_field(focused,
                                                       std::move(next_text),
                                                       previous);
                      result != PLAINROOT_UI_RESULT_OK)
                    return result;
                }
                break;
              case PLAINROOT_UI_KEY_DELETE:
                if (focused->cursor != focused->selection_anchor) {
                  const size_t begin =
                      std::min(focused->cursor, focused->selection_anchor);
                  const size_t end =
                      std::max(focused->cursor, focused->selection_anchor);
                  std::string next_text = focused->text;
                  next_text.erase(begin, end - begin);
                  if (const auto result = update_field(focused,
                                                       std::move(next_text),
                                                       begin);
                      result != PLAINROOT_UI_RESULT_OK)
                    return result;
                } else if (focused->cursor < focused->text.size()) {
                  const auto next = control && !alt_or_super
                      ? next_word(focused->text, focused->cursor)
                      : focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA
                          ? plainroot::ui::widgets::
                                text_area_next_grapheme_internal(focused)
                          : next_character(focused->text, focused->cursor);
                  std::string next_text = focused->text;
                  next_text.erase(focused->cursor, next - focused->cursor);
                  if (const auto result = update_field(focused,
                                                       std::move(next_text),
                                                       focused->cursor);
                      result != PLAINROOT_UI_RESULT_OK)
                    return result;
                }
                break;
              case PLAINROOT_UI_KEY_LEFT:
                if (focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA &&
                    !(control && !alt_or_super)) {
                  plainroot::ui::widgets::text_area_move_horizontal_internal(
                      focused, false, shift);
                  plainroot::ui::widgets::ensure_text_area_cursor_visible_internal(
                      focused);
                  break;
                }
                focused->cursor = control && !alt_or_super
                    ? previous_word(focused->text, focused->cursor)
                    : previous_character(focused->text, focused->cursor);
                if (focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
                  focused->cursor_affinity =
                      PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
                  plainroot::ui::widgets::text_area_reset_preferred_x_internal(
                      focused);
                }
                if (!shift) {
                  focused->selection_anchor = focused->cursor;
                  focused->selection_anchor_affinity = focused->cursor_affinity;
                }
                break;
              case PLAINROOT_UI_KEY_RIGHT:
                if (focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA &&
                    !(control && !alt_or_super)) {
                  plainroot::ui::widgets::text_area_move_horizontal_internal(
                      focused, true, shift);
                  plainroot::ui::widgets::ensure_text_area_cursor_visible_internal(
                      focused);
                  break;
                }
                focused->cursor = control && !alt_or_super
                    ? next_word(focused->text, focused->cursor)
                    : next_character(focused->text, focused->cursor);
                if (focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
                  focused->cursor_affinity =
                      PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING;
                  plainroot::ui::widgets::text_area_reset_preferred_x_internal(
                      focused);
                }
                if (!shift) {
                  focused->selection_anchor = focused->cursor;
                  focused->selection_anchor_affinity = focused->cursor_affinity;
                }
                break;
              case PLAINROOT_UI_KEY_HOME:
                if (control && !alt_or_super) {
                  focused->cursor = 0;
                } else if (focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
                  const size_t index =
                      plainroot::ui::widgets::
                          text_area_line_index_for_cursor_internal(
                              focused, focused->cursor);
                  focused->cursor = focused->text_lines[index].start;
                } else {
                  focused->cursor = 0;
                }
                if (focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
                  focused->cursor_affinity =
                      PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
                  plainroot::ui::widgets::text_area_reset_preferred_x_internal(
                      focused);
                }
                if (!shift) {
                  focused->selection_anchor = focused->cursor;
                  focused->selection_anchor_affinity = focused->cursor_affinity;
                }
                if (focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA)
                  plainroot::ui::widgets::ensure_text_area_cursor_visible_internal(
                      focused);
                break;
              case PLAINROOT_UI_KEY_END:
                if (control && !alt_or_super) {
                  focused->cursor = focused->text.size();
                } else if (focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
                  const size_t index =
                      plainroot::ui::widgets::
                          text_area_line_index_for_cursor_internal(
                              focused, focused->cursor);
                  const auto& line = focused->text_lines[index];
                  focused->cursor = line.start + line.length;
                } else {
                  focused->cursor = focused->text.size();
                }
                if (focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
                  focused->cursor_affinity =
                      PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING;
                  plainroot::ui::widgets::text_area_reset_preferred_x_internal(
                      focused);
                }
                if (!shift) {
                  focused->selection_anchor = focused->cursor;
                  focused->selection_anchor_affinity = focused->cursor_affinity;
                }
                if (focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA)
                  plainroot::ui::widgets::ensure_text_area_cursor_visible_internal(
                      focused);
                break;
              case PLAINROOT_UI_KEY_SELECT_ALL:
                focused->selection_anchor = 0;
                focused->cursor = focused->text.size();
                focused->selection_anchor_affinity =
                    PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
                focused->cursor_affinity =
                    PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING;
                break;
              case PLAINROOT_UI_KEY_PASTE:
              case PLAINROOT_UI_KEY_COPY:
              case PLAINROOT_UI_KEY_CUT:
                /* The toolkit performs clipboard I/O after the focused editor
                 * claims the shortcut. */
                break;
              default: break;
            }
          }
        } else if (event->key != PLAINROOT_UI_KEY_ENTER &&
                   event->key != PLAINROOT_UI_KEY_ESCAPE &&
                   event->key != PLAINROOT_UI_KEY_SPACE &&
                   event->key != PLAINROOT_UI_KEY_LEFT &&
                   event->key != PLAINROOT_UI_KEY_RIGHT &&
                   event->key != PLAINROOT_UI_KEY_UP &&
                   event->key != PLAINROOT_UI_KEY_DOWN &&
                   event->key != PLAINROOT_UI_KEY_BACKSPACE &&
                   event->key != PLAINROOT_UI_KEY_DELETE &&
                   event->key != PLAINROOT_UI_KEY_HOME &&
                   event->key != PLAINROOT_UI_KEY_END &&
                   event->key != PLAINROOT_UI_KEY_SELECT_ALL &&
                   event->key != PLAINROOT_UI_KEY_PAGE_UP &&
                   event->key != PLAINROOT_UI_KEY_PAGE_DOWN &&
                   event->key != PLAINROOT_UI_KEY_PASTE &&
                   event->key != PLAINROOT_UI_KEY_COPY &&
                   event->key != PLAINROOT_UI_KEY_CUT) {
          return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
        }
        if (context->focused != nullptr &&
            context->focused->role == PLAINROOT_UI_WIDGET_TEXT_AREA)
          plainroot::ui::widgets::ensure_text_area_cursor_visible_internal(
              context->focused);
        return PLAINROOT_UI_RESULT_OK;
      }
      default: return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" plainroot_ui_result_v1 plainroot_ui_context_handle_event_v2(
    plainroot_ui_context* context, const plainroot_ui_event_v1* event,
    uint8_t* handled) {
  if (handled == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *handled = 0;
  if (context == nullptr || event == nullptr ||
      event->struct_size < sizeof(*event) ||
      event->type < PLAINROOT_UI_EVENT_POINTER_DOWN ||
      event->type > PLAINROOT_UI_EVENT_KEY_UP)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool consumed = key_consumed_by_ui(context, event);
  const auto result = plainroot_ui_context_handle_event_v1(context, event);
  if (result == PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
      event->type == PLAINROOT_UI_EVENT_KEY_DOWN)
    return PLAINROOT_UI_RESULT_OK;
  if (result == PLAINROOT_UI_RESULT_OK) {
    if (context->last_custom_event_handling ==
            PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT ||
        context->last_custom_event_handling ==
            PLAINROOT_UI_EVENT_HANDLED_NO_DEFAULT_NO_REDRAW ||
        context->last_custom_event_handling ==
            PLAINROOT_UI_EVENT_UNHANDLED_NO_REDRAW) {
      *handled = context->last_custom_event_handling;
    } else {
      *handled = consumed || context->last_custom_event_handling !=
                                  PLAINROOT_UI_EVENT_UNHANDLED
                     ? PLAINROOT_UI_EVENT_HANDLED
                     : PLAINROOT_UI_EVENT_UNHANDLED;
    }
  }
  return result;
}

namespace {

plainroot_ui_result_v1 validate_accessible_target(plainroot_ui_widget* widget, bool select_tab) {
  auto* context = widget->owner;
  bool enabled = true;
  const plainroot_ui_widget* branch = widget;
  for (auto* current = widget; current != nullptr;
       branch = current, current = current->parent) {
    enabled = enabled && current->enabled;
    if (current != widget && !(select_tab && current == widget->parent) &&
        (current->role == PLAINROOT_UI_WIDGET_TABS ||
         current->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER)) {
      const auto found = std::find(current->children.begin(),
                                   current->children.end(), branch);
      if (found == current->children.end() ||
          static_cast<uint32_t>(found - current->children.begin()) !=
              current->active_index)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
    if (current->role == PLAINROOT_UI_WIDGET_DISCLOSURE &&
        current != widget && !current->expanded &&
        current->disclosure_header_action != branch)
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    if (current->role == PLAINROOT_UI_WIDGET_DROPDOWN &&
        current != widget && !current->dropdown_open)
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    if (current->role == PLAINROOT_UI_WIDGET_MENU &&
        current != widget && !current->menu_open)
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }
  bool in_tree = false;
  bool inside_modal = context->modal_root == nullptr;
  for (auto* current = widget; current != nullptr; current = current->parent) {
    in_tree = in_tree || current == context->root || current == context->modal_root;
    inside_modal = inside_modal || current == context->modal_root;
  }
  // Menus and snackbars can be hosted outside the layout root.
  for (auto* current = widget; current; current = current->parent) {
    if (!current->presence_visible || current->pending_destroy)
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    if (current == context->snackbar_widget && !context->modal_root)
      in_tree = true;
    for (auto* menu = context->open_menu; menu; menu = menu->menu_parent) {
      if (menu != current || !menu->menu_open) continue;
      in_tree = true;
      auto* origin = menu;
      while (origin->menu_parent) origin = origin->menu_parent;
      for (auto* anchor = origin->menu_anchor; anchor; anchor = anchor->parent)
        inside_modal = inside_modal || anchor == context->modal_root;
    }
  }
  if (!enabled || !in_tree || !inside_modal)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  return PLAINROOT_UI_RESULT_OK;
}

}  // namespace

extern "C" uint32_t plainroot_ui_widget_supports_accessible_text_edit_v1(
    const plainroot_ui_widget* widget) {
  return widget && (widget->role == PLAINROOT_UI_WIDGET_TEXT_FIELD ||
                     widget->role == PLAINROOT_UI_WIDGET_TEXT_AREA) &&
      widget->field_mode != 2 && !widget->text_input_callback &&
      !widget->pending_destroy && !widget->accessibility_decorative;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_accessible_replace_text_v1(
    plainroot_ui_widget* widget, size_t start, size_t end,
    const char* replacement, uint32_t replacement_length) {
  if (!plainroot_ui_widget_supports_accessible_text_edit_v1(widget) ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget) ||
      (!replacement && replacement_length != 0) || replacement_length > INT32_MAX)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto* context = widget->owner;
  if (!context->has_layout || context->preedit_field == widget->accessibility_id)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (const auto valid = validate_accessible_target(widget, false); valid != PLAINROOT_UI_RESULT_OK)
    return valid;

  const auto& text = widget->text;
  if (start > end || end > text.size() ||
      (start < text.size() && U8_IS_TRAIL(text[start])) ||
      (end < text.size() && U8_IS_TRAIL(text[end])))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const std::string_view next_bytes(replacement ? replacement : "", replacement_length);
  for (int32_t offset = 0, length = static_cast<int32_t>(replacement_length); offset < length;) {
    UChar32 character;
    U8_NEXT(next_bytes.data(), offset, length, character);
    if (character <= 0) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }
  const size_t kept_bytes = text.size() - (end - start);
  if (widget->max_bytes && (kept_bytes > widget->max_bytes ||
                            replacement_length > widget->max_bytes - kept_bytes))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (std::string_view(text).substr(start, end - start) == next_bytes)
    return PLAINROOT_UI_RESULT_OK;

  plainroot::ui::widgets::context_operation_scope operation(context);
  try {
    auto edited = text;
    edited.replace(start, end - start, next_bytes);
    return update_field(widget, std::move(edited), start + replacement_length);
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

extern "C" plainroot_ui_result_v1
plainroot_ui_widget_accessibility_perform_action_v1(
    plainroot_ui_widget* widget, uint32_t action) {
  if (widget == nullptr ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget) ||
      action < PLAINROOT_UI_ACCESSIBILITY_ACTION_DEFAULT ||
      action > PLAINROOT_UI_ACCESSIBILITY_ACTION_SELECT)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto* context = widget->owner;
  if (context->root == nullptr ||
      (!context->has_layout &&
       action != PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS))
    return PLAINROOT_UI_RESULT_INSUFFICIENT_SPACE;

  const bool select_tab = widget->role == PLAINROOT_UI_WIDGET_TAB &&
      widget->parent != nullptr &&
      widget->parent->role == PLAINROOT_UI_WIDGET_TABS &&
      (action == PLAINROOT_UI_ACCESSIBILITY_ACTION_DEFAULT ||
       action == PLAINROOT_UI_ACCESSIBILITY_ACTION_SELECT);
  if (const auto valid = validate_accessible_target(widget, select_tab); valid != PLAINROOT_UI_RESULT_OK)
    return valid;

  plainroot::ui::widgets::context_operation_scope operation(context);
  accessibility_focus_change_scope focus_changes(context);
  if (select_tab) {
    auto* tabs = widget->parent;
    const auto page = std::find(tabs->children.begin(), tabs->children.end(), widget);
    context->focused = tabs;
    context->focused_link_run = static_cast<size_t>(-1);
    context->pointer_modality = false;
    plainroot::ui::widgets::mark_dirty(context);
    plainroot::ui::widgets::view_switch_set_active_internal(
        tabs, static_cast<uint32_t>(page - tabs->children.begin()));
    return PLAINROOT_UI_RESULT_OK;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_TREE ||
      widget->role == PLAINROOT_UI_WIDGET_TREE_ITEM)
    return plainroot::ui::widgets::tree_view_accessibility_action_internal(
        widget, action);
  if (action == PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS) {
    if (!plainroot::ui::widgets::accessible_focusable(widget)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    context->focused = widget;
    context->focused_link_run = static_cast<size_t>(-1);
    context->pointer_modality = false;
    context->has_active_animations = true;
    context->tooltip_refresh_pending = true;
    if (widget->parent != nullptr &&
        (widget->parent == context->open_dropdown || widget->parent == context->open_menu))
      widget->parent->popup_follow_focus = true;
    else if (context->has_layout)
      plainroot::ui::widgets::scroll_area_keep_visible_internal(context, widget);
    plainroot::ui::widgets::mark_dirty(context);
    if (widget->role == PLAINROOT_UI_WIDGET_TREE)
      plainroot::ui::widgets::tree_view_focus_initial_internal(widget);
    return PLAINROOT_UI_RESULT_OK;
  }

  if (action == PLAINROOT_UI_ACCESSIBILITY_ACTION_INCREMENT ||
      action == PLAINROOT_UI_ACCESSIBILITY_ACTION_DECREMENT) {
    if (widget->role != PLAINROOT_UI_WIDGET_SLIDER &&
        widget->role != PLAINROOT_UI_WIDGET_NUMBER_STEPPER)
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    context->focused = widget;
    context->focused_link_run = static_cast<size_t>(-1);
    context->pointer_modality = false;
    adjust_range(widget,
        action == PLAINROOT_UI_ACCESSIBILITY_ACTION_INCREMENT ? 1.0 : -1.0);
    plainroot::ui::widgets::mark_dirty(context);
    return PLAINROOT_UI_RESULT_OK;
  }

  const bool expand = action == PLAINROOT_UI_ACCESSIBILITY_ACTION_EXPAND;
  if (expand || action == PLAINROOT_UI_ACCESSIBILITY_ACTION_COLLAPSE) {
    if (widget->role == PLAINROOT_UI_WIDGET_DISCLOSURE)
      return plainroot_ui_disclosure_set_expanded_v1(widget, expand);
    if (widget->role == PLAINROOT_UI_WIDGET_DROPDOWN)
      return plainroot_ui_dropdown_set_open_v1(widget, expand);
  }
  const bool split_expansion = expand && widget->role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON;
  const bool select_option = action == PLAINROOT_UI_ACCESSIBILITY_ACTION_SELECT &&
      (widget->role == PLAINROOT_UI_WIDGET_RADIO_BUTTON ||
       widget->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION ||
       widget->role == PLAINROOT_UI_WIDGET_LIST_BOX_OPTION);
  if (action != PLAINROOT_UI_ACCESSIBILITY_ACTION_DEFAULT && !split_expansion && !select_option)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  switch (widget->role) {
    case PLAINROOT_UI_WIDGET_BUTTON:
    case PLAINROOT_UI_WIDGET_SPLIT_BUTTON:
    case PLAINROOT_UI_WIDGET_CHIP:
    case PLAINROOT_UI_WIDGET_TEXT_FIELD:
    case PLAINROOT_UI_WIDGET_TEXT_AREA:
    case PLAINROOT_UI_WIDGET_CHECKBOX:
    case PLAINROOT_UI_WIDGET_SWITCH:
    case PLAINROOT_UI_WIDGET_DROPDOWN:
    case PLAINROOT_UI_WIDGET_LINK:
    case PLAINROOT_UI_WIDGET_DISCLOSURE:
    case PLAINROOT_UI_WIDGET_RADIO_BUTTON:
    case PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION:
    case PLAINROOT_UI_WIDGET_LIST_BOX_OPTION:
    case PLAINROOT_UI_WIDGET_MENU_ITEM:
    case PLAINROOT_UI_WIDGET_RICH_TEXT:
      break;
    default:
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }
  if (focusable(widget)) {
    context->focused = widget;
    context->focused_link_run = static_cast<size_t>(-1);
    context->pointer_modality = false;
  }
  context->has_active_animations = true;
  activate(widget, split_expansion);
  plainroot::ui::widgets::mark_dirty(context);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_context_has_modal_v1(
    const plainroot_ui_context* context, uint8_t* is_open) {
  if (context == nullptr || is_open == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *is_open = context->modal_root == nullptr ? 0 : 1;
  return PLAINROOT_UI_RESULT_OK;
}
