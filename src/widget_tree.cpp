#include "widgets_internal.hpp"
#include "accessibility_private.hpp"
#include "widget_rich_text_internal.hpp"
#include "widget_tree_view_internal.hpp"
#include "widget_text_area_visual_paragraph_worker.hpp"

#include <plainroot/ui/style.h>
#include <plainroot/i18n/i18n.h>
#include <cstring>

#include "geometry.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <new>
#include <utility>

namespace {

const plainroot_ui_widget* accessible_switcher_child(const plainroot_ui_widget* switcher) {
  if (switcher->active_index >= switcher->children.size()) return nullptr;
  const auto* child = switcher->children[switcher->active_index];
  if (!child->presence_visible || child->pending_destroy || child->accessibility_decorative)
    return nullptr;
  return child;
}

bool subtree_contains_widget(const plainroot_ui_widget* root,
                            const plainroot_ui_widget* candidate) noexcept {
  if (root == candidate) return true;
  if (root == nullptr) return false;
  for (const auto* child : root->children)
    if (subtree_contains_widget(child, candidate)) return true;
  for (const auto* menu : root->owned_menus)
    if (subtree_contains_widget(menu, candidate)) return true;
  return false;
}

bool modal_intersects_subtree(const plainroot_ui_context* context,
                              const plainroot_ui_widget* root) noexcept {
  return context->modal_root != nullptr &&
      (subtree_contains_widget(root, context->modal_root) ||
       subtree_contains_widget(context->modal_root, root));
}

void mark_destroy_subtree(plainroot_ui_widget* root) noexcept {
  if (root == nullptr) return;
  root->destroying = true;
  for (auto* child : root->children) mark_destroy_subtree(child);
  for (auto* menu : root->owned_menus) mark_destroy_subtree(menu);
}

void clear_if_destroyed(plainroot_ui_widget*& widget) noexcept {
  if (widget != nullptr && widget->destroying) widget = nullptr;
}

void destroy_subtree_now(plainroot_ui_context* context,
                         plainroot_ui_widget* root) noexcept {
  if (context == nullptr || root == nullptr ||
      modal_intersects_subtree(context, root))
    return;

  const uint64_t removed_node_id = root->accessibility_id;
  // Other queued subtrees retain their nodes until their own detach pass.
  mark_destroy_subtree(root);
  const auto destroyed = [](const plainroot_ui_widget* widget) {
    return widget != nullptr && widget->destroying;
  };

  for (auto& owned : context->widgets) {
    auto* widget = owned.get();
    if (destroyed(widget->responsive_saved_focus))
      widget->responsive_saved_focus = nullptr;
    if (!widget->responsive_view_enabled) continue;
    if (destroyed(widget->responsive_default_branch))
      widget->responsive_default_branch = nullptr;
    widget->responsive_rules.erase(
        std::remove_if(widget->responsive_rules.begin(),
                       widget->responsive_rules.end(),
                       [&destroyed](const auto& rule) {
                         return destroyed(rule.branch);
                       }),
        widget->responsive_rules.end());
    if (widget->active_index < widget->children.size() &&
        destroyed(widget->children[widget->active_index]))
      widget->active_index = UINT32_MAX;
  }

  bool close_open_menu = false;
  for (auto* menu = context->open_menu; menu != nullptr;
       menu = menu->menu_parent) {
    if (destroyed(menu) || destroyed(menu->menu_anchor) ||
        destroyed(menu->menu_parent_item)) {
      close_open_menu = true;
      break;
    }
  }
  if (close_open_menu)
    plainroot::ui::widgets::menu_close_internal(context, false);

  if (context->open_dropdown != nullptr &&
      destroyed(context->open_dropdown)) {
    context->open_dropdown->dropdown_open = false;
    context->open_dropdown = nullptr;
  }

  clear_if_destroyed(context->hovered);
  clear_if_destroyed(context->root);
  clear_if_destroyed(context->modal_root);
  clear_if_destroyed(context->open_dropdown);
  clear_if_destroyed(context->open_menu);
  clear_if_destroyed(context->snackbar_widget);
  clear_if_destroyed(context->focus_before_snackbar);
  clear_if_destroyed(context->menu_focus_before);
  clear_if_destroyed(context->tooltip_target);
  clear_if_destroyed(context->tooltip_visible);
  const bool focused_destroyed = destroyed(context->focused);
  if (focused_destroyed)
    plainroot::ui::widgets::queue_accessibility_change_internal(
        context, context->focused->accessibility_id,
        PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS);
  clear_if_destroyed(context->focused);
  clear_if_destroyed(context->focus_before_modal);
  clear_if_destroyed(context->pressed);
  if (destroyed(context->rubber_band.area)) context->rubber_band = {};
  clear_if_destroyed(context->keyboard_pressed);
  clear_if_destroyed(context->scroll_drag_widget);
  clear_if_destroyed(context->last_text_click_widget);
  context->pending_clicks.erase(
      std::remove_if(context->pending_clicks.begin(), context->pending_clicks.end(),
                     [&](const auto& click) { return destroyed(click.widget); }),
      context->pending_clicks.end());
  if (context->focused == nullptr)
    context->focused_link_run = static_cast<size_t>(-1);
  if (context->pressed == nullptr)
    context->pressed_link_run = static_cast<size_t>(-1);
  if (context->keyboard_pressed == nullptr)
    context->keyboard_pressed_key = 0;
  if (context->scroll_drag_widget == nullptr)
    context->scroll_drag_horizontal = false;
  if (focused_destroyed || context->last_text_click_widget == nullptr) {
    context->text_selection_dragging = false;
    context->text_drag_mode = 0;
    context->text_click_count = 0;
  }
  if (context->tooltip_target == nullptr || context->tooltip_visible == nullptr)
    context->tooltip_refresh_pending = false;
  context->dropdown_dismissed_on_pointer_down = false;
  context->menu_dismissed_on_pointer_down = false;

  for (auto& owned : context->widgets) {
    auto* widget = owned.get();
    if (destroyed(widget)) continue;
    clear_if_destroyed(widget->pagination_previous_button);
    clear_if_destroyed(widget->pagination_page_label);
    clear_if_destroyed(widget->pagination_next_button);
    clear_if_destroyed(widget->carousel_switcher);
    clear_if_destroyed(widget->carousel_controls);
    clear_if_destroyed(widget->carousel_pagination);
    if (widget->menu_anchor != nullptr && destroyed(widget->menu_anchor)) {
      widget->menu_anchor = nullptr;
      widget->menu_has_pointer_position = false;
    }
    if (destroyed(widget->menu_parent)) {
      widget->menu_parent = nullptr;
      widget->menu_open = false;
    }
    clear_if_destroyed(widget->menu_parent_item);
    clear_if_destroyed(widget->menu_submenu);
    std::erase_if(widget->owned_menus, destroyed);
  }

  if (root->parent != nullptr) {
    auto* parent = root->parent;
    const auto found = std::find(parent->children.begin(), parent->children.end(),
                                 root);
    if (found != parent->children.end()) parent->children.erase(found);
    root->parent = nullptr;
  }
  std::erase_if(context->widgets, [&](const auto& owned) {
    auto* widget = owned.get();
    if (!destroyed(widget)) return false;
    if (widget->role == PLAINROOT_UI_WIDGET_TEXT_AREA &&
        context->visual_paragraph_worker != nullptr)
      context->visual_paragraph_worker->cancel_widget(
          widget->accessibility_id);
    return true;
  });
  plainroot::ui::widgets::queue_accessibility_change_internal(
      context, removed_node_id, PLAINROOT_UI_ACCESSIBILITY_CHANGE_TREE);
  plainroot::ui::widgets::mark_dirty(context);
}

}  // namespace

