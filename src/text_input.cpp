#include "widget_custom_input_internal.hpp"
#include "widget_text_area_internal.hpp"
#include "widgets_internal.hpp"
#include <plainroot/ui/text_input.h>
#include <unicode/utf8.h>

#include <algorithm>
#include <cstring>

namespace {
using namespace plainroot::ui::widgets;
bool builtin(const plainroot_ui_widget *w) {
  return w->role == PLAINROOT_UI_WIDGET_TEXT_FIELD || w->role == PLAINROOT_UI_WIDGET_TEXT_AREA;
}
plainroot_ui_widget *target(plainroot_ui_context *ctx) {
  auto *w = ctx->focused;
  if (!w || ctx->open_menu || ctx->open_dropdown || (!builtin(w) && !w->text_input_callback))
    return nullptr;
  bool in_modal = ctx->modal_root == nullptr;
  for (auto *ancestor = w; ancestor; ancestor = ancestor->parent) {
    if (!ancestor->enabled || ancestor->pending_destroy || !ancestor->presence_visible) return nullptr;
    if (ancestor == ctx->modal_root) in_modal = true;
  }
  return in_modal ? w : nullptr;
}
bool boundary(std::string_view s, size_t at) {
  return at <= s.size() && (at == s.size() || !U8_IS_TRAIL(s[at]));
}
bool valid(std::string_view s) {
  if (s.size() > INT32_MAX) return false;
  int32_t i = 0, size = static_cast<int32_t>(s.size());
  while (i < size) {
    UChar32 ch;
    U8_NEXT(s.data(), i, size, ch);
    if (ch < 0) return false;
  }
  return true;
}
}
extern "C" void plainroot_ui_context_clear_preedit_v1(plainroot_ui_context *ctx) {
  if (!ctx || !ctx->preedit_field) return;
  ctx->preedit_field = 0;
  ctx->preedit_layout.reset();
  mark_dirty(ctx);
}
extern "C" plainroot_ui_result_v1 plainroot_ui_context_get_text_input_v1(
    plainroot_ui_context *ctx, plainroot_ui_text_input_state_v1 *out) {
  if (!ctx || !out || out->struct_size < sizeof(*out)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *out = {};
  out->struct_size = sizeof(*out);
  auto *w = target(ctx);
  if (ctx->preedit_field && (!w || w->accessibility_id != ctx->preedit_field))
    plainroot_ui_context_clear_preedit_v1(ctx);
  if (!w) return PLAINROOT_UI_RESULT_OK;
  out->field_id = w->accessibility_id;
  out->password = w->field_mode == 2;
  out->multiline = w->role == PLAINROOT_UI_WIDGET_TEXT_AREA;
  out->caret = w->bounds;
  plainroot_ui_widget_visual_bounds_v1(w, &out->caret);
  if (w->accessibility_id == ctx->ime_caret_field) {
    const float sx = w->bounds.width > 0 ? out->caret.width / w->bounds.width : 1;
    const float sy = w->bounds.height > 0 ? out->caret.height / w->bounds.height : 1;
    out->caret.x += (ctx->ime_caret.x - w->bounds.x) * sx;
    out->caret.y += (ctx->ime_caret.y - w->bounds.y) * sy;
    out->caret.width = ctx->ime_caret.width * sx;
    out->caret.height = ctx->ime_caret.height * sy;
  }
  if (!builtin(w) || w->text_input_callback || out->password) return PLAINROOT_UI_RESULT_OK;
  const size_t lo = std::min(w->cursor, w->selection_anchor);
  const size_t hi = std::max(w->cursor, w->selection_anchor);
  if (hi - lo > 4000 || hi > w->text.size()) return PLAINROOT_UI_RESULT_OK;
  size_t start = lo - std::min(lo, (4000 - (hi - lo)) / 2);
  start = std::min(start, w->text.size() > 4000 ? w->text.size() - 4000 : 0);
  while (!boundary(w->text, start)) ++start;
  size_t end = std::min(start + 4000, w->text.size());
  while (!boundary(w->text, end)) --end;
  if (start > lo || end < hi || std::memchr(w->text.data() + start, 0, end - start)) return PLAINROOT_UI_RESULT_OK;
  std::memcpy(out->surrounding, w->text.data() + start, end - start);
  out->has_surrounding = 1;
  out->anchor = w->selection_anchor - start;
  out->cursor = w->cursor - start;
  return PLAINROOT_UI_RESULT_OK;
}
extern "C" plainroot_ui_result_v1 plainroot_ui_context_apply_text_edit_v1(
    plainroot_ui_context *ctx, const plainroot_ui_text_edit_v1 *edit) {
  if (!ctx || !edit || edit->struct_size < sizeof(*edit)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto *w = target(ctx);
  if (!w || w->accessibility_id != edit->field_id) return PLAINROOT_UI_RESULT_OK;
  context_operation_scope operation(ctx);
  try {
    const std::string_view commit = edit->commit ? edit->commit : "";
    const std::string_view preedit = edit->preedit ? edit->preedit : "";
    if (!valid(commit) || !valid(preedit)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    bool handled = false;
    if (w->text_input_callback) {
      if (edit->delete_before || edit->delete_after) return PLAINROOT_UI_RESULT_OK;
      if (edit->commit) {
        const auto result = dispatch_custom_text_input_internal(ctx, w, commit.data(), commit.size(), &handled);
        if (result != PLAINROOT_UI_RESULT_OK || target(ctx) != w) return result;
      }
    }
    if (!builtin(w)) return PLAINROOT_UI_RESULT_OK;
    const size_t lo = std::min(w->cursor, w->selection_anchor);
    const size_t hi = std::max(w->cursor, w->selection_anchor);
    if (hi > w->text.size() || edit->delete_before > lo ||
        edit->delete_after > w->text.size() - hi) return PLAINROOT_UI_RESULT_OK;
    const size_t first = lo - edit->delete_before, last = hi + edit->delete_after;
    if (!boundary(w->text, first) || !boundary(w->text, last)) return PLAINROOT_UI_RESULT_OK;
    const bool changed = !handled && (edit->commit || edit->delete_before || edit->delete_after);
    std::string next;
    if (changed) {
      next = w->text;
      if (edit->commit) {
        next.replace(first, last - first, commit);
      } else {
        next.erase(hi, edit->delete_after);
        next.erase(first, edit->delete_before);
      }
      if (w->max_bytes && next.size() > w->max_bytes) return PLAINROOT_UI_RESULT_OK;
    }
    auto begin = edit->cursor_begin, end = edit->cursor_end;
    if (begin < 0 || end < 0 || !boundary(preedit, begin) || !boundary(preedit, end))
      begin = end = -1;
    std::string masked;
    auto display = preedit;
    if (w->field_mode == 2 && !preedit.empty()) {
      for (size_t i = 0; i < preedit.size(); ++i) if (!U8_IS_TRAIL(preedit[i])) masked += "•";
      auto mask_offset = [&](int32_t offset) -> int32_t {
        if (offset < 0) return -1;
        return 3 * std::count_if(preedit.begin(), preedit.begin() + offset,
                                 [](char c) { return !U8_IS_TRAIL(c); });
      };
      begin = mask_offset(begin);
      end = mask_offset(end);
      display = masked;
    }
    plainroot_render_text_layout *layout = nullptr;
    plainroot_render_text_metrics_v1 metrics{};
    if (!display.empty()) {
      const auto result = make_text_layout(ctx, display, ctx->text_context, &layout, &metrics,
                                           text_direction_internal(w));
      if (result != PLAINROOT_UI_RESULT_OK) return result;
    }
    decltype(ctx->preedit_layout) owned(layout, plainroot_render_text_layout_destroy);
    if (changed) {
      const size_t cursor = edit->commit ? first + commit.size() : w->cursor - edit->delete_before;
      const size_t anchor = edit->commit ? cursor : w->selection_anchor - edit->delete_before;
      const auto result = w->role == PLAINROOT_UI_WIDGET_TEXT_AREA
          ? set_text_area_internal(w, std::move(next)) : set_widget_text_internal(w, next);
      if (result != PLAINROOT_UI_RESULT_OK) return result;
      w->cursor = cursor;
      w->selection_anchor = anchor;
      w->cursor_affinity = w->selection_anchor_affinity = PLAINROOT_RENDER_TEXT_CARET_AFFINITY_TRAILING;
      text_area_reset_preferred_x_internal(w);
      ensure_text_area_cursor_visible_internal(w);
    }
    if (ctx->preedit_field || layout || changed) mark_dirty(ctx);
    ctx->preedit_layout = std::move(owned);
    ctx->preedit_field = layout ? w->accessibility_id : 0;
    ctx->preedit_length = display.size();
    ctx->preedit_metrics = metrics;
    ctx->preedit_cursor_begin = begin;
    ctx->preedit_cursor_end = end;
    if (changed) notify_value_changed_internal(w);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc &) { return PLAINROOT_UI_RESULT_OUT_OF_MEMORY; }
  catch (...) { return PLAINROOT_UI_RESULT_INTERNAL_ERROR; }
}
