#include "widgets_internal.hpp"

#include <algorithm>
#include <cmath>

namespace {

bool emit_rectangle(lattice_render_command_list_v2* commands,
                    const lattice_ui_theme_v1& theme, uint32_t color_role,
                    const lattice_ui_rect_v1& bounds, float radius) {
  lattice_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = LATTICE_RENDER_COMMAND_RECTANGLE;
  std::copy(theme.colors[color_role], theme.colors[color_role] + 4,
            command.base.color);
  command.base.x = bounds.x;
  command.base.y = bounds.y;
  command.base.width = bounds.width;
  command.base.height = bounds.height;
  command.base.corner_radius = radius;
  return lattice_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_scrim(lattice_render_command_list_v2* commands,
                const lattice_ui_rect_v1& bounds) {
  lattice_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = LATTICE_RENDER_COMMAND_RECTANGLE;
  command.base.color[0] = 0.0F;
  command.base.color[1] = 0.0F;
  command.base.color[2] = 0.0F;
  command.base.color[3] = 0.58F;
  command.base.x = bounds.x;
  command.base.y = bounds.y;
  command.base.width = bounds.width;
  command.base.height = bounds.height;
  return lattice_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_text_at(lattice_ui_context* context,
                  lattice_render_command_list_v2* commands,
                  lattice_render_text_layout* layout,
                  const lattice_render_text_metrics_v1& metrics,
                  uint32_t color_role, float x, float top) {
  if (layout == nullptr) return true;
  lattice_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = LATTICE_RENDER_COMMAND_TEXT_LAYOUT;
  std::copy(context->theme.colors[color_role],
            context->theme.colors[color_role] + 4, command.base.color);
  command.base.x = x;
  command.base.y = top + metrics.ascent;
  command.layout = layout;
  return lattice_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_text_layout(lattice_ui_context* context, lattice_ui_widget* widget,
                      lattice_render_command_list_v2* commands,
                      uint32_t color_role,
                      lattice_render_text_layout* layout,
                      const lattice_render_text_metrics_v1& metrics,
                      float x_offset = 0.0F) {
  if (layout == nullptr) return true;
  lattice_render_command_v2 command{};
  command.struct_size = sizeof(command);
  command.base.struct_size = sizeof(command.base);
  command.base.type = LATTICE_RENDER_COMMAND_TEXT_LAYOUT;
  std::copy(context->theme.colors[color_role],
            context->theme.colors[color_role] + 4, command.base.color);
  const float advance = metrics.advance_x;
  command.base.x = widget->bounds.x + x_offset;
  if (context->text_direction == LATTICE_UI_TEXT_RTL)
    command.base.x += std::max(0.0F, widget->bounds.width - advance);
  const float text_height = metrics.ascent + metrics.descent;
  command.base.y = widget->bounds.y +
                   (widget->bounds.height - text_height) * 0.5F +
                   metrics.ascent;
  command.layout = layout;
  return lattice_render_command_list_v2_emit(commands, &command) != 0;
}

bool emit_text(lattice_ui_context* context, lattice_ui_widget* widget,
               lattice_render_command_list_v2* commands, uint32_t color_role,
               float x_offset = 0.0F) {
  return emit_text_layout(context, widget, commands, color_role,
                          widget->text_layout, widget->text_metrics,
                          x_offset);
}

float text_position_x(const lattice_ui_widget* widget, size_t position) {
  const size_t count =
      lattice_render_text_layout_glyph_count(widget->text_layout);
  float right_edge = 0.0F;
  float next_x = widget->text_metrics.advance_x;
  bool found_next = false;
  for (size_t index = 0; index < count; ++index) {
    lattice_render_text_glyph_v1 glyph{};
    glyph.struct_size = sizeof(glyph);
    if (!lattice_render_text_layout_glyph_v1(widget->text_layout, index,
                                              &glyph))
      continue;
    right_edge = std::max(right_edge, glyph.x + glyph.advance_x);
    if (glyph.cluster >= position &&
        (!found_next || glyph.x < next_x)) {
      next_x = glyph.x;
      found_next = true;
    }
  }
  if (found_next) return next_x;
  return right_edge;
}

bool emit_widget(lattice_ui_context* context, lattice_ui_widget* widget,
                 lattice_render_command_list_v2* commands) {
  if (widget->role == LATTICE_UI_WIDGET_BUTTON) {
  if (context->focused == widget) {
      const float outer = context->theme.focus_width;
      if (!emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_FOCUS,
                          widget->bounds, context->theme.control_radius))
        return false;
      lattice_ui_rect_v1 inner = widget->bounds;
      inner.x += outer;
      inner.y += outer;
      inner.width = std::max(0.0F, inner.width - 2.0F * outer);
      inner.height = std::max(0.0F, inner.height - 2.0F * outer);
      if (!emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_ACCENT,
                          inner,
                          std::max(0.0F, context->theme.control_radius - outer)))
        return false;
    } else if (!emit_rectangle(commands, context->theme,
                               LATTICE_UI_COLOR_ACCENT, widget->bounds,
                               context->theme.control_radius)) {
      return false;
    }
    if (!emit_text(context, widget, commands, LATTICE_UI_COLOR_ON_ACCENT))
      return false;
  } else if (widget->role == LATTICE_UI_WIDGET_LABEL) {
    if (!emit_text(context, widget, commands, widget->color_role)) return false;
  } else if (widget->role == LATTICE_UI_WIDGET_TEXT_FIELD) {
    const float outline = context->focused == widget ? context->theme.focus_width : 0.0F;
    if (outline > 0.0F &&
        !emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_FOCUS,
                        widget->bounds, context->theme.control_radius))
      return false;
    lattice_ui_rect_v1 field = widget->bounds;
    field.x += outline;
    field.y += outline;
    field.width = std::max(0.0F, field.width - 2.0F * outline);
    field.height = std::max(0.0F, field.height - 2.0F * outline);
    if (!emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_SURFACE_VARIANT,
                        field, std::max(0.0F, context->theme.control_radius - outline)))
      return false;
    const float inset = context->theme.spacing * 0.6F;
    if (!widget->text.empty() &&
        widget->owner->text_direction == LATTICE_UI_TEXT_LTR &&
        widget->cursor != widget->selection_anchor) {
      const float first = text_position_x(
          widget, std::min(widget->cursor, widget->selection_anchor));
      const float last = text_position_x(
          widget, std::max(widget->cursor, widget->selection_anchor));
      lattice_ui_rect_v1 selection{};
      selection.struct_size = sizeof(selection);
      selection.x = widget->bounds.x + inset + std::min(first, last);
      selection.y = field.y;
      selection.width = std::max(1.0F, std::abs(last - first));
      selection.height = std::max(0.0F, field.height - 2.0F * outline);
      if (!emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_ACCENT,
                          selection, 0.0F))
        return false;
    }
    if (widget->text.empty()) {
      if (!emit_text_layout(context, widget, commands,
                            LATTICE_UI_COLOR_TEXT_SECONDARY,
                            widget->placeholder_layout,
                            widget->placeholder_metrics, inset))
        return false;
    } else if (!emit_text(context, widget, commands,
                          LATTICE_UI_COLOR_TEXT_PRIMARY, inset)) {
      return false;
    }
    if (context->focused == widget &&
        widget->cursor == widget->selection_anchor &&
        context->text_direction == LATTICE_UI_TEXT_LTR) {
      const float x = widget->bounds.x + inset +
                      text_position_x(widget, widget->cursor);
      lattice_ui_rect_v1 caret{};
      caret.struct_size = sizeof(caret);
      caret.x = x;
      caret.y = field.y;
      caret.width = std::max(1.0F, context->theme.focus_width);
      caret.height = std::max(0.0F, field.height - 2.0F * outline);
      if (!emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_FOCUS,
                          caret, 0.0F))
        return false;
    }
  } else if (widget->role == LATTICE_UI_WIDGET_TEXT_AREA) {
    const float outline = context->focused == widget ? context->theme.focus_width : 0.0F;
    if (outline > 0.0F &&
        !emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_FOCUS,
                        widget->bounds, context->theme.control_radius))
      return false;
    lattice_ui_rect_v1 area = widget->bounds;
    area.x += outline;
    area.y += outline;
    area.width = std::max(0.0F, area.width - 2.0F * outline);
    area.height = std::max(0.0F, area.height - 2.0F * outline);
    if (!emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_SURFACE_VARIANT,
                        area, std::max(0.0F, context->theme.control_radius - outline)))
      return false;
    const float inset = context->theme.spacing * 0.6F;
    const auto& first = widget->text_lines.front();
    const float line_height = std::max(
        1.0F, first.metrics.ascent + first.metrics.descent + first.metrics.line_gap);
    const size_t selection_start =
        std::min(widget->cursor, widget->selection_anchor);
    const size_t selection_end =
        std::max(widget->cursor, widget->selection_anchor);
    const size_t first_line = widget->first_visible_line;
    const size_t last_line = std::min(
        widget->text_lines.size(),
        first_line + std::max<size_t>(1, widget->visible_lines));
    for (size_t index = first_line; index < last_line; ++index) {
      const auto& line = widget->text_lines[index];
      const float top = area.y + inset +
                        static_cast<float>(index - first_line) * line_height;
      float x = area.x + inset;
      if (context->text_direction == LATTICE_UI_TEXT_RTL)
        x += std::max(0.0F, area.width - 2.0F * inset - line.metrics.advance_x);
      const size_t line_end = line.start + line.length;
      const size_t selected_begin = std::max(selection_start, line.start);
      const size_t selected_end = std::min(selection_end, line_end);
      if (selected_begin < selected_end &&
          context->text_direction == LATTICE_UI_TEXT_LTR) {
        const auto position_x = [&](size_t byte_offset) {
          const size_t local = byte_offset - line.start;
          const size_t glyph_count =
              lattice_render_text_layout_glyph_count(line.layout);
          float right_edge = 0.0F;
          float next_x = line.metrics.advance_x;
          bool found = false;
          for (size_t glyph_index = 0; glyph_index < glyph_count;
               ++glyph_index) {
            lattice_render_text_glyph_v1 glyph{};
            glyph.struct_size = sizeof(glyph);
            if (!lattice_render_text_layout_glyph_v1(line.layout, glyph_index,
                                                      &glyph))
              continue;
            right_edge = std::max(right_edge, glyph.x + glyph.advance_x);
            if (glyph.cluster >= local && (!found || glyph.x < next_x)) {
              next_x = glyph.x;
              found = true;
            }
          }
          return found ? next_x : right_edge;
        };
        const float begin_x = position_x(selected_begin);
        const float end_x = position_x(selected_end);
        lattice_ui_rect_v1 selection{};
        selection.struct_size = sizeof(selection);
        selection.x = x + std::min(begin_x, end_x);
        selection.y = top;
        selection.width = std::max(1.0F, std::abs(end_x - begin_x));
        selection.height = line_height;
        if (!emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_ACCENT,
                            selection, 0.0F))
          return false;
      }
      if (widget->text.empty() && index == 0 &&
          widget->placeholder_layout != nullptr) {
        if (!emit_text_at(context, commands, widget->placeholder_layout,
                          widget->placeholder_metrics,
                          LATTICE_UI_COLOR_TEXT_SECONDARY, x, top))
          return false;
      } else if (!emit_text_at(context, commands, line.layout, line.metrics,
                               LATTICE_UI_COLOR_TEXT_PRIMARY, x, top)) {
        return false;
      }
      if (context->focused == widget && widget->cursor == widget->selection_anchor &&
          widget->cursor >= line.start && widget->cursor <= line_end &&
          context->text_direction == LATTICE_UI_TEXT_LTR) {
        const size_t local = widget->cursor - line.start;
        float caret_offset = line.metrics.advance_x;
        const size_t glyph_count =
            lattice_render_text_layout_glyph_count(line.layout);
        for (size_t glyph_index = 0; glyph_index < glyph_count; ++glyph_index) {
          lattice_render_text_glyph_v1 glyph{};
          glyph.struct_size = sizeof(glyph);
          if (lattice_render_text_layout_glyph_v1(line.layout, glyph_index,
                                                   &glyph) &&
              glyph.cluster >= local)
            caret_offset = std::min(caret_offset, glyph.x);
        }
        lattice_ui_rect_v1 caret{};
        caret.struct_size = sizeof(caret);
        caret.x = x + caret_offset;
        caret.y = top;
        caret.width = std::max(1.0F, context->theme.focus_width);
        caret.height = line_height;
        if (!emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_FOCUS,
                            caret, 0.0F))
          return false;
      }
    }
  } else if (widget->role == LATTICE_UI_WIDGET_CHECKBOX ||
             widget->role == LATTICE_UI_WIDGET_RADIO_BUTTON) {
    const float side = std::max(12.0F, context->theme.control_radius * 3.0F);
    const float y = widget->bounds.y +
                    std::max(0.0F, (widget->bounds.height - side) * 0.5F);
    lattice_ui_rect_v1 indicator{};
    indicator.struct_size = sizeof(indicator);
    indicator.x = widget->bounds.x;
    indicator.y = y;
    indicator.width = side;
    indicator.height = side;
    const bool radio = widget->role == LATTICE_UI_WIDGET_RADIO_BUTTON;
    if (context->focused == widget) {
      lattice_ui_rect_v1 focus = indicator;
      const float outer = context->theme.focus_width;
      focus.x -= outer;
      focus.y -= outer;
      focus.width += 2.0F * outer;
      focus.height += 2.0F * outer;
      if (!emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_FOCUS,
                          focus, radio ? (side + 2.0F * outer) * 0.5F
                                       : context->theme.control_radius))
        return false;
    }
    const bool selected = radio
        ? widget->parent != nullptr && widget->parent->has_selected_value &&
              widget->parent->selected_value == widget->radio_value
        : widget->checked;
    const uint32_t role = selected ? LATTICE_UI_COLOR_ACCENT
                                   : LATTICE_UI_COLOR_SURFACE_VARIANT;
    if (!emit_rectangle(commands, context->theme, role, indicator,
                        radio ? side * 0.5F : context->theme.control_radius))
      return false;
    if (selected) {
      indicator.x += side * 0.28F;
      indicator.y += side * 0.28F;
      indicator.width = side * 0.44F;
      indicator.height = side * 0.44F;
      if (!emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_ON_ACCENT,
                          indicator, radio ? side * 0.22F : 1.0F))
        return false;
    }
    if (!emit_text(context, widget, commands, LATTICE_UI_COLOR_TEXT_PRIMARY,
                   side + context->theme.spacing * 0.6F))
      return false;
  }
  for (auto* child : widget->children)
    if (!emit_widget(context, child, commands)) return false;
  return true;
}

}  // namespace

extern "C" lattice_ui_result_v1 lattice_ui_context_emit_v1(
    lattice_ui_context* context, lattice_render_command_list_v2* commands) {
  if (context == nullptr || commands == nullptr || context->root == nullptr)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  if (!context->laid_out) return LATTICE_UI_RESULT_INSUFFICIENT_SPACE;
  try {
    if (!emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_CANVAS,
                        context->root->bounds, 0.0F) ||
        !emit_widget(context, context->root, commands))
      return LATTICE_UI_RESULT_RENDER_ERROR;
    if (context->modal_root != nullptr &&
        (!emit_scrim(commands, context->root->bounds) ||
         !emit_rectangle(commands, context->theme, LATTICE_UI_COLOR_SURFACE,
                         context->modal_panel_bounds,
                         context->theme.control_radius) ||
         !emit_widget(context, context->modal_root, commands)))
      return LATTICE_UI_RESULT_RENDER_ERROR;
    return LATTICE_UI_RESULT_OK;
  } catch (...) {
    return LATTICE_UI_RESULT_INTERNAL_ERROR;
  }
}
