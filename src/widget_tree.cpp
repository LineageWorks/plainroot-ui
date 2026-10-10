#include "widgets_internal.hpp"
#include "widget_rich_text_internal.hpp"

#include <lattice/ui/style.h>

#include "geometry.hpp"

#include <algorithm>
#include <cmath>
#include <new>
#include <utility>

namespace lattice::ui::widgets {

bool owns_widget(const lattice_ui_context* context,
                 const lattice_ui_widget* widget) {
  if (context == nullptr || widget == nullptr || widget->owner != context)
    return false;
  for (const auto& owned : context->widgets)
    if (owned.get() == widget) return true;
  return false;
}

bool is_container(const lattice_ui_widget* widget) {
  return widget != nullptr &&
         (widget->role == LATTICE_UI_WIDGET_CONTAINER ||
          widget->role == LATTICE_UI_WIDGET_RADIO_GROUP ||
          widget->role == LATTICE_UI_WIDGET_BUTTON_GROUP ||
          widget->role == LATTICE_UI_WIDGET_LIST_BOX ||
          widget->role == LATTICE_UI_WIDGET_DROPDOWN ||
          widget->role == LATTICE_UI_WIDGET_SCROLL_AREA ||
          widget->role == LATTICE_UI_WIDGET_FORM_FIELD ||
          widget->role == LATTICE_UI_WIDGET_PADDING ||
          widget->role == LATTICE_UI_WIDGET_ALIGNMENT ||
          widget->role == LATTICE_UI_WIDGET_GRID ||
          widget->role == LATTICE_UI_WIDGET_OVERLAY ||
          widget->role == LATTICE_UI_WIDGET_WRAP ||
          widget->role == LATTICE_UI_WIDGET_SPLIT_PANE ||
          widget->role == LATTICE_UI_WIDGET_VIEW_SWITCHER ||
          widget->role == LATTICE_UI_WIDGET_TABS ||
          widget->role == LATTICE_UI_WIDGET_TAB ||
          widget->role == LATTICE_UI_WIDGET_CALLOUT ||
          widget->role == LATTICE_UI_WIDGET_DISCLOSURE);
}

lattice_ui_widget* create_widget_internal(lattice_ui_context* context,
                                          uint32_t role,
                                          float flex_weight) {
  if (context == nullptr || !std::isfinite(flex_weight) || flex_weight < 0.0F)
    return nullptr;
  try {
    auto widget = std::make_unique<lattice_ui_widget>();
    widget->owner = context;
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

lattice_ui_result_v1 set_widget_text_internal(lattice_ui_widget* widget,
                                              const std::string& text) {
  if (widget != nullptr && widget->role == LATTICE_UI_WIDGET_TEXT_AREA)
    return set_text_area_internal(widget, text);
  lattice_render_text_layout* layout = nullptr;
  lattice_render_text_metrics_v1 metrics{};
  metrics.struct_size = sizeof(metrics);
  const auto result = make_text_layout(widget->owner, text,
                                      widget->owner->text_context, &layout,
                                      &metrics);
  if (result != LATTICE_UI_RESULT_OK) return result;
  lattice_render_text_layout* display_layout = nullptr;
  if (widget->field_mode == 2) {
    std::string masked;
    for (const unsigned char byte : text)
      if ((byte & 0xC0u) != 0x80u) masked += "\xE2\x80\xA2";
    lattice_render_text_metrics_v1 display_metrics{};
    display_metrics.struct_size = sizeof(display_metrics);
    const auto display_result = make_text_layout(
        widget->owner, masked, widget->owner->text_context, &display_layout,
        &display_metrics);
    if (display_result != LATTICE_UI_RESULT_OK) {
      lattice_render_text_layout_destroy(layout);
      return display_result;
    }
    widget->display_metrics = display_metrics;
  } else {
    widget->display_metrics = metrics;
  }
  widget->text = text;
  lattice_render_text_layout_destroy(widget->text_layout);
  lattice_render_text_layout_destroy(widget->display_layout);
  widget->text_layout = layout;
  widget->display_layout = display_layout;
  widget->text_metrics = metrics;
  mark_dirty(widget->owner);
  return LATTICE_UI_RESULT_OK;
}

void mark_dirty(lattice_ui_context* context) {
  context->laid_out = false;
}

}  // namespace lattice::ui::widgets

extern "C" lattice_ui_result_v1 lattice_ui_widget_set_render_callback_v1(
    lattice_ui_widget* widget, lattice_ui_widget_render_fn callback,
    void* user_data) {
  if (widget == nullptr || widget->owner == nullptr)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  widget->render_callback = callback;
  widget->callback_data = user_data;
  lattice::ui::widgets::mark_dirty(widget->owner);
  return LATTICE_UI_RESULT_OK;
}

namespace {

constexpr float kSpacingMultipliers[LATTICE_UI_SPACING_COUNT_V2] = {
    0.0F, 0.5F, 1.0F, 1.5F, 2.0F, 3.0F, 4.0F, 6.0F};

void sync_semantic_colors_from_legacy(lattice_ui_context* context,
                                      const lattice_ui_theme_v1& theme) {
  for (uint32_t role = 0; role < LATTICE_UI_COLOR_ROLE_COUNT; ++role)
    std::copy(theme.colors[role], theme.colors[role] + 4,
              context->semantic_colors[role].begin());
  const auto copy = [context, &theme](uint32_t target, uint32_t source) {
    std::copy(theme.colors[source], theme.colors[source] + 4,
              context->semantic_colors[target].begin());
  };
  copy(LATTICE_UI_COLOR_PRIMARY_V3, LATTICE_UI_COLOR_ACCENT);
  copy(LATTICE_UI_COLOR_ON_PRIMARY_V3, LATTICE_UI_COLOR_ON_ACCENT);
  copy(LATTICE_UI_COLOR_ERROR_V3, LATTICE_UI_COLOR_DANGER);
  copy(LATTICE_UI_COLOR_SURFACE_V3, LATTICE_UI_COLOR_CANVAS);
  copy(LATTICE_UI_COLOR_ON_SURFACE_V3, LATTICE_UI_COLOR_TEXT_PRIMARY);
  copy(LATTICE_UI_COLOR_SURFACE_VARIANT_V3,
       LATTICE_UI_COLOR_SURFACE_VARIANT);
  copy(LATTICE_UI_COLOR_ON_SURFACE_VARIANT_V3,
       LATTICE_UI_COLOR_TEXT_SECONDARY);
  copy(LATTICE_UI_COLOR_SURFACE_CONTAINER_LOW_V3,
       LATTICE_UI_COLOR_SURFACE);
  copy(LATTICE_UI_COLOR_SURFACE_CONTAINER_V3,
       LATTICE_UI_COLOR_SURFACE_VARIANT);
  copy(LATTICE_UI_COLOR_OUTLINE_V3, LATTICE_UI_COLOR_TEXT_SECONDARY);
  copy(LATTICE_UI_COLOR_OUTLINE_VARIANT_V3,
       LATTICE_UI_COLOR_SURFACE_VARIANT);
}

void reset_semantic_colors_from_legacy(lattice_ui_context* context,
                                       const lattice_ui_theme_v1& theme) {
  const float average = (theme.colors[LATTICE_UI_COLOR_CANVAS][0] +
                         theme.colors[LATTICE_UI_COLOR_CANVAS][1] +
                         theme.colors[LATTICE_UI_COLOR_CANVAS][2]) / 3.0F;
  lattice_ui_theme_v3 defaults{};
  defaults.struct_size = sizeof(defaults);
  const uint32_t preset = average < 0.5F ? LATTICE_UI_THEME_DARK
                                          : LATTICE_UI_THEME_LIGHT;
  if (lattice_ui_theme_default_v3(preset, &defaults) == LATTICE_UI_RESULT_OK) {
    for (uint32_t role = 0; role < LATTICE_UI_COLOR_ROLE_COUNT_V3; ++role)
      std::copy(defaults.colors[role], defaults.colors[role] + 4,
                context->semantic_colors[role].begin());
  }
  sync_semantic_colors_from_legacy(context, theme);
}

lattice_ui_widget* create_text_widget(lattice_ui_context* context,
                                     const char* utf8, uint32_t utf8_length,
                                     uint32_t role, uint32_t color_role,
                                     float flex_weight,
                                     lattice_ui_button_activated_fn callback,
                                     void* callback_data) {
  if (context == nullptr || (utf8_length != 0 && utf8 == nullptr) ||
      color_role >= LATTICE_UI_COLOR_ROLE_COUNT_V3)
    return nullptr;
  try {
    std::string text(utf8 == nullptr ? "" : utf8, utf8_length);
    lattice_render_text_layout* layout = nullptr;
    lattice_render_text_metrics_v1 metrics{};
    metrics.struct_size = sizeof(metrics);
    auto result = lattice::ui::widgets::make_text_layout(
        context, text, context->text_context, &layout, &metrics);
    if (result != LATTICE_UI_RESULT_OK) return nullptr;
    auto* widget = lattice::ui::widgets::create_widget_internal(context, role,
                                                                 flex_weight);
    if (widget == nullptr) {
      lattice_render_text_layout_destroy(layout);
      return nullptr;
    }
    widget->text = std::move(text);
    widget->text_layout = layout;
    widget->text_metrics = metrics;
    widget->color_role = color_role;
    widget->callback = callback;
    widget->callback_data = callback_data;
    return widget;
  } catch (...) {
    return nullptr;
  }
}

lattice_ui_context* create_context(
    const lattice_ui_context_options_v1* options,
    const lattice_render_text_variation_v1* variations,
    size_t variation_count, bool use_variation_options,
    const lattice_ui_theme_v2* theme_v2 = nullptr) {
  if (options == nullptr || options->struct_size < sizeof(*options) ||
      options->font_data == nullptr || options->font_data_size == 0 ||
      (options->text_direction != LATTICE_UI_TEXT_LTR &&
       options->text_direction != LATTICE_UI_TEXT_RTL))
    return nullptr;
  try {
    auto context = std::make_unique<lattice_ui_context>();
    if (theme_v2 != nullptr) {
      if (lattice_ui_theme_validate_v2(theme_v2) != LATTICE_UI_RESULT_OK)
        return nullptr;
      context->theme = theme_v2->base;
      context->theme.spacing = theme_v2->spacing[LATTICE_UI_SPACE_2];
      std::copy(theme_v2->spacing,
                theme_v2->spacing + LATTICE_UI_SPACING_COUNT_V2,
                context->spacing_tokens.begin());
    } else if (options->theme != nullptr) {
      if (lattice_ui_theme_validate_v1(options->theme) != LATTICE_UI_RESULT_OK)
        return nullptr;
      context->theme = *options->theme;
    } else {
      context->theme.struct_size = sizeof(context->theme);
      if (lattice_ui_theme_default_v1(LATTICE_UI_THEME_DARK,
                                      &context->theme) != LATTICE_UI_RESULT_OK)
        return nullptr;
    }
    if (theme_v2 == nullptr) {
      for (uint32_t index = 0; index < LATTICE_UI_SPACING_COUNT_V2; ++index)
        context->spacing_tokens[index] =
            context->theme.spacing * kSpacingMultipliers[index];
    }
    reset_semantic_colors_from_legacy(context.get(), context->theme);
    context->text_direction = options->text_direction;
    context->language = options->language == nullptr ? "" : options->language;
    if (use_variation_options) {
      lattice_render_text_context_options_v2 text_options{};
      text_options.struct_size = sizeof(text_options);
      text_options.font_data = options->font_data;
      text_options.font_data_size = options->font_data_size;
      text_options.face_index = options->font_face_index;
      text_options.variations = variations;
      text_options.variation_count = variation_count;
      context->text_context =
          lattice_render_text_context_create_v2(&text_options);
    } else {
      lattice_render_text_context_options_v1 text_options{};
      text_options.struct_size = sizeof(text_options);
      text_options.font_data = options->font_data;
      text_options.font_data_size = options->font_data_size;
      text_options.face_index = options->font_face_index;
      context->text_context =
          lattice_render_text_context_create_v1(&text_options);
    }
    if (context->text_context == nullptr) return nullptr;
    return context.release();
  } catch (...) {
    return nullptr;
  }
}

}  // namespace

extern "C" {

lattice_ui_context* lattice_ui_context_create_v1(
    const lattice_ui_context_options_v1* options) {
  return create_context(options, nullptr, 0, false);
}

lattice_ui_context* lattice_ui_context_create_v2(
    const lattice_ui_context_options_v2* options) {
  if (options == nullptr || options->struct_size < sizeof(*options) ||
      options->base.struct_size < sizeof(options->base))
    return nullptr;
  return create_context(&options->base, options->font_variations,
                        options->font_variation_count, true);
}

lattice_ui_context* lattice_ui_context_create_v3(
    const lattice_ui_context_options_v3* options) {
  if (options == nullptr || options->struct_size < sizeof(*options) ||
      options->base.struct_size < sizeof(options->base) ||
      options->base.base.struct_size < sizeof(options->base.base))
    return nullptr;
  return create_context(&options->base.base, options->base.font_variations,
                        options->base.font_variation_count, true,
                        options->theme);
}

lattice_ui_context* lattice_ui_context_create_v4(
    const lattice_ui_context_options_v4* options) {
  if (options == nullptr || options->struct_size < sizeof(*options) ||
      options->base.struct_size < sizeof(options->base) ||
      options->base.base.struct_size < sizeof(options->base.base) ||
      options->base.base.base.struct_size < sizeof(options->base.base.base))
    return nullptr;
  if (options->theme == nullptr)
    return lattice_ui_context_create_v3(&options->base);
  if (lattice_ui_theme_validate_v3(options->theme) != LATTICE_UI_RESULT_OK)
    return nullptr;
  lattice_ui_context_options_v3 compatible = options->base;
  compatible.theme = &options->theme->base;
  auto* context = lattice_ui_context_create_v3(&compatible);
  if (context == nullptr) return nullptr;
  if (lattice_ui_context_set_theme_v3(context, options->theme) !=
      LATTICE_UI_RESULT_OK) {
    lattice_ui_context_destroy(context);
    return nullptr;
  }
  return context;
}

void lattice_ui_context_destroy(lattice_ui_context* context) { delete context; }

lattice_ui_result_v1 lattice_ui_context_clear(lattice_ui_context* context) {
  if (context == nullptr) return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  context->widgets.clear();
  context->root = nullptr;
  context->modal_root = nullptr;
  context->open_dropdown = nullptr;
  context->focused = nullptr;
  context->focused_link_run = static_cast<size_t>(-1);
  context->focus_before_modal = nullptr;
  context->pressed = nullptr;
  context->pressed_link_run = static_cast<size_t>(-1);
  context->dropdown_dismissed_on_pointer_down = false;
  context->modal_panel_bounds = {};
  context->modal_dismissed = nullptr;
  context->modal_user_data = nullptr;
  context->text_selection_dragging = false;
  context->last_text_click_widget = nullptr;
  context->text_drag_mode = 0;
  context->text_click_count = 0;
  context->laid_out = false;
  context->has_layout = false;
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_context_set_theme_v1(
    lattice_ui_context* context, const lattice_ui_theme_v1* theme) {
  if (context == nullptr ||
      lattice_ui_theme_validate_v1(theme) != LATTICE_UI_RESULT_OK)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  const lattice_ui_theme_v1 original_theme = context->theme;
  try {
    struct Replacement {
      lattice_ui_widget* widget;
      lattice_render_text_layout* layout;
      lattice_render_text_metrics_v1 metrics;
      lattice_render_text_layout* placeholder_layout;
      lattice_render_text_metrics_v1 placeholder_metrics;
    };
    struct ReplacementCleanup {
      std::vector<Replacement>& values;
      ~ReplacementCleanup() {
        for (const auto& value : values)
          if (value.layout != nullptr)
            lattice_render_text_layout_destroy(value.layout);
        for (const auto& value : values)
          if (value.placeholder_layout != nullptr)
            lattice_render_text_layout_destroy(value.placeholder_layout);
      }
    };
    std::vector<Replacement> replacements;
    replacements.reserve(context->widgets.size());
    ReplacementCleanup cleanup{replacements};
    context->theme = *theme;
    for (const auto& owned : context->widgets) {
      if (lattice::ui::widgets::is_container(owned.get()) &&
          owned->role != LATTICE_UI_WIDGET_DISCLOSURE)
        continue;
      if (owned->role == LATTICE_UI_WIDGET_RICH_TEXT) {
        const auto result =
            lattice::ui::widgets::rebuild_rich_text_internal(
                owned.get(), owned->preferred_text_width);
        if (result != LATTICE_UI_RESULT_OK) {
          context->theme = original_theme;
          return result;
        }
        continue;
      }
      if (owned->role == LATTICE_UI_WIDGET_TEXT_AREA) {
        const auto result = lattice::ui::widgets::set_text_area_internal(
            owned.get(), owned->text);
        if (result != LATTICE_UI_RESULT_OK) {
          context->theme = original_theme;
          return result;
        }
        if (!owned->placeholder.empty()) {
          lattice_render_text_layout* placeholder = nullptr;
          lattice_render_text_metrics_v1 placeholder_metrics{};
          placeholder_metrics.struct_size = sizeof(placeholder_metrics);
          const auto placeholder_result =
              lattice::ui::widgets::make_text_layout(
                  context, owned->placeholder, context->text_context,
                  &placeholder, &placeholder_metrics);
          if (placeholder_result != LATTICE_UI_RESULT_OK) {
            context->theme = original_theme;
            return placeholder_result;
          }
          lattice_render_text_layout_destroy(owned->placeholder_layout);
          owned->placeholder_layout = placeholder;
          owned->placeholder_metrics = placeholder_metrics;
        }
        continue;
      }
      lattice_render_text_layout* next = nullptr;
      lattice_render_text_metrics_v1 metrics{};
      metrics.struct_size = sizeof(metrics);
      const auto result = lattice::ui::widgets::make_text_layout(
          context, owned->text, context->text_context, &next, &metrics);
      if (result != LATTICE_UI_RESULT_OK) {
        context->theme = original_theme;
        return result;
      }
      lattice_render_text_layout* placeholder = nullptr;
      lattice_render_text_metrics_v1 placeholder_metrics{};
      placeholder_metrics.struct_size = sizeof(placeholder_metrics);
      if (owned->role == LATTICE_UI_WIDGET_TEXT_FIELD &&
          !owned->placeholder.empty()) {
        const auto placeholder_result = lattice::ui::widgets::make_text_layout(
            context, owned->placeholder, context->text_context, &placeholder,
            &placeholder_metrics);
        if (placeholder_result != LATTICE_UI_RESULT_OK) {
          lattice_render_text_layout_destroy(next);
          context->theme = original_theme;
          return placeholder_result;
        }
      }
      replacements.push_back(
          {owned.get(), next, metrics, placeholder, placeholder_metrics});
    }
    for (auto& replacement : replacements) {
      lattice_render_text_layout_destroy(replacement.widget->text_layout);
      replacement.widget->text_layout = replacement.layout;
      replacement.widget->text_metrics = replacement.metrics;
      replacement.layout = nullptr;
      if (replacement.placeholder_layout != nullptr) {
        lattice_render_text_layout_destroy(
            replacement.widget->placeholder_layout);
        replacement.widget->placeholder_layout =
            replacement.placeholder_layout;
        replacement.widget->placeholder_metrics =
            replacement.placeholder_metrics;
        replacement.placeholder_layout = nullptr;
      }
    }
    for (uint32_t index = 0; index < LATTICE_UI_SPACING_COUNT_V2; ++index)
      context->spacing_tokens[index] =
          theme->spacing * kSpacingMultipliers[index];
    if (context->stylesheet_active) {
      const std::string stylesheet = context->stylesheet_source;
      const auto style_result = lattice_ui_context_set_stylesheet_v1(
          context, stylesheet.data(), stylesheet.size());
      if (style_result != LATTICE_UI_RESULT_OK) {
        context->theme = original_theme;
        return style_result;
      }
    }
    reset_semantic_colors_from_legacy(context, *theme);
    lattice::ui::widgets::mark_dirty(context);
    return LATTICE_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    context->theme = original_theme;
    return LATTICE_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    context->theme = original_theme;
    return LATTICE_UI_RESULT_INTERNAL_ERROR;
  }
}

lattice_ui_result_v1 lattice_ui_context_set_theme_v2(
    lattice_ui_context* context, const lattice_ui_theme_v2* theme) {
  if (context == nullptr ||
      lattice_ui_theme_validate_v2(theme) != LATTICE_UI_RESULT_OK)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  lattice_ui_theme_v1 base = theme->base;
  base.spacing = theme->spacing[LATTICE_UI_SPACE_2];
  const auto result = lattice_ui_context_set_theme_v1(context, &base);
  if (result != LATTICE_UI_RESULT_OK) return result;
  std::copy(theme->spacing,
            theme->spacing + LATTICE_UI_SPACING_COUNT_V2,
            context->spacing_tokens.begin());
  if (context->stylesheet_active) {
    try {
      const std::string stylesheet = context->stylesheet_source;
      return lattice_ui_context_set_stylesheet_v1(
          context, stylesheet.data(), stylesheet.size());
    } catch (const std::bad_alloc&) {
      return LATTICE_UI_RESULT_OUT_OF_MEMORY;
    } catch (...) {
      return LATTICE_UI_RESULT_INTERNAL_ERROR;
    }
  }
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_context_set_theme_v3(
    lattice_ui_context* context, const lattice_ui_theme_v3* theme) {
  if (context == nullptr ||
      lattice_ui_theme_validate_v3(theme) != LATTICE_UI_RESULT_OK)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  lattice_ui_theme_v2 projected = theme->base;
  const auto project = [theme](uint32_t semantic_role, float output[4]) {
    std::copy(theme->colors[semantic_role],
              theme->colors[semantic_role] + 4, output);
  };
  project(LATTICE_UI_COLOR_SURFACE_V3,
          projected.base.colors[LATTICE_UI_COLOR_CANVAS]);
  project(LATTICE_UI_COLOR_SURFACE_CONTAINER_LOW_V3,
          projected.base.colors[LATTICE_UI_COLOR_SURFACE]);
  project(LATTICE_UI_COLOR_SURFACE_VARIANT_V3,
          projected.base.colors[LATTICE_UI_COLOR_SURFACE_VARIANT]);
  project(LATTICE_UI_COLOR_ON_SURFACE_V3,
          projected.base.colors[LATTICE_UI_COLOR_TEXT_PRIMARY]);
  project(LATTICE_UI_COLOR_ON_SURFACE_VARIANT_V3,
          projected.base.colors[LATTICE_UI_COLOR_TEXT_SECONDARY]);
  project(LATTICE_UI_COLOR_PRIMARY_V3,
          projected.base.colors[LATTICE_UI_COLOR_ACCENT]);
  project(LATTICE_UI_COLOR_ON_PRIMARY_V3,
          projected.base.colors[LATTICE_UI_COLOR_ON_ACCENT]);
  project(LATTICE_UI_COLOR_PRIMARY_V3,
          projected.base.colors[LATTICE_UI_COLOR_FOCUS]);
  project(LATTICE_UI_COLOR_ERROR_V3,
          projected.base.colors[LATTICE_UI_COLOR_DANGER]);
  const auto result = lattice_ui_context_set_theme_v2(context, &projected);
  if (result != LATTICE_UI_RESULT_OK) return result;
  for (uint32_t role = 0; role < LATTICE_UI_COLOR_ROLE_COUNT_V3; ++role)
    std::copy(theme->colors[role], theme->colors[role] + 4,
              context->semantic_colors[role].begin());
  sync_semantic_colors_from_legacy(context, projected.base);
  lattice::ui::widgets::mark_dirty(context);
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_context_theme_color_v3(
    const lattice_ui_context* context, uint32_t role, float rgba[4]) {
  if (context == nullptr || role >= LATTICE_UI_COLOR_ROLE_COUNT_V3 ||
      rgba == nullptr)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  std::copy(context->semantic_colors[role].begin(),
            context->semantic_colors[role].end(), rgba);
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_context_spacing_v2(
    const lattice_ui_context* context, uint32_t token, float* value) {
  if (context == nullptr || token >= LATTICE_UI_SPACING_COUNT_V2 ||
      value == nullptr)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  *value = context->spacing_tokens[token];
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_widget* lattice_ui_box_create_v1(lattice_ui_context* context,
                                            uint32_t axis, float spacing,
                                            float flex_weight) {
  if ((axis != LATTICE_UI_AXIS_HORIZONTAL &&
       axis != LATTICE_UI_AXIS_VERTICAL) || !std::isfinite(spacing) ||
      spacing < 0.0F)
    return nullptr;
  auto* widget = lattice::ui::widgets::create_widget_internal(
      context, LATTICE_UI_WIDGET_CONTAINER, flex_weight);
  if (widget != nullptr) {
    widget->axis = axis;
    widget->spacing = spacing;
  }
  return widget;
}

lattice_ui_widget* lattice_ui_label_create_v1(
    lattice_ui_context* context, const char* utf8, uint32_t utf8_length,
    uint32_t text_color_role, float flex_weight) {
  return create_text_widget(context, utf8, utf8_length, LATTICE_UI_WIDGET_LABEL,
                            text_color_role, flex_weight, nullptr, nullptr);
}

lattice_ui_widget* lattice_ui_button_create_v1(
    lattice_ui_context* context, const char* utf8, uint32_t utf8_length,
    float flex_weight, lattice_ui_button_activated_fn callback,
    void* user_data) {
  return create_text_widget(context, utf8, utf8_length, LATTICE_UI_WIDGET_BUTTON,
                            LATTICE_UI_COLOR_ON_PRIMARY_V3, flex_weight, callback,
                            user_data);
}

lattice_ui_result_v1 lattice_ui_widget_add_child_v1(
    lattice_ui_widget* parent, lattice_ui_widget* child) {
  if (parent == nullptr || child == nullptr || parent == child ||
      !lattice::ui::widgets::is_container(parent) ||
      (parent->role == LATTICE_UI_WIDGET_RADIO_GROUP &&
       child->role != LATTICE_UI_WIDGET_RADIO_BUTTON) ||
      (parent->role == LATTICE_UI_WIDGET_BUTTON_GROUP &&
       child->role != LATTICE_UI_WIDGET_BUTTON_GROUP_OPTION) ||
      (parent->role == LATTICE_UI_WIDGET_LIST_BOX &&
       child->role != LATTICE_UI_WIDGET_LIST_BOX_OPTION) ||
      (parent->role == LATTICE_UI_WIDGET_DROPDOWN &&
       child->role != LATTICE_UI_WIDGET_LIST_BOX_OPTION) ||
      (parent->role != LATTICE_UI_WIDGET_RADIO_GROUP &&
       parent->role != LATTICE_UI_WIDGET_LIST_BOX &&
       parent->role != LATTICE_UI_WIDGET_BUTTON_GROUP &&
       parent->role != LATTICE_UI_WIDGET_DROPDOWN &&
       (child->role == LATTICE_UI_WIDGET_RADIO_BUTTON ||
        child->role == LATTICE_UI_WIDGET_BUTTON_GROUP_OPTION ||
        child->role == LATTICE_UI_WIDGET_LIST_BOX_OPTION)) ||
      (parent->role == LATTICE_UI_WIDGET_SCROLL_AREA &&
       (!parent->children.empty() || child->role == LATTICE_UI_WIDGET_LIST_BOX ||
        child->role == LATTICE_UI_WIDGET_LIST_BOX_OPTION ||
        child->role == LATTICE_UI_WIDGET_RADIO_BUTTON)) ||
      ((parent->role == LATTICE_UI_WIDGET_PADDING ||
        parent->role == LATTICE_UI_WIDGET_ALIGNMENT) &&
       !parent->children.empty()) ||
      (parent->role == LATTICE_UI_WIDGET_SPLIT_PANE &&
       parent->children.size() >= 2) ||
      (parent->role == LATTICE_UI_WIDGET_TABS &&
       child->role != LATTICE_UI_WIDGET_TAB) ||
      (parent->role == LATTICE_UI_WIDGET_TAB &&
       !parent->children.empty()) ||
      (parent->role != LATTICE_UI_WIDGET_TABS &&
       child->role == LATTICE_UI_WIDGET_TAB) ||
      parent->owner != child->owner ||
      !lattice::ui::widgets::owns_widget(parent->owner, parent) ||
      !lattice::ui::widgets::owns_widget(parent->owner, child) ||
      child->parent != nullptr || parent->owner->root == child)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  for (auto* ancestor = parent; ancestor != nullptr; ancestor = ancestor->parent)
    if (ancestor == child) return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  if (parent->role == LATTICE_UI_WIDGET_RADIO_GROUP ||
      parent->role == LATTICE_UI_WIDGET_LIST_BOX ||
      parent->role == LATTICE_UI_WIDGET_BUTTON_GROUP ||
      parent->role == LATTICE_UI_WIDGET_DROPDOWN) {
    for (const auto* existing : parent->children)
      if (existing->radio_value == child->radio_value)
        return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  }
  try {
    parent->children.push_back(child);
    child->parent = parent;
    if (parent->role == LATTICE_UI_WIDGET_FORM_FIELD &&
        child->role != LATTICE_UI_WIDGET_LABEL) {
      child->accessible_name = parent->form_label;
    }
    lattice::ui::widgets::mark_dirty(parent->owner);
    return LATTICE_UI_RESULT_OK;
  } catch (const std::bad_alloc&) {
    return LATTICE_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return LATTICE_UI_RESULT_INTERNAL_ERROR;
  }
}

lattice_ui_result_v1 lattice_ui_context_set_root_v1(
    lattice_ui_context* context, lattice_ui_widget* root) {
  if (!lattice::ui::widgets::owns_widget(context, root) ||
      !lattice::ui::widgets::is_container(root) || root->parent != nullptr)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  if (context->open_dropdown != nullptr && context->open_dropdown != root) {
    const auto contains = [](const auto& self, const lattice_ui_widget* node,
                             const lattice_ui_widget* target) -> bool {
      if (node == target) return true;
      for (const auto* child : node->children)
        if (self(self, child, target)) return true;
      return false;
    };
    if (!contains(contains, root, context->open_dropdown))
      (void)lattice_ui_dropdown_set_open_v1(context->open_dropdown, 0);
  }
  context->root = root;
  context->has_layout = false;
  lattice::ui::widgets::mark_dirty(context);
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_widget_set_flex_v1(
    lattice_ui_widget* widget, float flex_weight) {
  if (widget == nullptr || !std::isfinite(flex_weight) || flex_weight < 0.0F)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  widget->flex_weight = flex_weight;
  lattice::ui::widgets::mark_dirty(widget->owner);
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_widget_set_corner_radius_v1(
    lattice_ui_widget* widget, float corner_radius) {
  if (widget == nullptr || !std::isfinite(corner_radius) ||
      corner_radius < 0.0F || corner_radius > 256.0F ||
      !lattice::ui::widgets::owns_widget(widget->owner, widget))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  widget->corner_radius_override = corner_radius;
  lattice::ui::widgets::mark_dirty(widget->owner);
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_widget_reset_corner_radius_v1(
    lattice_ui_widget* widget) {
  if (widget == nullptr ||
      !lattice::ui::widgets::owns_widget(widget->owner, widget))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  widget->corner_radius_override = -1.0F;
  lattice::ui::widgets::mark_dirty(widget->owner);
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_widget_get_corner_radius_v1(
    const lattice_ui_widget* widget, float* corner_radius,
    uint32_t* uses_theme_default) {
  if (widget == nullptr || corner_radius == nullptr ||
      uses_theme_default == nullptr ||
      !lattice::ui::widgets::owns_widget(widget->owner, widget))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  const bool follows_theme = widget->corner_radius_override < 0.0F;
  *corner_radius = follows_theme ? widget->owner->theme.control_radius
                                 : widget->corner_radius_override;
  *uses_theme_default = follows_theme ? 1U : 0U;
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_widget_set_text_v1(
    lattice_ui_widget* widget, const char* utf8, uint32_t utf8_length) {
  if (widget == nullptr || lattice::ui::widgets::is_container(widget) ||
      widget->role == LATTICE_UI_WIDGET_RICH_TEXT ||
      (utf8_length != 0 && utf8 == nullptr))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  try {
    std::string text(utf8 == nullptr ? "" : utf8, utf8_length);
    const auto result = lattice::ui::widgets::set_widget_text_internal(widget, text);
    if (result == LATTICE_UI_RESULT_OK &&
        (widget->role == LATTICE_UI_WIDGET_TEXT_FIELD ||
         widget->role == LATTICE_UI_WIDGET_TEXT_AREA)) {
      widget->cursor = widget->selection_anchor = widget->text.size();
      lattice::ui::widgets::ensure_text_area_cursor_visible_internal(widget);
    }
    return result;
  } catch (const std::bad_alloc&) {
    return LATTICE_UI_RESULT_OUT_OF_MEMORY;
  } catch (...) {
    return LATTICE_UI_RESULT_INTERNAL_ERROR;
  }
}

lattice_ui_result_v1 lattice_ui_widget_bounds_v1(
    const lattice_ui_widget* widget, lattice_ui_rect_v1* bounds) {
  if (widget == nullptr || bounds == nullptr ||
      bounds->struct_size < sizeof(*bounds) ||
      !lattice::ui::widgets::owns_widget(widget->owner, widget))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  if (!widget->owner->has_layout)
    return LATTICE_UI_RESULT_INSUFFICIENT_SPACE;
  const uint32_t output_size = bounds->struct_size;
  *bounds = widget->bounds;
  bounds->struct_size = output_size;
  return LATTICE_UI_RESULT_OK;
}

lattice_ui_result_v1 lattice_ui_widget_accessibility_v1(
    const lattice_ui_widget* widget,
    lattice_ui_accessibility_info_v1* information) {
  if (widget == nullptr || information == nullptr ||
      information->struct_size < sizeof(*information) ||
      !lattice::ui::widgets::owns_widget(widget->owner, widget))
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;
  const uint32_t struct_size = information->struct_size;
  information->role = widget->role;
  bool enabled = true;
  for (auto* current = widget; current != nullptr; current = current->parent)
    enabled = enabled && current->enabled;
  information->state = enabled ? LATTICE_UI_WIDGET_STATE_ENABLED
                               : LATTICE_UI_WIDGET_STATE_DISABLED;
  if ((widget->role == LATTICE_UI_WIDGET_CHECKBOX ||
       widget->role == LATTICE_UI_WIDGET_SWITCH) && widget->checked)
    information->state |= LATTICE_UI_WIDGET_STATE_CHECKED;
  if (widget->role == LATTICE_UI_WIDGET_FORM_FIELD &&
      !widget->form_error.empty())
    information->state |= LATTICE_UI_WIDGET_STATE_INVALID;
  if ((widget->role == LATTICE_UI_WIDGET_DROPDOWN && widget->dropdown_open) ||
      (widget->role == LATTICE_UI_WIDGET_DISCLOSURE && widget->expanded))
    information->state |= LATTICE_UI_WIDGET_STATE_EXPANDED;
  if ((widget->role == LATTICE_UI_WIDGET_RADIO_BUTTON ||
       widget->role == LATTICE_UI_WIDGET_BUTTON_GROUP_OPTION ||
       widget->role == LATTICE_UI_WIDGET_LIST_BOX_OPTION) &&
       widget->parent != nullptr && widget->parent->has_selected_value &&
       widget->parent->selected_value == widget->radio_value)
    information->state |= LATTICE_UI_WIDGET_STATE_SELECTED;
  if (widget->role == LATTICE_UI_WIDGET_TAB &&
      widget->parent != nullptr &&
      widget->parent->role == LATTICE_UI_WIDGET_TABS) {
    const auto found = std::find(widget->parent->children.begin(),
                                 widget->parent->children.end(), widget);
    if (found != widget->parent->children.end() &&
        static_cast<uint32_t>(found - widget->parent->children.begin()) ==
            widget->parent->active_index)
      information->state |= LATTICE_UI_WIDGET_STATE_SELECTED;
  }
  if (widget->owner->focused == widget)
    information->state |= LATTICE_UI_WIDGET_STATE_FOCUSED;
  if (widget->owner->pressed == widget)
    information->state |= LATTICE_UI_WIDGET_STATE_PRESSED;
  for (auto* current = widget->owner->hovered; current != nullptr;
       current = current->parent) {
    if (current == widget) {
      information->state |= LATTICE_UI_WIDGET_STATE_HOVERED;
      break;
    }
  }
  static const std::string password_name = "Password";
  static const std::string search_name = "Search";
  static const std::string split_name = "Split pane";
  static const std::string tabs_name = "Tabs";
  static const std::string view_switcher_name = "View switcher";
  static const std::string callout_name = "Callout";
  static const std::string divider_name = "Divider";
  const std::string& name = widget->role == LATTICE_UI_WIDGET_FORM_FIELD
                                ? widget->form_label
                            : !widget->accessible_name.empty()
                                ? widget->accessible_name
                            : widget->field_mode == 2
                                ? password_name
                            : widget->field_mode == 1 && widget->text.empty()
                                ? search_name
                            : widget->role == LATTICE_UI_WIDGET_SPLIT_PANE
                                ? split_name
                            : widget->role == LATTICE_UI_WIDGET_TABS
                                ? tabs_name
                            : widget->role == LATTICE_UI_WIDGET_VIEW_SWITCHER
                                ? view_switcher_name
                            : widget->role == LATTICE_UI_WIDGET_CALLOUT
                                ? callout_name
                            : widget->role == LATTICE_UI_WIDGET_DIVIDER
                                ? divider_name
                                : widget->text;
  information->name_utf8 = name.c_str();
  information->name_length = static_cast<uint32_t>(name.size());
  information->struct_size = struct_size;
  return LATTICE_UI_RESULT_OK;
}

}  // extern "C"