namespace plainroot::ui::widgets {

void flush_deferred_widget_destruction_internal(
    plainroot_ui_context* context) noexcept {
  if (context == nullptr || context->operation_depth != 0) return;
  if (context->clear_pending) {
    (void)plainroot_ui_context_clear(context);
    return;
  }
  for (;;) {
    plainroot_ui_widget* candidate = nullptr;
    for (auto it = context->widgets.rbegin(); it != context->widgets.rend(); ++it) {
      if ((*it)->pending_destroy &&
          !modal_intersects_subtree(context, it->get())) {
        candidate = it->get();
        break;
      }
    }
    if (candidate == nullptr) return;
    destroy_subtree_now(context, candidate);
  }
}

uint32_t text_direction_internal(const plainroot_ui_widget* widget) {
  for (auto* current = widget; current != nullptr; current = current->parent)
    if (current->text_direction == PLAINROOT_UI_TEXT_LTR ||
        current->text_direction == PLAINROOT_UI_TEXT_RTL)
      return current->text_direction;
  return widget != nullptr && widget->owner != nullptr
      ? widget->owner->text_direction
      : static_cast<uint32_t>(PLAINROOT_UI_TEXT_LTR);
}

bool owns_widget(const plainroot_ui_context* context,
                 const plainroot_ui_widget* widget) {
  if (context == nullptr || widget == nullptr || widget->owner != context)
    return false;
  // Widgets are appended in ID order; subtree erasure preserves that order.
  const auto it = std::lower_bound(context->widgets.begin(), context->widgets.end(),
      widget->accessibility_id, [](const auto &entry, uint64_t id) {
        return entry->accessibility_id < id;
      });
  return it != context->widgets.end() && it->get() == widget;
}

bool is_container(const plainroot_ui_widget* widget) {
  return widget != nullptr &&
         (widget->role == PLAINROOT_UI_WIDGET_CONTAINER ||
          widget->role == PLAINROOT_UI_WIDGET_RADIO_GROUP ||
          widget->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP ||
          widget->role == PLAINROOT_UI_WIDGET_LIST_BOX ||
          widget->role == PLAINROOT_UI_WIDGET_DROPDOWN ||
          widget->role == PLAINROOT_UI_WIDGET_SCROLL_AREA ||
          widget->role == PLAINROOT_UI_WIDGET_FORM_FIELD ||
          widget->role == PLAINROOT_UI_WIDGET_PADDING ||
          widget->role == PLAINROOT_UI_WIDGET_ALIGNMENT ||
          widget->role == PLAINROOT_UI_WIDGET_GRID ||
          widget->role == PLAINROOT_UI_WIDGET_OVERLAY ||
          widget->role == PLAINROOT_UI_WIDGET_WRAP ||
          widget->role == PLAINROOT_UI_WIDGET_TOOLBAR ||
          widget->role == PLAINROOT_UI_WIDGET_SPLIT_PANE ||
          widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
          widget->role == PLAINROOT_UI_WIDGET_TABS ||
          widget->role == PLAINROOT_UI_WIDGET_TAB ||
          widget->role == PLAINROOT_UI_WIDGET_CALLOUT ||
          widget->role == PLAINROOT_UI_WIDGET_DISCLOSURE ||
          widget->role == PLAINROOT_UI_WIDGET_PAGINATION ||
          widget->role == PLAINROOT_UI_WIDGET_CAROUSEL ||
          widget->role == PLAINROOT_UI_WIDGET_LIST ||
          widget->role == PLAINROOT_UI_WIDGET_LIST_ITEM ||
          widget->role == PLAINROOT_UI_WIDGET_CARD ||
          widget->role == PLAINROOT_UI_WIDGET_MENU ||
          widget->role == PLAINROOT_UI_WIDGET_SNACKBAR ||
          widget->role == PLAINROOT_UI_WIDGET_TREE ||
          widget->role == PLAINROOT_UI_WIDGET_TREE_ITEM ||
          widget->role == PLAINROOT_UI_WIDGET_TREE_GROUP ||
          widget->role == PLAINROOT_UI_WIDGET_TREE_ROW ||
          widget->role == PLAINROOT_UI_WIDGET_TREE_ACTION_GROUP);
}

plainroot_ui_widget* create_widget_internal(plainroot_ui_context* context,
                                          uint32_t role,
                                          float flex_weight) {
  if (context == nullptr || context->clear_pending ||
      !std::isfinite(flex_weight) || flex_weight < 0.0F ||
      context->next_accessibility_id == 0 ||
      context->next_accessibility_id == UINT64_MAX)
    return nullptr;
  try {
    auto widget = std::make_unique<plainroot_ui_widget>();
    widget->owner = context;
    widget->accessibility_id = context->next_accessibility_id++;
    widget->role = role;
    widget->flex_weight = flex_weight;
    widget->bounds.struct_size = sizeof(widget->bounds);
    widget->viewport_bounds.struct_size = sizeof(widget->viewport_bounds);
    widget->content_bounds.struct_size = sizeof(widget->content_bounds);
    auto* result = widget.get();
    context->widgets.push_back(std::move(widget));
    mark_dirty(context);
    return result;
  } catch (...) {
    return nullptr;
  }
}

plainroot_ui_result_v1 set_widget_text_internal(plainroot_ui_widget* widget,
                                              const std::string& text) {
  if (widget != nullptr && widget->role == PLAINROOT_UI_WIDGET_TEXT_AREA)
    return set_text_area_internal(widget, text);
  plainroot_render_text_layout* layout = nullptr;
  plainroot_render_text_metrics_v1 metrics{};
  metrics.struct_size = sizeof(metrics);
  const auto result = make_text_layout(widget->owner, text,
                                      widget->owner->text_context, &layout,
                                      &metrics,
                                      text_direction_internal(widget),
                                      effective_label_text_scale_internal(widget),
                                      effective_label_font_weight_internal(widget),
                                      effective_label_letter_spacing_internal(widget),
                                      effective_label_line_height_internal(widget));
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  plainroot_render_text_layout* display_layout = nullptr;
  if (widget->field_mode == 2) {
    std::string masked;
    for (const unsigned char byte : text)
      if ((byte & 0xC0u) != 0x80u) masked += "\xE2\x80\xA2";
    plainroot_render_text_metrics_v1 display_metrics{};
    display_metrics.struct_size = sizeof(display_metrics);
    const auto display_result = make_text_layout(
        widget->owner, masked, widget->owner->text_context, &display_layout,
        &display_metrics, text_direction_internal(widget));
    if (display_result != PLAINROOT_UI_RESULT_OK) {
      plainroot_render_text_layout_destroy(layout);
      return display_result;
    }
    widget->display_metrics = display_metrics;
  } else {
    widget->display_metrics = metrics;
  }
  widget->text = text;
  plainroot_render_text_layout_destroy(widget->text_layout);
  plainroot_render_text_layout_destroy(widget->display_layout);
  widget->text_layout = layout;
  widget->display_layout = display_layout;
  widget->text_metrics = metrics;
  widget->text_layout_direction = text_direction_internal(widget);
  mark_dirty(widget->owner);
  return PLAINROOT_UI_RESULT_OK;
}

void mark_dirty(plainroot_ui_context* context) {
  ++context->accessibility_revision;
  context->laid_out = false;
}

void queue_accessibility_change_internal(plainroot_ui_context* context,
                                         uint64_t node_id,
                                         uint32_t changes) noexcept {
  if (context == nullptr || changes == 0) return;
  ++context->accessibility_revision;
  for (auto& event : context->accessibility_events) {
    if (event.node_id == node_id && event.message.empty()) {
      event.changes |= changes;
      return;
    }
  }
  constexpr size_t kMaximumQueuedAccessibilityEvents = 256;
  if (context->accessibility_events.size() >=
      kMaximumQueuedAccessibilityEvents) {
    context->accessibility_tree_changed = true;
    return;
  }
  try {
    context->accessibility_events.push_back({node_id, changes, 0, {}});
  } catch (...) {
    context->accessibility_tree_changed = true;
  }
}

void notify_value_changed_internal(plainroot_ui_widget* widget) {
  if (widget == nullptr) return;
  queue_accessibility_change_internal(
      widget->owner, widget->accessibility_id,
      PLAINROOT_UI_ACCESSIBILITY_CHANGE_VALUE |
          PLAINROOT_UI_ACCESSIBILITY_CHANGE_STATE);
  if (widget->value_changed != nullptr)
    widget->value_changed(widget->callback_data, widget);
}

}  // namespace plainroot::ui::widgets

