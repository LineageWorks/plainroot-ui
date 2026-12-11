/* SPDX-License-Identifier: LGPL-3.0-or-later */
#include <plainroot/ui/accessibility.h>
#include "widgets_internal.hpp"
#include "accessibility_private.hpp"
#include "widget_tree_view_internal.hpp"
#include "widget_rich_text_internal.hpp"
#include <cmath>
#include <algorithm>
#include <plainroot/i18n/i18n.h>
#include <dlfcn.h>
#include <filesystem>
#include <new>
#include <span>
#include <string_view>
#include <unicode/ustring.h>
#include <unicode/utf8.h>

extern "C" plainroot_ui_result_v1 plainroot_ui_context_accessible_surface_v1(
    const plainroot_ui_context *context, size_t index, const plainroot_ui_widget **surface) {
  if (!context || !surface) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *surface = nullptr;
  const auto *root = context->modal_root ? context->modal_root : context->root;
  auto visit = [&](const plainroot_ui_widget *widget) {
    if (widget && widget->presence_visible && !widget->accessibility_decorative &&
        !widget->pending_destroy && index-- == 0) {
      *surface = widget;
      return true;
    }
    return false;
  };
  if (visit(root)) return PLAINROOT_UI_RESULT_OK;
  for (auto *menu = context->open_menu; menu; menu = menu->menu_parent) {
    if (menu != root && !menu->parent && menu->menu_open && visit(menu))
      return PLAINROOT_UI_RESULT_OK;
  }
  if (context->snackbar_widget != root && context->snackbar_widget &&
      !context->snackbar_widget->parent && !context->modal_root)
    visit(context->snackbar_widget);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" uint64_t plainroot_ui_context_accessibility_revision_v1(const plainroot_ui_context *context) {
  return context ? context->accessibility_revision : 0;
}