extern "C" plainroot_ui_result_v1 plainroot_ui_widget_set_render_callback_v1(
    plainroot_ui_widget* widget, plainroot_ui_widget_render_fn callback,
    void* user_data) {
  if (widget == nullptr || widget->owner == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  widget->render_callback = callback;
  widget->callback_data = user_data;
  plainroot::ui::widgets::mark_dirty(widget->owner);
  return PLAINROOT_UI_RESULT_OK;
}

namespace {

constexpr float kSpacingMultipliers[PLAINROOT_UI_SPACING_COUNT_V2] = {
    0.0F, 0.5F, 1.0F, 1.5F, 2.0F, 3.0F, 4.0F, 6.0F};

void sync_semantic_colors_from_legacy(plainroot_ui_context* context,
                                      const plainroot_ui_theme_v1& theme) {
  for (uint32_t role = 0; role < PLAINROOT_UI_COLOR_ROLE_COUNT; ++role)
    std::copy(theme.colors[role], theme.colors[role] + 4,
              context->semantic_colors[role].begin());
  const auto copy = [context, &theme](uint32_t target, uint32_t source) {
    std::copy(theme.colors[source], theme.colors[source] + 4,
              context->semantic_colors[target].begin());
  };
  copy(PLAINROOT_UI_COLOR_PRIMARY_V3, PLAINROOT_UI_COLOR_ACCENT);
  copy(PLAINROOT_UI_COLOR_ON_PRIMARY_V3, PLAINROOT_UI_COLOR_ON_ACCENT);
  copy(PLAINROOT_UI_COLOR_ERROR_V3, PLAINROOT_UI_COLOR_DANGER);
  copy(PLAINROOT_UI_COLOR_SURFACE_V3, PLAINROOT_UI_COLOR_CANVAS);
  copy(PLAINROOT_UI_COLOR_ON_SURFACE_V3, PLAINROOT_UI_COLOR_TEXT_PRIMARY);
  copy(PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3,
       PLAINROOT_UI_COLOR_SURFACE_VARIANT);
  copy(PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
       PLAINROOT_UI_COLOR_TEXT_SECONDARY);
  copy(PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3,
       PLAINROOT_UI_COLOR_SURFACE);
  copy(PLAINROOT_UI_COLOR_SURFACE_CONTAINER_V3,
       PLAINROOT_UI_COLOR_SURFACE_VARIANT);
  copy(PLAINROOT_UI_COLOR_OUTLINE_V3, PLAINROOT_UI_COLOR_TEXT_SECONDARY);
  copy(PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3,
       PLAINROOT_UI_COLOR_SURFACE_VARIANT);
}

void reset_status_colors_for_surface(plainroot_ui_context* context,
                                     const float surface[4]) {
  const float brightness = (surface[0] + surface[1] + surface[2]) / 3.0F;
  plainroot_ui_theme_v5 defaults{};
  defaults.struct_size = sizeof(defaults);
  const uint32_t preset = brightness < 0.5F ? PLAINROOT_UI_THEME_DARK
                                             : PLAINROOT_UI_THEME_LIGHT;
  if (plainroot_ui_theme_default_v5(preset, &defaults) !=
      PLAINROOT_UI_RESULT_OK)
    return;
  for (uint32_t role = PLAINROOT_UI_COLOR_ROLE_COUNT_V3;
       role < PLAINROOT_UI_COLOR_ROLE_COUNT_V5; ++role) {
    std::copy(defaults.status_colors[role -
                                     PLAINROOT_UI_COLOR_ROLE_COUNT_V3],
              defaults.status_colors[role -
                                     PLAINROOT_UI_COLOR_ROLE_COUNT_V3] + 4,
              context->semantic_colors[role].begin());
  }
}

void reset_semantic_colors_from_legacy(plainroot_ui_context* context,
                                       const plainroot_ui_theme_v1& theme) {
  const float average = (theme.colors[PLAINROOT_UI_COLOR_CANVAS][0] +
                         theme.colors[PLAINROOT_UI_COLOR_CANVAS][1] +
                         theme.colors[PLAINROOT_UI_COLOR_CANVAS][2]) / 3.0F;
  plainroot_ui_theme_v3 defaults{};
  defaults.struct_size = sizeof(defaults);
  const uint32_t preset = average < 0.5F ? PLAINROOT_UI_THEME_DARK
                                          : PLAINROOT_UI_THEME_LIGHT;
  if (plainroot_ui_theme_default_v3(preset, &defaults) == PLAINROOT_UI_RESULT_OK) {
    for (uint32_t role = 0; role < PLAINROOT_UI_COLOR_ROLE_COUNT_V3; ++role)
      std::copy(defaults.colors[role], defaults.colors[role] + 4,
                context->semantic_colors[role].begin());
  }
  reset_status_colors_for_surface(
      context, theme.colors[PLAINROOT_UI_COLOR_CANVAS]);
  sync_semantic_colors_from_legacy(context, theme);
}

plainroot_ui_widget* create_text_widget(plainroot_ui_context* context,
                                     const char* utf8, uint32_t utf8_length,
                                     uint32_t role, uint32_t color_role,
                                     float flex_weight,
                                     plainroot_ui_button_activated_fn callback,
                                     void* callback_data) {
  if (context == nullptr || (utf8_length != 0 && utf8 == nullptr) ||
      color_role >= PLAINROOT_UI_COLOR_ROLE_COUNT_V5)
    return nullptr;
  try {
    std::string text(utf8 == nullptr ? "" : utf8, utf8_length);
    plainroot_render_text_layout* layout = nullptr;
    plainroot_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    auto result = plainroot::ui::widgets::make_text_layout(
        context, text, context->text_context, &layout, &metrics);
    if (result != PLAINROOT_UI_RESULT_OK) return nullptr;
    auto* widget = plainroot::ui::widgets::create_widget_internal(context, role,
                                                                 flex_weight);
    if (widget == nullptr) {
      plainroot_render_text_layout_destroy(layout);
      return nullptr;
    }
    widget->text = std::move(text);
    widget->text_layout = layout;
    widget->text_metrics = metrics;
    widget->text_layout_direction = context->text_direction;
    widget->color_role = color_role;
    widget->callback = callback;
    widget->callback_data = callback_data;
    return widget;
  } catch (...) {
    return nullptr;
  }
}

plainroot_ui_context* create_context(
    const plainroot_ui_context_options_v1* options,
    const plainroot_render_text_variation_v1* variations,
    size_t variation_count, bool use_variation_options,
    const plainroot_ui_theme_v2* theme_v2 = nullptr,
    const plainroot_ui_font_face_v1* font_faces = nullptr,
    size_t font_face_count = 0) {
  if (options == nullptr || options->struct_size < sizeof(*options) ||
      (font_face_count == 0 &&
       (options->font_data == nullptr || options->font_data_size == 0)) ||
      (options->text_direction != PLAINROOT_UI_TEXT_LTR &&
       options->text_direction != PLAINROOT_UI_TEXT_RTL))
    return nullptr;
  try {
    plainroot::ui::widgets::bind_accessibility_domain();
    auto context = std::make_unique<plainroot_ui_context>();
    if (theme_v2 != nullptr) {
      if (plainroot_ui_theme_validate_v2(theme_v2) != PLAINROOT_UI_RESULT_OK)
        return nullptr;
      context->theme = theme_v2->base;
      context->theme.spacing = theme_v2->spacing[PLAINROOT_UI_SPACE_2];
      std::copy(theme_v2->spacing,
                theme_v2->spacing + PLAINROOT_UI_SPACING_COUNT_V2,
                context->spacing_tokens.begin());
    } else if (options->theme != nullptr) {
      if (plainroot_ui_theme_validate_v1(options->theme) != PLAINROOT_UI_RESULT_OK)
        return nullptr;
      context->theme = *options->theme;
    } else {
      context->theme.struct_size = sizeof(context->theme);
      if (plainroot_ui_theme_default_v1(PLAINROOT_UI_THEME_DARK,
                                      &context->theme) != PLAINROOT_UI_RESULT_OK)
        return nullptr;
    }
    if (theme_v2 == nullptr) {
      for (uint32_t index = 0; index < PLAINROOT_UI_SPACING_COUNT_V2; ++index)
        context->spacing_tokens[index] =
            context->theme.spacing * kSpacingMultipliers[index];
    }
    reset_semantic_colors_from_legacy(context.get(), context->theme);
    context->text_direction = options->text_direction;
    context->language = options->language == nullptr ? "" : options->language;
    if (font_face_count > 63 ||
        (font_face_count != 0 && font_faces == nullptr))
      return nullptr;
    std::vector<plainroot_render_text_font_source_v1> sources;
    sources.reserve(font_face_count + 2);
    if (font_face_count != 0) {
      for (size_t index = 0; index < font_face_count; ++index) {
        const auto& face = font_faces[index];
        if (face.struct_size != sizeof(face) || face.font_data == nullptr ||
            face.font_data_size == 0 ||
            (face.variation_count != 0 && face.variations == nullptr))
          return nullptr;
        plainroot_render_text_font_source_v1 source{};
        source.struct_size = sizeof(source);
        source.font_data = face.font_data;
        source.font_data_size = face.font_data_size;
        source.face_index = face.face_index;
        source.variations = face.variations;
        source.variation_count = face.variation_count;
        sources.push_back(source);
      }
    } else {
      plainroot_render_text_font_source_v1 source{};
      source.struct_size = sizeof(source);
      source.font_data = options->font_data;
      source.font_data_size = options->font_data_size;
      source.face_index = options->font_face_index;
      if (use_variation_options) {
        source.variations = variations;
        source.variation_count = variation_count;
      }
      sources.push_back(source);
    }
    size_t icon_font_size = 0;
    const auto* icon_font =
        plainroot::ui::widgets::bundled_icon_font_data(&icon_font_size);
    if (icon_font == nullptr || icon_font_size == 0) return nullptr;
    plainroot_render_text_font_source_v1 icon_source{};
    icon_source.struct_size = sizeof(icon_source);
    icon_source.font_data = icon_font;
    icon_source.font_data_size = icon_font_size;
    sources.push_back(icon_source);
    plainroot_render_text_context_options_v3 text_options{};
    text_options.struct_size = sizeof(text_options);
    text_options.fonts = sources.data();
    text_options.font_count = sources.size();
    context->text_context =
        plainroot_render_text_context_create_v3(&text_options);
    if (context->text_context == nullptr) return nullptr;
    // User text fonts can occupy the same private-use codepoints as the icons.
    text_options.fonts = &icon_source;
    text_options.font_count = 1;
    context->icon_context = plainroot_render_text_context_create_v3(&text_options);
    if (context->icon_context == nullptr) return nullptr;
    return context.release();
  } catch (...) {
    return nullptr;
  }
}

}  // namespace

extern "C" {

plainroot_ui_context* plainroot_ui_context_create_v1(
    const plainroot_ui_context_options_v1* options) {
  return create_context(options, nullptr, 0, false);
}

plainroot_ui_context* plainroot_ui_context_create_v2(
    const plainroot_ui_context_options_v2* options) {
  if (options == nullptr || options->struct_size < sizeof(*options) ||
      options->base.struct_size < sizeof(options->base))
    return nullptr;
  return create_context(&options->base, options->font_variations,
                        options->font_variation_count, true);
}

plainroot_ui_context* plainroot_ui_context_create_v3(
    const plainroot_ui_context_options_v3* options) {
  if (options == nullptr || options->struct_size < sizeof(*options) ||
      options->base.struct_size < sizeof(options->base) ||
      options->base.base.struct_size < sizeof(options->base.base))
    return nullptr;
  return create_context(&options->base.base, options->base.font_variations,
                        options->base.font_variation_count, true,
                        options->theme);
}

plainroot_ui_context* plainroot_ui_context_create_v4(
    const plainroot_ui_context_options_v4* options) {
  if (options == nullptr || options->struct_size < sizeof(*options) ||
      options->base.struct_size < sizeof(options->base) ||
      options->base.base.struct_size < sizeof(options->base.base) ||
      options->base.base.base.struct_size < sizeof(options->base.base.base))
    return nullptr;
  if (options->theme == nullptr)
    return plainroot_ui_context_create_v3(&options->base);
  if (plainroot_ui_theme_validate_v3(options->theme) != PLAINROOT_UI_RESULT_OK)
    return nullptr;
  plainroot_ui_context_options_v3 compatible = options->base;
  compatible.theme = &options->theme->base;
  auto* context = plainroot_ui_context_create_v3(&compatible);
  if (context == nullptr) return nullptr;
  if (plainroot_ui_context_set_theme_v3(context, options->theme) !=
      PLAINROOT_UI_RESULT_OK) {
    plainroot_ui_context_destroy(context);
    return nullptr;
  }
  return context;
}

plainroot_ui_context* plainroot_ui_context_create_v5(
    const plainroot_ui_context_options_v5* options) {
  if (options == nullptr || options->struct_size < sizeof(*options) ||
      options->base.struct_size < sizeof(options->base) ||
      options->base.base.struct_size < sizeof(options->base.base) ||
      options->base.base.base.struct_size < sizeof(options->base.base.base) ||
      options->base.base.base.base.struct_size <
          sizeof(options->base.base.base.base))
    return nullptr;
  if (options->theme == nullptr)
    return plainroot_ui_context_create_v4(&options->base);
  if (plainroot_ui_theme_validate_v4(options->theme) != PLAINROOT_UI_RESULT_OK)
    return nullptr;
  plainroot_ui_context_options_v4 compatible = options->base;
  compatible.theme = &options->theme->base;
  auto* context = plainroot_ui_context_create_v4(&compatible);
  if (context == nullptr) return nullptr;
  if (plainroot_ui_context_set_theme_v4(context, options->theme) !=
      PLAINROOT_UI_RESULT_OK) {
    plainroot_ui_context_destroy(context);
    return nullptr;
  }
  return context;
}

plainroot_ui_context* plainroot_ui_context_create_v6(
    const plainroot_ui_context_options_v6* options) {
  if (options == nullptr || options->struct_size < sizeof(*options) ||
      options->base.struct_size < sizeof(options->base) ||
      options->base.base.struct_size < sizeof(options->base.base) ||
      options->base.base.base.struct_size < sizeof(options->base.base.base) ||
      options->base.base.base.base.struct_size <
          sizeof(options->base.base.base.base) ||
      options->base.base.base.base.base.struct_size <
          sizeof(options->base.base.base.base.base) ||
      (options->font_face_count != 0 && options->font_faces == nullptr))
    return nullptr;
  if (options->font_face_count == 0)
    return plainroot_ui_context_create_v5(&options->base);

  auto* context = create_context(
      &options->base.base.base.base.base,
      options->base.base.base.base.font_variations,
      options->base.base.base.base.font_variation_count, true, nullptr,
      options->font_faces, options->font_face_count);
  if (context == nullptr) return nullptr;
  if (options->base.base.theme != nullptr &&
      plainroot_ui_context_set_theme_v3(context,
                                        options->base.base.theme) !=
          PLAINROOT_UI_RESULT_OK) {
    plainroot_ui_context_destroy(context);
    return nullptr;
  }
  if (options->base.theme != nullptr &&
      plainroot_ui_context_set_theme_v4(context, options->base.theme) !=
          PLAINROOT_UI_RESULT_OK) {
    plainroot_ui_context_destroy(context);
    return nullptr;
  }
  return context;
}

plainroot_ui_context* plainroot_ui_context_create_v7(
    const plainroot_ui_context_options_v7* options) {
  if (options == nullptr || options->struct_size < sizeof(*options) ||
      options->base.struct_size < sizeof(options->base))
    return nullptr;
  if (options->theme == nullptr)
    return plainroot_ui_context_create_v6(&options->base);
  if (plainroot_ui_theme_validate_v5(options->theme) !=
      PLAINROOT_UI_RESULT_OK)
    return nullptr;
  plainroot_ui_context_options_v6 compatible = options->base;
  compatible.base.theme = &options->theme->base;
  auto* context = plainroot_ui_context_create_v6(&compatible);
  if (context == nullptr) return nullptr;
  if (plainroot_ui_context_set_theme_v5(context, options->theme) !=
      PLAINROOT_UI_RESULT_OK) {
    plainroot_ui_context_destroy(context);
    return nullptr;
  }
  return context;
}

void plainroot_ui_context_destroy(plainroot_ui_context* context) {
  if (context != nullptr) plainroot::ui::widgets::cancel_middle_internal(context);
  delete context;
}

plainroot_ui_result_v1 plainroot_ui_context_clear(plainroot_ui_context* context) {
  if (context == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (context->operation_depth != 0) {
    context->clear_pending = true;
    plainroot::ui::widgets::cancel_middle_internal(context);
    return PLAINROOT_UI_RESULT_OK;
  }
  plainroot::ui::widgets::context_operation_scope operation(context);
  plainroot::ui::widgets::cancel_middle_internal(context);
  context->clear_pending = false;
  const bool had_accessibility_tree = context->root != nullptr;
  plainroot::ui::widgets::cancel_visual_paragraph_analysis_internal(context);
  context->rubber_band = {};
  context->widgets.clear();
  context->accessibility_events.clear();
  context->last_accessibility_message.clear();
  context->accessibility_tree_changed = had_accessibility_tree;
  context->has_active_animations = false;
  context->root = nullptr;
  context->modal_root = nullptr;
  context->open_dropdown = nullptr;
  context->open_menu = nullptr;
  context->snackbar_widget = nullptr;
  context->focus_before_snackbar = nullptr;
  context->progress_phase = 0.0F;
  context->menu_focus_before = nullptr;
  context->tooltip_target = nullptr;
  context->tooltip_visible = nullptr;
  context->tooltip_refresh_pending = false;
  context->focused = nullptr;
  context->focused_link_run = static_cast<size_t>(-1);
  context->focus_before_modal = nullptr;
  context->pressed = nullptr;
  context->keyboard_pressed = nullptr;
  context->keyboard_pressed_key = 0;
  context->pressed_link_run = static_cast<size_t>(-1);
  context->hovered = nullptr;
  context->dropdown_dismissed_on_pointer_down = false;
  context->menu_dismissed_on_pointer_down = false;
  context->modal_panel_bounds = {};
  context->modal_sheet_handle_bounds = {};
  context->modal_sheet_edge = 0;
  context->modal_sheet_adaptive = false;
  context->modal_sheet_drag_enabled = false;
  context->modal_sheet_dragging = false;
  context->modal_sheet_transition = {};
  context->modal_sheet_pending_dismiss_reason = 0;
  context->modal_sheet_animating = false;
  context->modal_sheet_dismissing = false;
  context->modal_dismissed = nullptr;
  context->modal_user_data = nullptr;
  context->text_selection_dragging = false;
  context->last_text_click_widget = nullptr;
  context->text_drag_mode = 0;
  context->text_click_count = 0;
  context->laid_out = false;
  context->has_layout = false;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_context_set_theme_v1(
    plainroot_ui_context* context, const plainroot_ui_theme_v1* theme) {
  if (context == nullptr ||
      plainroot_ui_theme_validate_v1(theme) != PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const plainroot_ui_theme_v1 original_theme = context->theme;
  try {
    struct Replacement {
      plainroot_ui_widget* widget;
      plainroot_render_text_layout* layout;
      plainroot_render_text_metrics_v1 metrics;
      plainroot_render_text_layout* placeholder_layout;
      plainroot_render_text_metrics_v1 placeholder_metrics;
    };
    struct ReplacementCleanup {
      std::vector<Replacement>& values;
      ~ReplacementCleanup() {
        for (const auto& value : values)
          if (value.layout != nullptr)
            plainroot_render_text_layout_destroy(value.layout);
        for (const auto& value : values)
          if (value.placeholder_layout != nullptr)
            plainroot_render_text_layout_destroy(value.placeholder_layout);
      }
    };
    std::vector<Replacement> replacements;
    replacements.reserve(context->widgets.size());
    ReplacementCleanup cleanup{replacements};
    context->theme = *theme;
    for (const auto& owned : context->widgets) {
      if (plainroot::ui::widgets::is_container(owned.get()) &&
          owned->role != PLAINROOT_UI_WIDGET_DISCLOSURE)
        continue;
      if (owned->role == PLAINROOT_UI_WIDGET_ICON || owned->icon_button ||
          (owned->fab_button && !owned->extended_fab))
        continue;
      if (owned->role == PLAINROOT_UI_WIDGET_RICH_TEXT) {
        const auto result =
            plainroot::ui::widgets::rebuild_rich_text_internal(
                owned.get(), owned->preferred_text_width);
        if (result != PLAINROOT_UI_RESULT_OK) {
          context->theme = original_theme;
          return result;
        }
        continue;
      }
      if (owned->role == PLAINROOT_UI_WIDGET_TEXT_AREA) {
        const auto result = plainroot::ui::widgets::set_text_area_internal(
            owned.get(), owned->text, true);
        if (result != PLAINROOT_UI_RESULT_OK) {
          context->theme = original_theme;
          return result;
        }
        if (!owned->placeholder.empty()) {
          plainroot_render_text_layout* placeholder = nullptr;
          plainroot_render_text_metrics_v1 placeholder_metrics{};
          placeholder_metrics.struct_size = sizeof(placeholder_metrics);
          const auto placeholder_result =
              plainroot::ui::widgets::make_text_layout(
                  context, owned->placeholder, context->text_context,
                  &placeholder, &placeholder_metrics);
          if (placeholder_result != PLAINROOT_UI_RESULT_OK) {
            context->theme = original_theme;
            return placeholder_result;
          }
          plainroot_render_text_layout_destroy(owned->placeholder_layout);
          owned->placeholder_layout = placeholder;
          owned->placeholder_metrics = placeholder_metrics;
        }
        continue;
      }
      plainroot_render_text_layout* next = nullptr;
      plainroot_render_text_metrics_v1 metrics{};
      metrics.struct_size = sizeof(metrics);
      const auto result = plainroot::ui::widgets::make_text_layout(
          context, owned->text, context->text_context, &next, &metrics,
          plainroot::ui::widgets::text_direction_internal(owned.get()),
          plainroot::ui::widgets::effective_label_text_scale_internal(
              owned.get()),
          plainroot::ui::widgets::effective_label_font_weight_internal(
              owned.get()),
          plainroot::ui::widgets::effective_label_letter_spacing_internal(
              owned.get()),
          plainroot::ui::widgets::effective_label_line_height_internal(
              owned.get()));
      if (result != PLAINROOT_UI_RESULT_OK) {
        context->theme = original_theme;
        return result;
      }
      plainroot_render_text_layout* placeholder = nullptr;
      plainroot_render_text_metrics_v1 placeholder_metrics{};
      placeholder_metrics.struct_size = sizeof(placeholder_metrics);
      if (owned->role == PLAINROOT_UI_WIDGET_TEXT_FIELD &&
          !owned->placeholder.empty()) {
        const auto placeholder_result = plainroot::ui::widgets::make_text_layout(
            context, owned->placeholder, context->text_context, &placeholder,
            &placeholder_metrics);
        if (placeholder_result != PLAINROOT_UI_RESULT_OK) {
          plainroot_render_text_layout_destroy(next);
          context->theme = original_theme;
          return placeholder_result;
        }
      }
      replacements.push_back(
          {owned.get(), next, metrics, placeholder, placeholder_metrics});
    }
    for (auto& replacement : replacements) {
      plainroot_render_text_layout_destroy(replacement.widget->text_layout);
      replacement.widget->text_layout = replacement.layout;
      replacement.widget->text_metrics = replacement.metrics;
      replacement.layout = nullptr;
      if (replacement.placeholder_layout != nullptr) {
        plainroot_render_text_layout_destroy(
            replacement.widget->placeholder_layout);
        replacement.widget->placeholder_layout =
            replacement.placeholder_layout;
        replacement.widget->placeholder_metrics =
            replacement.placeholder_metrics;
        replacement.placeholder_layout = nullptr;
      }
    }
    for (uint32_t index = 0; index < PLAINROOT_UI_SPACING_COUNT_V2; ++index)
      context->spacing_tokens[index] =
          theme->spacing * kSpacingMultipliers[index];
    if (context->stylesheet_active) {
      const std::string stylesheet = context->stylesheet_source;
      const auto style_result = plainroot_ui_context_set_stylesheet_v1(
          context, stylesheet.data(), stylesheet.size());
      if (style_result != PLAINROOT_UI_RESULT_OK) {
        context->theme = original_theme;
        return style_result;
      }
    }
    reset_semantic_colors_from_legacy(context, *theme);
    if (context->theme.reduced_motion == 0U &&
        context->theme.motion_scale > 0.0F) {
      for (const auto& owned : context->widgets) {
        if (owned->role == PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR &&
            !owned->progress_determinate && !owned->progress_paused) {
          context->has_active_animations = true;
          break;
        }
      }
    }
    plainroot::ui::widgets::mark_dirty(context);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    context->theme = original_theme;
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    context->theme = original_theme;
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

plainroot_ui_result_v1 plainroot_ui_context_set_theme_v2(
    plainroot_ui_context* context, const plainroot_ui_theme_v2* theme) {
  if (context == nullptr ||
      plainroot_ui_theme_validate_v2(theme) != PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot_ui_theme_v1 base = theme->base;
  base.spacing = theme->spacing[PLAINROOT_UI_SPACE_2];
  const auto result = plainroot_ui_context_set_theme_v1(context, &base);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  std::copy(theme->spacing,
            theme->spacing + PLAINROOT_UI_SPACING_COUNT_V2,
            context->spacing_tokens.begin());
  if (context->stylesheet_active) {
    try {
      const std::string stylesheet = context->stylesheet_source;
      return plainroot_ui_context_set_stylesheet_v1(
          context, stylesheet.data(), stylesheet.size());
    } catch (const std::bad_alloc&) {
      return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
    } catch (...) {
      return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
    }
  }
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_context_set_theme_v3(
    plainroot_ui_context* context, const plainroot_ui_theme_v3* theme) {
  if (context == nullptr ||
      plainroot_ui_theme_validate_v3(theme) != PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  plainroot_ui_theme_v2 projected = theme->base;
  const auto project = [theme](uint32_t semantic_role, float output[4]) {
    std::copy(theme->colors[semantic_role],
              theme->colors[semantic_role] + 4, output);
  };
  project(PLAINROOT_UI_COLOR_SURFACE_V3,
          projected.base.colors[PLAINROOT_UI_COLOR_CANVAS]);
  project(PLAINROOT_UI_COLOR_SURFACE_CONTAINER_LOW_V3,
          projected.base.colors[PLAINROOT_UI_COLOR_SURFACE]);
  project(PLAINROOT_UI_COLOR_SURFACE_VARIANT_V3,
          projected.base.colors[PLAINROOT_UI_COLOR_SURFACE_VARIANT]);
  project(PLAINROOT_UI_COLOR_ON_SURFACE_V3,
          projected.base.colors[PLAINROOT_UI_COLOR_TEXT_PRIMARY]);
  project(PLAINROOT_UI_COLOR_ON_SURFACE_VARIANT_V3,
          projected.base.colors[PLAINROOT_UI_COLOR_TEXT_SECONDARY]);
  project(PLAINROOT_UI_COLOR_PRIMARY_V3,
          projected.base.colors[PLAINROOT_UI_COLOR_ACCENT]);
  project(PLAINROOT_UI_COLOR_ON_PRIMARY_V3,
          projected.base.colors[PLAINROOT_UI_COLOR_ON_ACCENT]);
  std::copy(theme->colors[PLAINROOT_UI_COLOR_FOCUS],
            theme->colors[PLAINROOT_UI_COLOR_FOCUS] + 4,
            projected.base.colors[PLAINROOT_UI_COLOR_FOCUS]);
  project(PLAINROOT_UI_COLOR_ERROR_V3,
          projected.base.colors[PLAINROOT_UI_COLOR_DANGER]);
  const auto result = plainroot_ui_context_set_theme_v2(context, &projected);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  for (uint32_t role = 0; role < PLAINROOT_UI_COLOR_ROLE_COUNT_V3; ++role)
    std::copy(theme->colors[role], theme->colors[role] + 4,
              context->semantic_colors[role].begin());
  sync_semantic_colors_from_legacy(context, projected.base);
  reset_status_colors_for_surface(
      context, theme->colors[PLAINROOT_UI_COLOR_SURFACE_V3]);
  plainroot::ui::widgets::mark_dirty(context);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_context_set_theme_v4(
    plainroot_ui_context* context, const plainroot_ui_theme_v4* theme) {
  if (context == nullptr ||
      plainroot_ui_theme_validate_v4(theme) != PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const auto result = plainroot_ui_context_set_theme_v3(context, &theme->base);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  context->motion_scheme = theme->motion_scheme;
  plainroot::ui::widgets::mark_dirty(context);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_context_set_theme_v5(
    plainroot_ui_context* context, const plainroot_ui_theme_v5* theme) {
  if (context == nullptr ||
      plainroot_ui_theme_validate_v5(theme) != PLAINROOT_UI_RESULT_OK)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const auto result = plainroot_ui_context_set_theme_v4(context, &theme->base);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  for (uint32_t role = PLAINROOT_UI_COLOR_ROLE_COUNT_V3;
       role < PLAINROOT_UI_COLOR_ROLE_COUNT_V5; ++role) {
    std::copy(theme->status_colors[role -
                                   PLAINROOT_UI_COLOR_ROLE_COUNT_V3],
              theme->status_colors[role -
                                   PLAINROOT_UI_COLOR_ROLE_COUNT_V3] + 4,
              context->semantic_colors[role].begin());
  }
  plainroot::ui::widgets::mark_dirty(context);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_context_theme_color_v3(
    const plainroot_ui_context* context, uint32_t role, float rgba[4]) {
  if (context == nullptr || role >= PLAINROOT_UI_COLOR_ROLE_COUNT_V3 ||
      rgba == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  std::copy(context->semantic_colors[role].begin(),
            context->semantic_colors[role].end(), rgba);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_context_theme_color_v5(
    const plainroot_ui_context* context, uint32_t role, float rgba[4]) {
  if (context == nullptr || role >= PLAINROOT_UI_COLOR_ROLE_COUNT_V5 ||
      rgba == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  std::copy(context->semantic_colors[role].begin(),
            context->semantic_colors[role].end(), rgba);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_context_spacing_v2(
    const plainroot_ui_context* context, uint32_t token, float* value) {
  if (context == nullptr || token >= PLAINROOT_UI_SPACING_COUNT_V2 ||
      value == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *value = context->spacing_tokens[token];
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_widget* plainroot_ui_box_create_v1(plainroot_ui_context* context,
                                            uint32_t axis, float spacing,
                                            float flex_weight) {
  if ((axis != PLAINROOT_UI_AXIS_HORIZONTAL &&
       axis != PLAINROOT_UI_AXIS_VERTICAL) || !std::isfinite(spacing) ||
      spacing < 0.0F)
    return nullptr;
  auto* widget = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_CONTAINER, flex_weight);
  if (widget != nullptr) {
    widget->axis = axis;
    widget->spacing = spacing;
  }
  return widget;
}

plainroot_ui_widget* plainroot_ui_adaptive_box_create_v1(
    plainroot_ui_context* context, uint32_t compact_axis,
    uint32_t expanded_axis, float compact_max_width, float spacing,
    float flex_weight) {
  const auto valid_axis = [](uint32_t axis) {
    return axis == PLAINROOT_UI_AXIS_HORIZONTAL ||
           axis == PLAINROOT_UI_AXIS_VERTICAL;
  };
  if (!valid_axis(compact_axis) || !valid_axis(expanded_axis) ||
      !std::isfinite(compact_max_width) || compact_max_width <= 0.0F ||
      !std::isfinite(spacing) || spacing < 0.0F ||
      !std::isfinite(flex_weight) || flex_weight < 0.0F)
    return nullptr;

  auto* widget = plainroot::ui::widgets::create_widget_internal(
      context, PLAINROOT_UI_WIDGET_CONTAINER, flex_weight);
  if (widget != nullptr) {
    widget->axis = expanded_axis;
    widget->compact_axis = compact_axis;
    widget->compact_max_width = compact_max_width;
    widget->spacing = spacing;
    widget->adaptive_axis_enabled = true;
  }
  return widget;
}

plainroot_ui_result_v1 plainroot_ui_adaptive_box_set_fit_v1(
    plainroot_ui_widget* box, uint32_t enabled) {
  if (box == nullptr || box->pending_destroy || !box->adaptive_axis_enabled ||
      box->compact_axis != PLAINROOT_UI_AXIS_VERTICAL ||
      box->axis != PLAINROOT_UI_AXIS_HORIZONTAL || enabled > 1)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  box->adaptive_axis_fit = enabled != 0;
  plainroot::ui::widgets::mark_dirty(box->owner);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_widget* plainroot_ui_centered_row_create_v1(
    plainroot_ui_context* context, float spacing, float flex_weight) {
  auto* widget = plainroot_ui_box_create_v1(
      context, PLAINROOT_UI_AXIS_HORIZONTAL, spacing, flex_weight);
  if (widget != nullptr) widget->centered_row = true;
  return widget;
}

plainroot_ui_widget* plainroot_ui_label_create_v1(
    plainroot_ui_context* context, const char* utf8, uint32_t utf8_length,
    uint32_t text_color_role, float flex_weight) {
  return create_text_widget(context, utf8, utf8_length, PLAINROOT_UI_WIDGET_LABEL,
                            text_color_role, flex_weight, nullptr, nullptr);
}

plainroot_ui_widget* plainroot_ui_button_create_v1(
    plainroot_ui_context* context, const char* utf8, uint32_t utf8_length,
    float flex_weight, plainroot_ui_button_activated_fn callback,
    void* user_data) {
  return create_text_widget(context, utf8, utf8_length, PLAINROOT_UI_WIDGET_BUTTON,
                            PLAINROOT_UI_COLOR_ON_PRIMARY_V3, flex_weight, callback,
                            user_data);
}

plainroot_ui_result_v1 plainroot_ui_widget_add_child_v1(
    plainroot_ui_widget* parent, plainroot_ui_widget* child) {
  if (parent == nullptr || child == nullptr || parent == child ||
      !plainroot::ui::widgets::is_container(parent) ||
      (parent->centered_row && parent->children.size() >= 3) ||
      (parent->role == PLAINROOT_UI_WIDGET_RADIO_GROUP &&
       child->role != PLAINROOT_UI_WIDGET_RADIO_BUTTON) ||
      (parent->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP &&
       child->role != PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION) ||
      (parent->role == PLAINROOT_UI_WIDGET_LIST_BOX &&
       child->role != PLAINROOT_UI_WIDGET_LIST_BOX_OPTION) ||
      (parent->role == PLAINROOT_UI_WIDGET_LIST_BOX &&
       parent->navigation_drawer && !child->navigation_drawer_item) ||
      (parent->role == PLAINROOT_UI_WIDGET_LIST_BOX &&
       !parent->navigation_drawer && child->navigation_drawer_item) ||
      (parent->role != PLAINROOT_UI_WIDGET_LIST_BOX &&
       child->navigation_drawer_item) ||
      (parent->role == PLAINROOT_UI_WIDGET_LIST &&
       child->role != PLAINROOT_UI_WIDGET_LIST_ITEM) ||
      (parent->role == PLAINROOT_UI_WIDGET_MENU &&
       child->role != PLAINROOT_UI_WIDGET_MENU_ITEM &&
       child->role != PLAINROOT_UI_WIDGET_MENU_SEPARATOR) ||
      (parent->role == PLAINROOT_UI_WIDGET_SNACKBAR &&
       child->role != PLAINROOT_UI_WIDGET_LABEL &&
       child->role != PLAINROOT_UI_WIDGET_BUTTON) ||
      child->role == PLAINROOT_UI_WIDGET_SNACKBAR ||
      (parent->role != PLAINROOT_UI_WIDGET_LIST &&
       child->role == PLAINROOT_UI_WIDGET_LIST_ITEM) ||
      (parent->role == PLAINROOT_UI_WIDGET_DROPDOWN &&
       child->role != PLAINROOT_UI_WIDGET_LIST_BOX_OPTION) ||
      (parent->role != PLAINROOT_UI_WIDGET_RADIO_GROUP &&
       parent->role != PLAINROOT_UI_WIDGET_LIST_BOX &&
       parent->role != PLAINROOT_UI_WIDGET_BUTTON_GROUP &&
       parent->role != PLAINROOT_UI_WIDGET_DROPDOWN &&
       (child->role == PLAINROOT_UI_WIDGET_RADIO_BUTTON ||
        child->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION ||
        child->role == PLAINROOT_UI_WIDGET_LIST_BOX_OPTION)) ||
      (parent->role == PLAINROOT_UI_WIDGET_SCROLL_AREA &&
       (!parent->children.empty() ||
        (child->role == PLAINROOT_UI_WIDGET_LIST_BOX &&
         !child->navigation_drawer) ||
        child->role == PLAINROOT_UI_WIDGET_LIST_BOX_OPTION ||
        child->role == PLAINROOT_UI_WIDGET_RADIO_BUTTON)) ||
      ((parent->role == PLAINROOT_UI_WIDGET_PADDING ||
        parent->role == PLAINROOT_UI_WIDGET_ALIGNMENT) &&
       !parent->children.empty()) ||
      (parent->role == PLAINROOT_UI_WIDGET_SPLIT_PANE &&
       parent->children.size() >= 2) ||
      (parent->role == PLAINROOT_UI_WIDGET_TABS &&
       child->role != PLAINROOT_UI_WIDGET_TAB) ||
      (parent->role == PLAINROOT_UI_WIDGET_TAB &&
       !parent->children.empty()) ||
      (parent->role == PLAINROOT_UI_WIDGET_TREE &&
       child->role != PLAINROOT_UI_WIDGET_TREE_ITEM) ||
      (parent->role == PLAINROOT_UI_WIDGET_TREE_ITEM &&
       child->role != PLAINROOT_UI_WIDGET_TREE_ROW &&
       child->role != PLAINROOT_UI_WIDGET_TREE_GROUP) ||
      (parent->role == PLAINROOT_UI_WIDGET_TREE_GROUP &&
       child->role != PLAINROOT_UI_WIDGET_TREE_ITEM &&
       child->role != PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR &&
       child->role != PLAINROOT_UI_WIDGET_LABEL) ||
      (parent->role == PLAINROOT_UI_WIDGET_TREE_ROW &&
       child->role == PLAINROOT_UI_WIDGET_TREE_ITEM) ||
      (parent->role == PLAINROOT_UI_WIDGET_TREE_ACTION_GROUP &&
       child->role != PLAINROOT_UI_WIDGET_BUTTON) ||
      (parent->role != PLAINROOT_UI_WIDGET_TABS &&
       child->role == PLAINROOT_UI_WIDGET_TAB) ||
      parent->owner != child->owner ||
      !plainroot::ui::widgets::owns_widget(parent->owner, parent) ||
      !plainroot::ui::widgets::owns_widget(parent->owner, child) ||
      child->parent != nullptr || child->menu_owner != nullptr || parent->owner->root == child ||
      parent->pending_destroy || child->pending_destroy)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  for (auto* ancestor = parent; ancestor != nullptr;
       ancestor = ancestor->parent ? ancestor->parent : ancestor->menu_owner)
    if (ancestor == child) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (parent->role == PLAINROOT_UI_WIDGET_RADIO_GROUP ||
      parent->role == PLAINROOT_UI_WIDGET_LIST_BOX ||
      parent->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP ||
      parent->role == PLAINROOT_UI_WIDGET_DROPDOWN) {
    for (const auto* existing : parent->children)
      if (existing->radio_value == child->radio_value)
        return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }
  try {
    if (parent->role == PLAINROOT_UI_WIDGET_FORM_FIELD &&
        !child->form_supporting_text) {
      const auto supporting = std::find_if(
          parent->children.begin(), parent->children.end(),
          [](const plainroot_ui_widget* existing) {
            return existing->form_supporting_text;
          });
      parent->children.insert(supporting, child);
    } else {
      parent->children.push_back(child);
    }
    child->parent = parent;
    if (parent->role == PLAINROOT_UI_WIDGET_FORM_FIELD && !child->form_supporting_text &&
        child->role != PLAINROOT_UI_WIDGET_LABEL) {
      child->accessible_name = parent->form_label;
    }
    plainroot::ui::widgets::queue_accessibility_change_internal(
        parent->owner, parent->accessibility_id,
        PLAINROOT_UI_ACCESSIBILITY_CHANGE_TREE);
    plainroot::ui::widgets::mark_dirty(parent->owner);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

plainroot_ui_result_v1 plainroot_ui_widget_set_text_direction_v1(
    plainroot_ui_widget* widget, uint32_t text_direction) {
  if (widget == nullptr ||
      (text_direction != PLAINROOT_UI_TEXT_DIRECTION_INHERIT &&
       text_direction != PLAINROOT_UI_TEXT_LTR &&
       text_direction != PLAINROOT_UI_TEXT_RTL &&
       (text_direction != PLAINROOT_UI_TEXT_DIRECTION_AUTO ||
        widget->role != PLAINROOT_UI_WIDGET_RICH_TEXT)) ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (widget->text_direction == text_direction) return PLAINROOT_UI_RESULT_OK;
  widget->text_direction = text_direction;
  plainroot::ui::widgets::mark_dirty(widget->owner);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_widget_remove_child_v1(
    plainroot_ui_widget* parent, plainroot_ui_widget* child) {
  if (parent == nullptr || child == nullptr ||
      !plainroot::ui::widgets::is_container(parent) ||
      !plainroot::ui::widgets::owns_widget(parent->owner, parent) ||
      !plainroot::ui::widgets::owns_widget(parent->owner, child) ||
      child->parent != parent)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const auto contains = [](const auto& self, const plainroot_ui_widget* root,
                           const plainroot_ui_widget* target) -> bool {
    if (root == target) return true;
    for (const auto* descendant : root->children)
      if (self(self, descendant, target)) return true;
    return false;
  };
  auto* context = parent->owner;
  plainroot::ui::widgets::context_operation_scope operation(context);
  if (context->middle_owner != nullptr && contains(contains, child, context->middle_owner))
    plainroot::ui::widgets::cancel_middle_internal(context);
  if (context->clear_pending || child->parent != parent)
    return PLAINROOT_UI_RESULT_OK;
  const uint64_t detached_node_id = child->accessibility_id;
  const uint64_t focused_node_id = context->focused != nullptr &&
          contains(contains, child, context->focused)
      ? context->focused->accessibility_id
      : 0;
  const auto reset_if_detached = [&](plainroot_ui_widget*& state) {
    if (state != nullptr && contains(contains, child, state)) state = nullptr;
  };
  // Input and tooltip state retain pointers independently of the parent tree.
  reset_if_detached(context->focused);
  reset_if_detached(context->hovered);
  reset_if_detached(context->tooltip_target);
  reset_if_detached(context->tooltip_visible);
  reset_if_detached(context->pressed);
  if (context->rubber_band.area && contains(contains, child, context->rubber_band.area))
    context->rubber_band = {};
  reset_if_detached(context->keyboard_pressed);
  reset_if_detached(context->scroll_drag_widget);
  reset_if_detached(context->last_text_click_widget);
  context->pending_clicks.erase(
      std::remove_if(context->pending_clicks.begin(), context->pending_clicks.end(),
                     [&](const auto& click) { return contains(contains, child, click.widget); }),
      context->pending_clicks.end());
  for (auto& owned : context->widgets) {
    if (owned->responsive_saved_focus != nullptr &&
        contains(contains, child, owned->responsive_saved_focus))
      owned->responsive_saved_focus = nullptr;
  }
  if (context->focused == nullptr)
    context->focused_link_run = static_cast<size_t>(-1);
  if (context->pressed == nullptr)
    context->pressed_link_run = static_cast<size_t>(-1);
  if (context->keyboard_pressed == nullptr)
    context->keyboard_pressed_key = 0;
  if (context->tooltip_target == nullptr ||
      context->tooltip_visible == nullptr)
    context->tooltip_refresh_pending = false;
  if (context->last_text_click_widget == nullptr) {
    context->text_selection_dragging = false;
    context->text_drag_mode = 0;
    context->text_click_count = 0;
  }
  if (context->open_dropdown != nullptr &&
      contains(contains, child, context->open_dropdown)) {
    context->open_dropdown->dropdown_open = false;
    context->open_dropdown = nullptr;
  }
  if (context->open_menu != nullptr) {
    bool menu_detached = false;
    bool anchor_detached = false;
    for (auto* menu = context->open_menu; menu != nullptr;
         menu = menu->menu_parent) {
      menu_detached = menu_detached || contains(contains, child, menu);
      anchor_detached = anchor_detached ||
          (menu->menu_anchor != nullptr &&
           contains(contains, child, menu->menu_anchor)) ||
          (menu->menu_parent_item != nullptr &&
           contains(contains, child, menu->menu_parent_item));
    }
    if (menu_detached || anchor_detached) {
      plainroot::ui::widgets::menu_close_internal(context, false);
      if (anchor_detached) {
        for (auto& owned : context->widgets) {
          if (owned->role != PLAINROOT_UI_WIDGET_MENU) continue;
          if (owned->menu_anchor != nullptr &&
              contains(contains, child, owned->menu_anchor)) {
            owned->menu_anchor = nullptr;
            owned->menu_has_pointer_position = false;
          }
        }
      }
    }
  }
  if (child->role == PLAINROOT_UI_WIDGET_MENU_ITEM &&
      child->menu_submenu != nullptr) {
    auto* submenu = child->menu_submenu;
    if (submenu->menu_open && context->open_menu != nullptr) {
      bool active_descendant = false;
      for (auto* menu = context->open_menu; menu != nullptr;
           menu = menu->menu_parent)
        active_descendant = active_descendant || menu == submenu;
      if (active_descendant)
        plainroot::ui::widgets::menu_close_internal(context, false);
    }
    submenu->menu_parent = nullptr;
    submenu->menu_parent_item = nullptr;
    submenu->menu_anchor = nullptr;
    child->menu_submenu = nullptr;
  }
  auto found = std::find(parent->children.begin(), parent->children.end(), child);
  if (found == parent->children.end())
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (parent->role == PLAINROOT_UI_WIDGET_DISCLOSURE &&
      parent->disclosure_header_action == child)
    parent->disclosure_header_action = nullptr;
  if (parent->responsive_view_enabled) {
    parent->responsive_rules.erase(
        std::remove_if(parent->responsive_rules.begin(),
                       parent->responsive_rules.end(),
                       [child](const auto& rule) {
                         return rule.branch == child;
                       }),
        parent->responsive_rules.end());
    if (parent->responsive_default_branch == child)
      parent->responsive_default_branch = nullptr;
    parent->active_index = UINT32_MAX;
    parent->has_outgoing_view = false;
    parent->view_transition_animating = false;
  } else if (parent->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER ||
             parent->role == PLAINROOT_UI_WIDGET_TABS) {
    const auto removed_index = static_cast<uint32_t>(
        std::distance(parent->children.begin(), found));
    parent->has_outgoing_view = false;
    parent->view_transition_animating = false;
    if (removed_index < parent->active_index) {
      --parent->active_index;
    } else if (removed_index == parent->active_index &&
               parent->children.size() > 1) {
      parent->active_index = std::min<uint32_t>(
          parent->active_index,
          static_cast<uint32_t>(parent->children.size() - 2));
    }
    if (parent->children.empty()) parent->active_index = 0;
    if (parent->role == PLAINROOT_UI_WIDGET_TABS) {
      parent->tab_indicator_target =
          static_cast<float>(parent->active_index);
      if (parent->tab_indicator_initialized) {
        parent->tab_indicator_motion.value = parent->tab_indicator_target;
        parent->tab_indicator_motion.velocity = 0.0F;
      }
      parent->tab_indicator_animating = false;
    }
  }
  parent->children.erase(found);
  child->parent = nullptr;
  if (focused_node_id != 0)
    plainroot::ui::widgets::queue_accessibility_change_internal(
        context, focused_node_id, PLAINROOT_UI_ACCESSIBILITY_CHANGE_FOCUS);
  plainroot::ui::widgets::queue_accessibility_change_internal(
      context, detached_node_id, PLAINROOT_UI_ACCESSIBILITY_CHANGE_TREE);
  plainroot::ui::widgets::mark_dirty(context);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_widget_destroy_subtree_v1(
    plainroot_ui_widget* widget) {
  if (widget == nullptr ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  auto* const context = widget->owner;
  if (widget->pending_destroy || context->clear_pending)
    return PLAINROOT_UI_RESULT_OK;
  if (context->root == widget || modal_intersects_subtree(context, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  for (auto* ancestor = widget->parent ? widget->parent : widget->menu_owner; ancestor != nullptr;
       ancestor = ancestor->parent ? ancestor->parent : ancestor->menu_owner)
    if (ancestor->pending_destroy) return PLAINROOT_UI_RESULT_OK;

  plainroot::ui::widgets::queue_accessibility_change_internal(
      context, widget->accessibility_id, PLAINROOT_UI_ACCESSIBILITY_CHANGE_TREE);

  if (context->middle_owner != nullptr && subtree_contains_widget(widget, context->middle_owner)) {
    plainroot::ui::widgets::context_operation_scope operation(context);
    widget->pending_destroy = true;
    plainroot::ui::widgets::cancel_middle_internal(context);
    return PLAINROOT_UI_RESULT_OK;
  }
  if (context->operation_depth != 0) {
    widget->pending_destroy = true;
    return PLAINROOT_UI_RESULT_OK;
  }
  destroy_subtree_now(context, widget);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_context_set_root_v1(
    plainroot_ui_context* context, plainroot_ui_widget* root) {
  if (!plainroot::ui::widgets::owns_widget(context, root) ||
      !plainroot::ui::widgets::is_container(root) || root->parent != nullptr ||
      root->menu_owner != nullptr || root->pending_destroy)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (context->open_dropdown != nullptr && context->open_dropdown != root) {
    const auto contains = [](const auto& self, const plainroot_ui_widget* node,
                             const plainroot_ui_widget* target) -> bool {
      if (node == target) return true;
      for (const auto* child : node->children)
        if (self(self, child, target)) return true;
      return false;
    };
    if (!contains(contains, root, context->open_dropdown))
      (void)plainroot_ui_dropdown_set_open_v1(context->open_dropdown, 0);
  }
  if (context->open_menu != nullptr)
    plainroot::ui::widgets::menu_close_internal(context, false);
  const uint64_t old_root_id = context->root == nullptr
      ? 0
      : context->root->accessibility_id;
  plainroot::ui::widgets::context_operation_scope operation(context);
  if (context->root != root) {
    plainroot::ui::widgets::cancel_middle_internal(context);
    if (context->clear_pending || root->pending_destroy || root->parent != nullptr)
      return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    context->pending_clicks.clear();
    context->rubber_band = {};
  }
  context->root = root;
  if (old_root_id != root->accessibility_id)
    plainroot::ui::widgets::queue_accessibility_change_internal(
        context, 0, PLAINROOT_UI_ACCESSIBILITY_CHANGE_TREE);
  context->has_layout = false;
  plainroot::ui::widgets::mark_dirty(context);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_widget_set_flex_v1(
    plainroot_ui_widget* widget, float flex_weight) {
  if (widget == nullptr || !std::isfinite(flex_weight) || flex_weight < 0.0F)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  widget->flex_weight = flex_weight;
  plainroot::ui::widgets::mark_dirty(widget->owner);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_widget_set_corner_radius_v1(
    plainroot_ui_widget* widget, float corner_radius) {
  if (widget == nullptr || !std::isfinite(corner_radius) ||
      corner_radius < 0.0F || corner_radius > 256.0F ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  widget->corner_radius_override = corner_radius;
  plainroot::ui::widgets::mark_dirty(widget->owner);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_widget_reset_corner_radius_v1(
    plainroot_ui_widget* widget) {
  if (widget == nullptr ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  widget->corner_radius_override = -1.0F;
  plainroot::ui::widgets::mark_dirty(widget->owner);
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_widget_get_corner_radius_v1(
    const plainroot_ui_widget* widget, float* corner_radius,
    uint32_t* uses_theme_default) {
  if (widget == nullptr || corner_radius == nullptr ||
      uses_theme_default == nullptr ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool follows_theme = widget->corner_radius_override < 0.0F;
  *corner_radius = follows_theme ? widget->owner->theme.control_radius
                                 : widget->corner_radius_override;
  *uses_theme_default = follows_theme ? 1U : 0U;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_widget_set_text_v1(
    plainroot_ui_widget* widget, const char* utf8, uint32_t utf8_length) {
  if (widget == nullptr || plainroot::ui::widgets::is_container(widget) ||
      widget->icon_button ||
      widget->role == PLAINROOT_UI_WIDGET_ICON ||
      widget->role == PLAINROOT_UI_WIDGET_RICH_TEXT ||
      widget->role == PLAINROOT_UI_WIDGET_TABLE ||
      (utf8_length != 0 && utf8 == nullptr))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::string text(utf8 == nullptr ? "" : utf8, utf8_length);
    const auto result = plainroot::ui::widgets::set_widget_text_internal(widget, text);
    if (result == PLAINROOT_UI_RESULT_OK &&
        (widget->role == PLAINROOT_UI_WIDGET_TEXT_FIELD ||
         widget->role == PLAINROOT_UI_WIDGET_TEXT_AREA)) {
      widget->cursor = widget->selection_anchor = widget->text.size();
      plainroot::ui::widgets::ensure_text_area_cursor_visible_internal(widget);
    }
    return result;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

plainroot_ui_result_v1 plainroot_ui_widget_set_accessible_name_v1(
    plainroot_ui_widget* widget, const char* utf8, uint32_t utf8_length) {
  if (widget == nullptr || (utf8_length != 0 && utf8 == nullptr) ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    widget->accessible_name.assign(utf8 == nullptr ? "" : utf8, utf8_length);
    plainroot::ui::widgets::mark_dirty(widget->owner);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

plainroot_ui_result_v1 plainroot_ui_widget_set_accessible_description_v1(
    plainroot_ui_widget* widget, const char* utf8, uint32_t utf8_length) {
  if (widget == nullptr || (utf8_length != 0 && utf8 == nullptr) ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  try {
    widget->accessible_description.assign(utf8 == nullptr ? "" : utf8,
                                          utf8_length);
    plainroot::ui::widgets::mark_dirty(widget->owner);
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

plainroot_ui_result_v1 plainroot_ui_widget_bounds_v1(
    const plainroot_ui_widget* widget, plainroot_ui_rect_v1* bounds) {
  if (widget == nullptr || bounds == nullptr ||
      bounds->struct_size < sizeof(*bounds) ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (!widget->owner->has_layout)
    return PLAINROOT_UI_RESULT_INSUFFICIENT_SPACE;
  const uint32_t output_size = bounds->struct_size;
  *bounds = widget->bounds;
  bounds->struct_size = output_size;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_widget_visual_bounds_v1(
    const plainroot_ui_widget* widget, plainroot_ui_rect_v1* bounds) {
  const auto result = plainroot_ui_widget_bounds_v1(widget, bounds);
  if (result != PLAINROOT_UI_RESULT_OK) return result;
  *bounds = widget->role == PLAINROOT_UI_WIDGET_TREE_ITEM
      ? plainroot::ui::widgets::accessible_widget_geometry(widget).bounds
      : plainroot::ui::widgets::accessible_geometry(widget, *bounds).bounds;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_context_get_accessibility_root_v1(
    const plainroot_ui_context* context, const plainroot_ui_widget** root) {
  if (context == nullptr || root == nullptr)
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *root = context->root;
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_widget_get_accessibility_id_v1(
    const plainroot_ui_widget* widget, uint64_t* node_id) {
  if (widget == nullptr || node_id == nullptr ||
      widget->accessibility_decorative ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *node_id = widget->accessibility_id;
  return PLAINROOT_UI_RESULT_OK;
}

static bool accessible_content_hidden(const plainroot_ui_widget* widget) {
  if (widget->role == PLAINROOT_UI_WIDGET_DROPDOWN) return !widget->dropdown_open;
  if (widget->role == PLAINROOT_UI_WIDGET_MENU) return !widget->menu_open;
  if (widget->role == PLAINROOT_UI_WIDGET_TAB && widget->parent &&
      widget->parent->role == PLAINROOT_UI_WIDGET_TABS) {
    const auto* tabs = widget->parent;
    return tabs->active_index >= tabs->children.size() ||
        tabs->children[tabs->active_index] != widget;
  }
  return false;
}

plainroot_ui_result_v1 plainroot_ui_widget_accessibility_child_count_v1(
    const plainroot_ui_widget* widget, size_t* child_count) {
  if (widget == nullptr || child_count == nullptr ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (accessible_content_hidden(widget)) {
    *child_count = 0;
    return PLAINROOT_UI_RESULT_OK;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER) {
    *child_count = accessible_switcher_child(widget) != nullptr ? 1U : 0U;
    return PLAINROOT_UI_RESULT_OK;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_TREE_ITEM) {
    size_t count = 0;
    for (auto* child : widget->children) {
      if (child->role == PLAINROOT_UI_WIDGET_TREE_ROW) {
        const auto action_group = std::find_if(
            child->children.begin(), child->children.end(),
            [](const auto* row_child) {
              return row_child->role ==
                  PLAINROOT_UI_WIDGET_TREE_ACTION_GROUP;
            });
        if (action_group != child->children.end() &&
            (*action_group)->presence_visible &&
            std::any_of((*action_group)->children.begin(),
                        (*action_group)->children.end(),
                        [](const auto* action) {
                          return action->presence_visible;
                        }))
          ++count;
        continue;
      }
      if (!child->presence_visible) continue;
      ++count;
    }
    *child_count = count;
    return PLAINROOT_UI_RESULT_OK;
  }
  *child_count = static_cast<size_t>(std::count_if(
      widget->children.begin(), widget->children.end(),
      [widget](const plainroot_ui_widget* child) {
        return child->presence_visible && !child->accessibility_decorative &&
            (widget->role != PLAINROOT_UI_WIDGET_DISCLOSURE || widget->expanded ||
             child == widget->disclosure_header_action);
      }));
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_widget_accessibility_child_at_v1(
    const plainroot_ui_widget* widget, size_t index,
    const plainroot_ui_widget** child) {
  if (widget == nullptr || child == nullptr ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (accessible_content_hidden(widget)) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER) {
    const auto* active = accessible_switcher_child(widget);
    if (index != 0 || active == nullptr) return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
    *child = active;
    return PLAINROOT_UI_RESULT_OK;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_TREE_ITEM) {
    for (auto* candidate : widget->children) {
      if (candidate->role == PLAINROOT_UI_WIDGET_TREE_ROW) {
        const auto action_group = std::find_if(
            candidate->children.begin(), candidate->children.end(),
            [](const auto* row_child) {
              return row_child->role ==
                  PLAINROOT_UI_WIDGET_TREE_ACTION_GROUP;
            });
        if (action_group == candidate->children.end() ||
            !(*action_group)->presence_visible ||
            std::none_of((*action_group)->children.begin(),
                         (*action_group)->children.end(),
                         [](const auto* action) {
                           return action->presence_visible;
                         }))
          continue;
        if (index-- == 0U) {
          *child = *action_group;
          return PLAINROOT_UI_RESULT_OK;
        }
        continue;
      }
      if (!candidate->presence_visible) continue;
      if (index-- == 0U) {
        *child = candidate;
        return PLAINROOT_UI_RESULT_OK;
      }
    }
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  }
  for (auto* candidate : widget->children) {
    if (!candidate->presence_visible || candidate->accessibility_decorative) continue;
    if (widget->role == PLAINROOT_UI_WIDGET_DISCLOSURE && !widget->expanded &&
        candidate != widget->disclosure_header_action)
      continue;
    if (index-- == 0U) {
      *child = candidate;
      return PLAINROOT_UI_RESULT_OK;
    }
  }
  return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
}

plainroot_ui_result_v1 plainroot_ui_context_next_accessibility_event_v1(
    plainroot_ui_context* context,
    plainroot_ui_accessibility_event_v1* event) {
  if (context == nullptr || event == nullptr ||
      event->struct_size < sizeof(*event))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const uint32_t output_size = event->struct_size;
  *event = {};
  event->struct_size = output_size;
  if (context->accessibility_events.empty()) {
    if (context->accessibility_tree_changed) {
      context->accessibility_tree_changed = false;
      event->changes = PLAINROOT_UI_ACCESSIBILITY_CHANGE_TREE;
    }
    context->last_accessibility_message.clear();
    return PLAINROOT_UI_RESULT_OK;
  }
  auto pending = std::move(context->accessibility_events.front());
  context->accessibility_events.pop_front();
  event->node_id = pending.node_id;
  event->changes = pending.changes;
  event->priority = pending.priority;
  if (!pending.message.empty()) {
    context->last_accessibility_message = std::move(pending.message);
    event->message_utf8 = context->last_accessibility_message.data();
    event->message_length = static_cast<uint32_t>(
        context->last_accessibility_message.size());
  } else {
    context->last_accessibility_message.clear();
  }
  return PLAINROOT_UI_RESULT_OK;
}

plainroot_ui_result_v1 plainroot_ui_context_announce_accessibility_v1(
    plainroot_ui_context* context, const plainroot_ui_widget* source,
    const char* message_utf8, uint32_t message_length, uint32_t priority) {
  if (context == nullptr || message_utf8 == nullptr || message_length == 0 ||
      message_length > 4096 ||
      (priority != PLAINROOT_UI_ACCESSIBILITY_ANNOUNCEMENT_POLITE &&
       priority != PLAINROOT_UI_ACCESSIBILITY_ANNOUNCEMENT_ASSERTIVE) ||
      (source != nullptr &&
       (source->owner != context ||
        !plainroot::ui::widgets::owns_widget(context, source))))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  constexpr size_t kMaximumQueuedAccessibilityEvents = 256;
  if (context->accessibility_events.size() >=
      kMaximumQueuedAccessibilityEvents)
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  try {
    plainroot_ui_accessibility_event_data event;
    event.node_id = source == nullptr ? 0 : source->accessibility_id;
    event.changes = PLAINROOT_UI_ACCESSIBILITY_CHANGE_ANNOUNCEMENT;
    event.priority = priority;
    event.message.assign(message_utf8, message_length);
    ++context->accessibility_revision;
    context->accessibility_events.push_back(std::move(event));
    return PLAINROOT_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return PLAINROOT_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  }
}

plainroot_ui_result_v1 plainroot_ui_widget_accessibility_v1(
    const plainroot_ui_widget* widget,
    plainroot_ui_accessibility_info_v1* information) {
  if (widget == nullptr || information == nullptr ||
      information->struct_size < offsetof(plainroot_ui_accessibility_info_v1,
                                           value) ||
      widget->accessibility_decorative ||
      !plainroot::ui::widgets::owns_widget(widget->owner, widget))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const uint32_t struct_size = information->struct_size;
  information->role = widget->navigation_drawer_item
      ? static_cast<uint32_t>(PLAINROOT_UI_WIDGET_NAVIGATION_DRAWER_ITEM)
      : widget->role;
  if (widget->accessibility_role_override != 0)
    information->role = widget->accessibility_role_override;
  bool enabled = true;
  for (auto* current = widget; current != nullptr; current = current->parent)
    enabled = enabled && current->enabled;
  information->state = enabled ? PLAINROOT_UI_WIDGET_STATE_ENABLED
                               : PLAINROOT_UI_WIDGET_STATE_DISABLED;
  if (plainroot::ui::widgets::accessible_widget_geometry(widget).showing)
    information->state |= PLAINROOT_UI_WIDGET_STATE_SHOWING;
  if ((widget->role == PLAINROOT_UI_WIDGET_TREE_ITEM ||
       widget->role == PLAINROOT_UI_WIDGET_TREE_ROW) &&
      widget->tree_owner != nullptr && widget->tree_owner->tree_state != nullptr) {
    const auto* tree_state = widget->tree_owner->tree_state.get();
    const auto found = tree_state->nodes.find(widget->tree_node_id);
    if (found != tree_state->nodes.end()) {
      const auto& node = found->second;
      if (node.can_have_children && node.expanded)
        information->state |= PLAINROOT_UI_WIDGET_STATE_EXPANDED;
      if (node.children_state == PLAINROOT_UI_TREE_CHILDREN_LOADING)
        information->state |= PLAINROOT_UI_WIDGET_STATE_BUSY;
      if (tree_state->selected_id == node.id)
        information->state |= PLAINROOT_UI_WIDGET_STATE_SELECTED;
      if (tree_state->focused_id == node.id)
        information->state |= PLAINROOT_UI_WIDGET_STATE_FOCUSED;
    }
  } else if (widget->role == PLAINROOT_UI_WIDGET_TREE_GROUP &&
             widget->tree_owner != nullptr &&
             widget->tree_owner->tree_state != nullptr) {
    const auto* tree_state = widget->tree_owner->tree_state.get();
    const auto found = tree_state->nodes.find(widget->tree_node_id);
    if (found != tree_state->nodes.end() &&
        found->second.children_state == PLAINROOT_UI_TREE_CHILDREN_LOADING)
      information->state |= PLAINROOT_UI_WIDGET_STATE_BUSY;
  }
  if (widget->role == PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR &&
      !widget->progress_determinate)
    information->state |= PLAINROOT_UI_WIDGET_STATE_BUSY;
  if ((widget->role == PLAINROOT_UI_WIDGET_CHECKBOX ||
       widget->role == PLAINROOT_UI_WIDGET_SWITCH ||
       (widget->role == PLAINROOT_UI_WIDGET_CHIP &&
        widget->chip_type == PLAINROOT_UI_CHIP_FILTER) ||
       widget->toggle_icon_button || widget->selection_tile || widget->menu_item_check) && widget->checked)
    information->state |= PLAINROOT_UI_WIDGET_STATE_CHECKED;
  if (widget->role == PLAINROOT_UI_WIDGET_FORM_FIELD &&
      !widget->form_error.empty())
    information->state |= PLAINROOT_UI_WIDGET_STATE_INVALID;
  bool menu_anchor_open = false;
  for (auto* menu = widget->owner->open_menu; menu != nullptr;
       menu = menu->menu_parent)
    menu_anchor_open = menu_anchor_open ||
        (menu->menu_open &&
         (menu->menu_anchor == widget || menu->menu_parent_item == widget));
  if ((widget->role == PLAINROOT_UI_WIDGET_DROPDOWN && widget->dropdown_open) ||
      (widget->role == PLAINROOT_UI_WIDGET_MENU && widget->menu_open) ||
      menu_anchor_open ||
      (widget->role == PLAINROOT_UI_WIDGET_MENU_ITEM &&
       widget->menu_submenu != nullptr && widget->menu_submenu->menu_open) ||
      (widget->role == PLAINROOT_UI_WIDGET_DISCLOSURE && widget->expanded))
    information->state |= PLAINROOT_UI_WIDGET_STATE_EXPANDED;
  if ((widget->role == PLAINROOT_UI_WIDGET_RADIO_BUTTON ||
       widget->role == PLAINROOT_UI_WIDGET_BUTTON_GROUP_OPTION ||
       widget->role == PLAINROOT_UI_WIDGET_LIST_BOX_OPTION) &&
       widget->parent != nullptr && widget->parent->has_selected_value &&
       widget->parent->selected_value == widget->radio_value)
    information->state |= PLAINROOT_UI_WIDGET_STATE_SELECTED;
  if (widget->selection_tile && widget->checked)
    information->state |= PLAINROOT_UI_WIDGET_STATE_SELECTED;
  if (widget->role == PLAINROOT_UI_WIDGET_MENU_ITEM &&
      widget->menu_item_radio && widget->menu_item_selected)
    information->state |= PLAINROOT_UI_WIDGET_STATE_SELECTED;
  if (widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER &&
      widget->picker_has_selected_date)
    information->state |= PLAINROOT_UI_WIDGET_STATE_SELECTED;
  if (widget->role == PLAINROOT_UI_WIDGET_TAB &&
      widget->parent != nullptr &&
      widget->parent->role == PLAINROOT_UI_WIDGET_TABS) {
    const auto found = std::find(widget->parent->children.begin(),
                                 widget->parent->children.end(), widget);
    if (found != widget->parent->children.end() &&
        static_cast<uint32_t>(found - widget->parent->children.begin()) ==
            widget->parent->active_index)
      information->state |= PLAINROOT_UI_WIDGET_STATE_SELECTED;
  }
  if (widget->owner->focused == widget)
    information->state |= PLAINROOT_UI_WIDGET_STATE_FOCUSED;
  if (widget->owner->pressed == widget ||
      widget->owner->keyboard_pressed == widget)
    information->state |= PLAINROOT_UI_WIDGET_STATE_PRESSED;
  for (auto* current = widget->owner->hovered; current != nullptr;
       current = current->parent) {
    if (current == widget) {
      information->state |= PLAINROOT_UI_WIDGET_STATE_HOVERED;
      break;
    }
  }
  const char *name = widget->role == PLAINROOT_UI_WIDGET_FORM_FIELD
                                ? widget->form_label.c_str()
                            : !widget->accessible_name.empty()
                                ? widget->accessible_name.c_str()
                            : widget->field_mode == 2
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Password")
                            : widget->field_mode == 1 && widget->text.empty()
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Search")
                            : widget->role == PLAINROOT_UI_WIDGET_SPLIT_PANE
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Split pane")
                            : widget->role == PLAINROOT_UI_WIDGET_TABS
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Tabs")
                            : widget->responsive_view_enabled
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Responsive view")
                            : widget->role == PLAINROOT_UI_WIDGET_VIEW_SWITCHER
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "View switcher")
                            : widget->role == PLAINROOT_UI_WIDGET_CALLOUT
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Callout")
                            : widget->role == PLAINROOT_UI_WIDGET_DIVIDER
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Divider")
                            : widget->role == PLAINROOT_UI_WIDGET_TABLE
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Table")
                            : widget->role == PLAINROOT_UI_WIDGET_PAGINATION
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Pagination")
                            : widget->role == PLAINROOT_UI_WIDGET_LIST
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "List")
                            : widget->role == PLAINROOT_UI_WIDGET_LIST_ITEM
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "List item")
                            : widget->role == PLAINROOT_UI_WIDGET_MENU
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Menu")
                            : widget->role == PLAINROOT_UI_WIDGET_MENU_ITEM
                                ? widget->text.c_str()
                            : widget->role == PLAINROOT_UI_WIDGET_MENU_SEPARATOR
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Menu separator")
                            : widget->role == PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Progress indicator")
                            : widget->role == PLAINROOT_UI_WIDGET_SNACKBAR
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Snackbar")
                            : widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Date picker")
                            : widget->role == PLAINROOT_UI_WIDGET_TIME_PICKER
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Time picker")
                            : widget->role == PLAINROOT_UI_WIDGET_TREE
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Tree")
                            : widget->role == PLAINROOT_UI_WIDGET_TREE_ITEM
                                ? widget->accessible_name.c_str()
                            : widget->role == PLAINROOT_UI_WIDGET_TREE_GROUP
                                ? plainroot_i18n_gettext_v1("plainroot-ui", "Tree group")
                                : widget->text.c_str();
  information->name_utf8 = name;
  information->name_length = static_cast<uint32_t>(std::strlen(name));
  if (struct_size >= offsetof(plainroot_ui_accessibility_info_v1,
                              value_utf8)) {
    information->value = widget->role ==
                                 PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR
                             ? widget->progress_value
                             : (widget->role == PLAINROOT_UI_WIDGET_SLIDER ||
                                widget->role ==
                                    PLAINROOT_UI_WIDGET_NUMBER_STEPPER)
                                 ? static_cast<float>(widget->range_value)
                             : widget->role == PLAINROOT_UI_WIDGET_TIME_PICKER
                                 ? static_cast<float>(widget->picker_hour * 60U +
                                                      widget->picker_minute)
                                 : 0.0F;
    information->has_value =
        (widget->role == PLAINROOT_UI_WIDGET_PROGRESS_INDICATOR &&
         widget->progress_determinate) ||
                widget->role == PLAINROOT_UI_WIDGET_SLIDER ||
                widget->role == PLAINROOT_UI_WIDGET_NUMBER_STEPPER ||
                widget->role == PLAINROOT_UI_WIDGET_TIME_PICKER ||
                (widget->role == PLAINROOT_UI_WIDGET_DATE_PICKER &&
                 !widget->accessibility_value.empty())
            ? 1U : 0U;
  }
  if (struct_size >= offsetof(plainroot_ui_accessibility_info_v1, value_length) +
                         sizeof(information->value_length)) {
    information->value_utf8 = widget->accessibility_value.empty()
        ? nullptr : widget->accessibility_value.c_str();
    information->value_length = static_cast<uint32_t>(
        widget->accessibility_value.size());
  }
  if (struct_size >=
      offsetof(plainroot_ui_accessibility_info_v1, description_length) +
          sizeof(information->description_length)) {
    const std::string *description = &widget->accessible_description;
    if (description->empty())
      description = &widget->badge_accessible_description;
    if (description->empty())
      description = widget->tooltip_supporting_text.empty()
          ? &widget->tooltip_text : &widget->tooltip_supporting_text;
    if (description->empty() && widget->role == PLAINROOT_UI_WIDGET_DROPDOWN &&
        widget->has_selected_value && widget->text != name)
      description = &widget->text;
    information->description_utf8 =
        description->empty() ? nullptr : description->c_str();
    information->description_length = static_cast<uint32_t>(
        description->size());
  }
  if (struct_size >= offsetof(plainroot_ui_accessibility_info_v1, set_size) +
                         sizeof(information->set_size)) {
    information->level = 0;
    information->position_in_set = 0;
    information->set_size = 0;
    if (widget->role == PLAINROOT_UI_WIDGET_TREE_ITEM &&
        widget->tree_owner != nullptr) {
      plainroot_ui_tree_node_info_v1 node_info{};
      node_info.struct_size = sizeof(node_info);
      if (plainroot_ui_tree_get_node_info_v1(
              widget->tree_owner, widget->tree_node_id, &node_info) ==
          PLAINROOT_UI_RESULT_OK) {
        information->level = node_info.level;
        information->position_in_set =
            static_cast<uint32_t>(node_info.sibling_index + 1U);
        information->set_size = static_cast<uint32_t>(node_info.sibling_count);
      }
    }
  }
  information->struct_size = struct_size;
  return PLAINROOT_UI_RESULT_OK;
}

}  // extern "C"