extern "C" plainroot_ui_widget *plainroot_ui_context_accessible_widget_v1(
    plainroot_ui_context *context, uint64_t id) {
  if (!context || !id) return nullptr;
  auto it = std::lower_bound(context->widgets.begin(), context->widgets.end(), id,
      [](const auto &widget, uint64_t key) { return widget->accessibility_id < key; });
  if (it == context->widgets.end() || (*it)->accessibility_id != id ||
      (*it)->pending_destroy || (*it)->destroying || (*it)->accessibility_decorative)
    return nullptr;
  return it->get();
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_accessible_details_v1(
    const plainroot_ui_widget *widget, plainroot_ui_accessible_details_v1 *details) {
  if (!widget || !details || details->struct_size < sizeof(*details))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const auto size = details->struct_size;
  *details = {};
  details->struct_size = size;
  const auto role = widget->role;
  details->protected_text = role == PLAINROOT_UI_WIDGET_TEXT_FIELD && widget->field_mode == 2;
  details->editable = role == PLAINROOT_UI_WIDGET_TEXT_FIELD || role == PLAINROOT_UI_WIDGET_TEXT_AREA;
  details->has_text = details->editable || role == PLAINROOT_UI_WIDGET_LABEL ||
      role == PLAINROOT_UI_WIDGET_RICH_TEXT || widget->accessible_text.has_value();
  if (widget->accessible_text) {
    details->text_utf8 = widget->accessible_text->c_str();
    details->text_length = widget->accessible_text->size();
    details->anchor_byte = details->caret_byte = widget->accessible_text_caret;
  } else if (details->has_text && !details->protected_text) {
    details->text_utf8 = widget->text.c_str();
    details->text_length = widget->text.size();
    details->anchor_byte = std::min(widget->selection_anchor, widget->text.size());
    details->caret_byte = std::min(widget->cursor, widget->text.size());
  } else {
    details->text_utf8 = "";
  }
  details->focusable = plainroot::ui::widgets::accessible_focusable(widget);
  details->minimum = role == PLAINROOT_UI_WIDGET_TIME_PICKER ? widget->picker_minimum_minute_of_day : widget->range_minimum;
  details->maximum = role == PLAINROOT_UI_WIDGET_TIME_PICKER ? widget->picker_maximum_minute_of_day : widget->range_maximum;
  details->increment = widget->range_step;
  details->checkable = role == PLAINROOT_UI_WIDGET_SWITCH || role == PLAINROOT_UI_WIDGET_CHECKBOX ||
      widget->toggle_icon_button || widget->selection_tile || widget->menu_item_check || widget->menu_item_radio ||
      (role == PLAINROOT_UI_WIDGET_CHIP && widget->chip_type == PLAINROOT_UI_CHIP_FILTER);
  details->expandable = role == PLAINROOT_UI_WIDGET_DROPDOWN || role == PLAINROOT_UI_WIDGET_DISCLOSURE ||
      role == PLAINROOT_UI_WIDGET_SPLIT_BUTTON || widget->menu_submenu;
  if (role == PLAINROOT_UI_WIDGET_TREE_ITEM && widget->tree_owner && widget->tree_owner->tree_state) {
    const auto &nodes = widget->tree_owner->tree_state->nodes;
    auto position = nodes.find(widget->tree_node_id);
    details->expandable = position != nodes.end() && position->second.can_have_children;
  }
  return PLAINROOT_UI_RESULT_OK;
}

namespace {
bool same_text_span(const plainroot_ui_accessible_text_span_v1 &a,
                    const plainroot_ui_accessible_text_span_v1 &b) {
  return a.start_byte == b.start_byte && a.end_byte == b.end_byte &&
      a.bounds.x == b.bounds.x && a.bounds.y == b.bounds.y &&
      a.bounds.width == b.bounds.width && a.bounds.height == b.bounds.height;
}

bool valid_text_spans(std::string_view text,
                      std::span<const plainroot_ui_accessible_text_span_v1> spans) {
  const auto boundary = [&](size_t offset) {
    return offset == text.size() || !U8_IS_TRAIL(text[offset]);
  };
  size_t previous_end = 0;
  for (const auto &span : spans) {
    const auto &rect = span.bounds;
    if (span.start_byte < previous_end || span.start_byte >= span.end_byte ||
        span.end_byte > text.size() || !boundary(span.start_byte) || !boundary(span.end_byte) ||
        rect.struct_size < sizeof(rect) || !std::isfinite(rect.x) || !std::isfinite(rect.y) ||
        !std::isfinite(rect.x + rect.width) || !std::isfinite(rect.y + rect.height) ||
        rect.width <= 0 || rect.height <= 0)
      return false;
    previous_end = span.end_byte;
  }
  return true;
}
}  // namespace

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_accessible_text_v1(
    plainroot_ui_widget *widget, const char *text_utf8, uint32_t text_length,
    uint32_t caret_byte) {
  return plainroot_ui_widget_set_accessible_text_geometry_v1(
      widget, text_utf8, text_length, caret_byte, nullptr, 0);
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_accessible_text_geometry_v1(
    plainroot_ui_widget *widget, const char *text_utf8, uint32_t text_length,
    uint32_t caret_byte, const plainroot_ui_accessible_text_span_v1 *spans, size_t span_count) {
  using namespace plainroot::ui::widgets;
  if (!widget || widget->role != PLAINROOT_UI_WIDGET_CONTAINER ||
      (text_utf8 && !widget->render_callback) || widget->pending_destroy ||
      !owns_widget(widget->owner, widget) || caret_byte > text_length ||
      text_length > INT32_MAX || (!text_utf8 && text_length) ||
      (!spans && span_count) || span_count > text_length)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto &current_spans = widget->accessible_text_spans;
  if (!text_utf8) {
    if (!widget->accessible_text) return PLAINROOT_UI_RESULT_OK;
    widget->accessible_text.reset();
    current_spans.clear();
  } else {
    const std::string_view text(text_utf8, text_length);
    const std::span<const plainroot_ui_accessible_text_span_v1> geometry(spans, span_count);
    const bool same_text = widget->accessible_text && *widget->accessible_text == text;
    if (!valid_text_spans(text, geometry)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    const bool same_spans = std::equal(current_spans.begin(), current_spans.end(),
                                      geometry.begin(), geometry.end(), same_text_span);
    if (same_text && same_spans && widget->accessible_text_caret == caret_byte)
      return PLAINROOT_UI_RESULT_OK;
    if ((caret_byte < text_length && U8_IS_TRAIL(text[caret_byte])) ||
        (!same_text && text.find('\0') != text.npos))
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    if (!same_text) {
      UErrorCode error = U_ZERO_ERROR;
      u_strFromUTF8(nullptr, 0, nullptr, text.data(), static_cast<int32_t>(text.size()), &error);
      if (U_FAILURE(error) && error != U_BUFFER_OVERFLOW_ERROR)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    }
    try {
      std::vector<plainroot_ui_accessible_text_span_v1> next_spans;
      if (!same_spans && !geometry.empty())
        next_spans.assign(geometry.begin(), geometry.end());
      if (!same_text) widget->accessible_text = std::string(text);
      if (!same_spans) current_spans.swap(next_spans);
    } catch (const std::bad_alloc &) {
      return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
    } catch (const std::length_error &) {
      return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
    }
  }
  widget->accessible_text_caret = caret_byte;
  queue_accessibility_change_internal(widget->owner, widget->accessibility_id,
                                     PLAINROOT_UI_ACCESSIBILITY_CHANGE_VALUE);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_accessible_text_geometry_v1(
    const plainroot_ui_widget *widget, const plainroot_ui_accessible_text_span_v1 **spans,
    size_t *span_count) {
  using namespace plainroot::ui::widgets;
  if (!widget || !spans || !span_count || widget->pending_destroy ||
      !owns_widget(widget->owner, widget)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    if (widget->role == PLAINROOT_UI_WIDGET_RICH_TEXT)
      widget->accessible_text_spans = rich_text_accessible_spans_internal(widget);
    else if (widget->role == PLAINROOT_UI_WIDGET_TEXT_FIELD ||
             widget->role == PLAINROOT_UI_WIDGET_TEXT_AREA)
      widget->accessible_text_spans = editable_text_accessible_spans_internal(widget);
  } catch (const std::bad_alloc &) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (const std::length_error &) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  }
  const auto &geometry = widget->accessible_text_spans;
  *spans = geometry.empty() ? nullptr : geometry.data();
  *span_count = geometry.size();
  return PLAINROOT_UI_RESULT_OK;
}

void plainroot::ui::widgets::bind_accessibility_domain() {
  if (!plainroot_i18n_language_tag_v1()) return;
  // An uninstalled workspace has one Meson locale root per library/application.
  // Discover our own catalogs alongside the loaded library in that case.
  Dl_info location{};
  std::error_code error;
  std::filesystem::path root;
  if (dladdr(reinterpret_cast<const void *>(plainroot_ui_context_accessible_surface_v1), &location) &&
      location.dli_fname) {
    auto directory = std::filesystem::absolute(location.dli_fname, error).parent_path();
    if (!error && std::filesystem::exists(directory / "meson-private/coredata.dat", error))
      root = directory / "po";
  }
  plainroot_i18n_bind_domain_v1("plainroot-ui", root.empty() ? nullptr : root.c_str(),
                                nullptr, 0);
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_accessible_select_text_v1(
    plainroot_ui_widget *widget, size_t anchor, size_t caret) {
  if (!widget || (widget->role != PLAINROOT_UI_WIDGET_TEXT_AREA &&
      widget->role != PLAINROOT_UI_WIDGET_TEXT_FIELD) || widget->field_mode == 2)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto boundary = [&](size_t byte) {
    return byte == widget->text.size() || (byte < widget->text.size() &&
        (static_cast<unsigned char>(widget->text[byte]) & 0xc0) != 0x80);
  };
  if (!boundary(anchor) || !boundary(caret)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto result = plainroot_ui_widget_accessibility_perform_action_v1(
      widget, PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  if (widget->role == PLAINROOT_UI_WIDGET_TEXT_AREA)
    return plainroot_ui_text_area_set_selection_v1(widget, anchor, caret);
  widget->selection_anchor = anchor;
  widget->cursor = caret;
  plainroot::ui::widgets::mark_dirty(widget->owner);
  return PLAINROOT_UI_RESULT_OK;
}

namespace {
void intersect(plainroot_ui_rect_v1 &rect, const plainroot_ui_rect_v1 &clip) {
  const float right = std::min(rect.x + rect.width, clip.x + clip.width);
  const float bottom = std::min(rect.y + rect.height, clip.y + clip.height);
  rect.x = std::max(rect.x, clip.x);
  rect.y = std::max(rect.y, clip.y);
  rect.width = std::max(0.0F, right - rect.x);
  rect.height = std::max(0.0F, bottom - rect.y);
}
}

namespace plainroot::ui::widgets {
AccessibleGeometry accessible_geometry(const plainroot_ui_widget *widget, plainroot_ui_rect_v1 bounds,
                                       const plainroot_ui_rect_v1 *local_clip) {
  auto visible = bounds;
  if (local_clip) intersect(visible, *local_clip);
  bool present = widget->presence_visible && widget->style_opacity > 0;
  auto *ctx = widget->owner;
  for (auto *child = widget; child->parent; child = child->parent) {
    const auto *parent = child->parent;
    present = present && parent->presence_visible;
    if (parent->role == PLAINROOT_UI_WIDGET_DROPDOWN || parent->role == PLAINROOT_UI_WIDGET_MENU) {
      // Overlay rows are staged in window coordinates and drawn over the
      // underlying tree, including the scroll area that holds the trigger.
      present = present && (parent->dropdown_open || parent->menu_open);
      intersect(visible, parent->viewport_bounds);
      break;
    }
    if (parent->role == PLAINROOT_UI_WIDGET_SCROLL_AREA) {
      scroll_project_rect_internal(parent, bounds);
      scroll_project_rect_internal(parent, visible);
      intersect(visible, parent->viewport_bounds);
    }
    const bool tab_header = parent->role == PLAINROOT_UI_WIDGET_TABS && child == widget;
    if (!tab_header && (parent->role == PLAINROOT_UI_WIDGET_TABS ||
                        parent->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER)) {
      present = present && parent->active_index < parent->children.size() &&
                parent->children[parent->active_index] == child;
      if (parent->view_transition_animating) {
        auto clip = parent->bounds;
        if (parent->role == PLAINROOT_UI_WIDGET_TABS) {
          const float header = std::min(clip.height, tabs_header_height_internal(parent));
          clip.y += header;
          clip.height -= header;
        }
        intersect(visible, clip);
      }
    }
    if (parent->role == PLAINROOT_UI_WIDGET_DISCLOSURE && !parent->expanded &&
        child != parent->disclosure_header_action) present = false;
    if (parent->presence_transition_animating || parent->style_opacity < 1.0F) {
      intersect(visible, parent->bounds);
    }
    present = present && parent->style_opacity > 0;
  }
  if (ctx->root) intersect(visible, ctx->root->bounds);
  return {bounds, present && ctx->root && ctx->has_layout &&
                  visible.width > 0 && visible.height > 0, visible};
}

AccessibleGeometry accessible_widget_geometry(const plainroot_ui_widget *widget) {
  if (widget->role == PLAINROOT_UI_WIDGET_TAB && widget->parent &&
      widget->parent->role == PLAINROOT_UI_WIDGET_TABS) {
    auto &tabs = widget->parent->children;
    auto it = std::find(tabs.begin(), tabs.end(), widget);
    return accessible_geometry(widget, tab_header_bounds_internal(widget->parent, it - tabs.begin()));
  }
  if (widget->role == PLAINROOT_UI_WIDGET_TREE_ITEM)
    for (auto *child : widget->children)
      if (child->role == PLAINROOT_UI_WIDGET_TREE_ROW)
        return accessible_geometry(child, child->bounds);
  return accessible_geometry(widget, widget->bounds);
}

void accessible_part_geometry(const plainroot_ui_widget *widget, plainroot_ui_accessible_part_v1 &part) {
  auto geometry = accessible_geometry(widget, part.bounds, &widget->bounds);
  part.bounds = geometry.bounds;
  if (geometry.showing) part.state |= PLAINROOT_UI_WIDGET_STATE_SHOWING;
  else part.state &= ~PLAINROOT_UI_WIDGET_STATE_SHOWING;
}
}
extern "C" plainroot_ui_result_v1 plainroot_ui_widget_accessible_bounds_v1(
    const plainroot_ui_widget *widget, plainroot_ui_rect_v1 *bounds) {
  if (!widget || !bounds || bounds->struct_size < sizeof(*bounds))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (!widget->owner->has_layout) return PLAINROOT_UI_RESULT_INSUFFICIENT_SPACE;
  auto size = bounds->struct_size;
  *bounds = plainroot::ui::widgets::accessible_widget_geometry(widget).bounds;
  bounds->struct_size = size;
  return PLAINROOT_UI_RESULT_OK;
}
extern "C" plainroot_ui_result_v1 plainroot_ui_widget_visit_accessible_parts_v1(
    const plainroot_ui_widget *widget, plainroot_ui_accessible_part_fn visit, void *data) {
  if (!widget || !visit) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  using namespace plainroot::ui::widgets;
  try {
    plainroot_ui_accessible_part_v1 part{};
    part.struct_size = sizeof(part);
    part.state = PLAINROOT_UI_WIDGET_STATE_ENABLED;
    if (widget->role == PLAINROOT_UI_WIDGET_TABLE) {
      const auto columns = widget->table_columns.size();
      for (size_t row = 0; row <= widget->table_rows.size(); ++row) {
        for (size_t col = 0; col < columns; ++col) {
          part.role = row == 0 ? PLAINROOT_UI_ACCESSIBLE_TABLE_HEADER : PLAINROOT_UI_ACCESSIBLE_TABLE_CELL;
          part.key = 1 + row * columns + col;
          part.row = row == 0 ? 0 : row - 1;
          part.column = col;
          part.actionable = !row && widget->table_sort_changed;
          part.state = PLAINROOT_UI_WIDGET_STATE_ENABLED;
          if (part.actionable && table_header_has_keyboard_focus_internal(widget, col))
            part.state |= PLAINROOT_UI_WIDGET_STATE_FOCUSED;
          const auto &text = row ? widget->table_rows[row - 1].cells[col].text : widget->table_columns[col].header.text;
          part.name_utf8 = text.data();
          part.name_length = text.size();
          auto rect = table_column_bounds_internal(widget, col);
          rect.y += row * (rect.height + 1);
          part.bounds = rect;
          accessible_part_geometry(widget, part);
          visit(data, &part);
        }
      }
    } else if (widget->role == PLAINROOT_UI_WIDGET_RICH_TEXT) {
      const auto &runs = widget->rich_text_runs;
      std::unordered_map<size_t, AccessibleGeometry> links;
      for (size_t n = 0; n < widget->paragraph_metrics.fragment_count; ++n) {
        size_t link;
        if (!rich_text_link_fragment_internal(widget, n, link, part.bounds)) continue;
        accessible_part_geometry(widget, part);
        const auto& bounds = part.bounds;
        if (bounds.width <= 0 || bounds.height <= 0) continue;
        auto [entry, first] = links.try_emplace(link, AccessibleGeometry{bounds, false});
        auto& extent = entry->second.bounds;
        if (!first) {
          const float right = std::max(extent.x + extent.width, bounds.x + bounds.width);
          const float bottom = std::max(extent.y + extent.height, bounds.y + bounds.height);
          extent.x = std::min(extent.x, bounds.x);
          extent.y = std::min(extent.y, bounds.y);
          extent.width = right - extent.x;
          extent.height = bottom - extent.y;
        }
        entry->second.showing |= (part.state & PLAINROOT_UI_WIDGET_STATE_SHOWING) != 0;
      }
      for (size_t i = 0; i < runs.size(); ++i) {
        const auto &run = runs[i];
        if (run.link_start != i || !run.activated) continue;
        size_t after = i + 1;
        while (after < runs.size() && runs[after].link_start == i) ++after;
        auto end = after == runs.size() ? widget->text.size() : runs[after].text_offset;
        part.role = PLAINROOT_UI_ACCESSIBLE_LINK;
        part.key = i + 1;
        part.actionable = true;
        part.name_utf8 = widget->text.data() + run.text_offset;
        part.name_length = end - run.text_offset;
        part.state = PLAINROOT_UI_WIDGET_STATE_ENABLED;
        part.bounds = {sizeof(part.bounds), 0, 0, 0, 0};
        if (const auto link = links.find(i); link != links.end()) {
          part.bounds = link->second.bounds;
          if (link->second.showing) part.state |= PLAINROOT_UI_WIDGET_STATE_SHOWING;
        }
        if (widget->owner->focused == widget && widget->owner->focused_link_run == i)
          part.state |= PLAINROOT_UI_WIDGET_STATE_FOCUSED;
        if (!part.name_length) { part.name_utf8 = run.link_uri.data(); part.name_length = run.link_uri.size(); }
        visit(data, &part);
      }
    } else if (widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER) {
      return visit_accessible_dates(widget, visit, data);
    }
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc &) { return PLAINROOT_UI_RESULT_OUT_OF_MEMORY; }
  catch (...) { return PLAINROOT_UI_RESULT_INTERNAL_ERROR; }
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_activate_accessible_part_v1(
    plainroot_ui_widget *widget, uint64_t key) {
  if (!widget || !key) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  using namespace plainroot::ui::widgets;
  auto result = plainroot_ui_widget_accessibility_perform_action_v1(widget, PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  context_operation_scope operation(widget->owner);
  if (widget->role == PLAINROOT_UI_WIDGET_RICH_TEXT) {
    if (key > widget->rich_text_runs.size() || widget->rich_text_runs[key - 1].link_start != key - 1)
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    widget->owner->focused_link_run = key - 1;
    return rich_text_activate_link_internal(widget, key - 1) ? PLAINROOT_UI_RESULT_OK : PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER)
    return activate_accessible_date(widget, key);
  if (widget->role == PLAINROOT_UI_WIDGET_TABLE && widget->table_sort_changed && key <= widget->table_columns.size()) {
    widget->table_keyboard_column = key - 1;
    plainroot_ui_event_v1 event{sizeof(event), PLAINROOT_UI_EVENT_KEY_DOWN, PLAINROOT_UI_KEY_SPACE, 0, 0, 0};
    table_handle_input_internal(widget->owner, widget, &event);
    event.type = PLAINROOT_UI_EVENT_KEY_UP;
    table_handle_input_internal(widget->owner, widget, &event);
    return PLAINROOT_UI_RESULT_OK;
  }
  return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_accessible_value_v1(
    plainroot_ui_widget *widget, double value) {
  if (!widget || !std::isfinite(value)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const auto role = widget->role;
  if (role != PLAINROOT_UI_WIDGET_SLIDER && role != PLAINROOT_UI_WIDGET_NUMBER_STEPPER &&
      role != PLAINROOT_UI_WIDGET_TIME_PICKER) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto result = plainroot_ui_widget_accessibility_perform_action_v1(widget, PLAINROOT_UI_ACCESSIBILITY_ACTION_FOCUS);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  plainroot::ui::widgets::context_operation_scope operation(widget->owner);
  if (role == PLAINROOT_UI_WIDGET_SLIDER) return plainroot_ui_slider_set_value_v1(widget, value);
  if (role == PLAINROOT_UI_WIDGET_NUMBER_STEPPER) return plainroot_ui_number_stepper_set_value_v1(widget, value);
  return plainroot::ui::widgets::set_accessible_time(widget, value);
}
