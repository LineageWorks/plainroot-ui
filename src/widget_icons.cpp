#include "widgets_internal.hpp"
#include "material_metrics.hpp"

#include <array>
#include <cmath>
#include <string_view>

namespace {

struct BundledIcon {
  uint32_t id;
  std::string_view name;
  uint32_t codepoint;
};

constexpr std::array bundled_icons{
    BundledIcon{PLAINROOT_UI_ICON_ADD, "add", 0xe145},
    BundledIcon{PLAINROOT_UI_ICON_ARROW_BACK, "arrow_back", 0xe5c4},
    BundledIcon{PLAINROOT_UI_ICON_ARROW_FORWARD, "arrow_forward", 0xe5c8},
    BundledIcon{PLAINROOT_UI_ICON_CHECK, "check", 0xe668},
    BundledIcon{PLAINROOT_UI_ICON_CHEVRON_LEFT, "chevron_left", 0xe5cb},
    BundledIcon{PLAINROOT_UI_ICON_CHEVRON_RIGHT, "chevron_right", 0xe5cc},
    BundledIcon{PLAINROOT_UI_ICON_CLOSE, "close", 0xe5cd},
    BundledIcon{PLAINROOT_UI_ICON_DELETE, "delete", 0xe92e},
    BundledIcon{PLAINROOT_UI_ICON_EDIT, "edit", 0xe3c9},
    BundledIcon{PLAINROOT_UI_ICON_FAVORITE, "favorite", 0xe87e},
    BundledIcon{PLAINROOT_UI_ICON_HOME, "home", 0xe9b2},
    BundledIcon{PLAINROOT_UI_ICON_INFO, "info", 0xe88e},
    BundledIcon{PLAINROOT_UI_ICON_MENU, "menu", 0xe5d2},
    BundledIcon{PLAINROOT_UI_ICON_MORE, "more", 0xe5d4},
    BundledIcon{PLAINROOT_UI_ICON_SEARCH, "search", 0xef7a},
    BundledIcon{PLAINROOT_UI_ICON_SETTINGS, "settings", 0xe8b8},
    BundledIcon{PLAINROOT_UI_ICON_EXPAND_MORE, "expand_more", 0xe5cf},
    BundledIcon{PLAINROOT_UI_ICON_FOLDER, "folder", 0xe2c7},
    BundledIcon{PLAINROOT_UI_ICON_INSERT_DRIVE_FILE, "insert_drive_file", 0xe24d},
    BundledIcon{PLAINROOT_UI_ICON_DEVICES, "devices", 0xe326},
    BundledIcon{PLAINROOT_UI_ICON_SCREEN_ROTATION, "screen_rotation", 0xf2d5},
    BundledIcon{PLAINROOT_UI_ICON_START_PANEL, "start_panel", 0xf716},
    BundledIcon{PLAINROOT_UI_ICON_END_PANEL, "end_panel", 0xf704},
    BundledIcon{PLAINROOT_UI_ICON_ARROW_UP, "arrow_up", 0xe5d8},
    BundledIcon{PLAINROOT_UI_ICON_ARROW_DOWN, "arrow_down", 0xe5db},
    BundledIcon{PLAINROOT_UI_ICON_VISIBILITY, "visibility", 0xe8f4},
    BundledIcon{PLAINROOT_UI_ICON_CODE, "code", 0xe86f},
    BundledIcon{PLAINROOT_UI_ICON_ZOOM_IN, "zoom_in", 0xe8ff},
    BundledIcon{PLAINROOT_UI_ICON_VIEW_LIST, "view_list", 0xe8ef},
    BundledIcon{PLAINROOT_UI_ICON_GRID_VIEW, "grid_view", 0xe9b0},
    BundledIcon{PLAINROOT_UI_ICON_REFRESH, "refresh", 0xe5d5},
    BundledIcon{PLAINROOT_UI_ICON_CREATE_NEW_FOLDER, "create_new_folder", 0xe2cc},
    BundledIcon{PLAINROOT_UI_ICON_CHECKLIST, "checklist", 0xe6b1},
    BundledIcon{PLAINROOT_UI_ICON_BOOKMARK, "bookmark", 0xe8e7},
    BundledIcon{PLAINROOT_UI_ICON_FOLDER_OPEN, "folder_open", 0xe2c8},
    BundledIcon{PLAINROOT_UI_ICON_HARD_DRIVE, "hard_drive", 0xf80e},
    BundledIcon{PLAINROOT_UI_ICON_DOWNLOAD, "download", 0xf090},
    BundledIcon{PLAINROOT_UI_ICON_DESKTOP_WINDOWS, "desktop_windows", 0xe30c},
    BundledIcon{PLAINROOT_UI_ICON_MUSIC_NOTE, "music_note", 0xe405},
    BundledIcon{PLAINROOT_UI_ICON_IMAGE, "image", 0xe3f4},
    BundledIcon{PLAINROOT_UI_ICON_MOVIE, "movie", 0xe404},
    BundledIcon{PLAINROOT_UI_ICON_HISTORY, "history", 0xe8b3},
};

constexpr const BundledIcon* bundled_icon(uint32_t id) {
  for (const auto& icon : bundled_icons)
    if (icon.id == id) return &icon;
  return nullptr;
}

static_assert(bundled_icons.size() + 1 == PLAINROOT_UI_ICON_COUNT);

uint32_t icon_codepoint(uint32_t icon) {
  const auto* found = bundled_icon(icon);
  return found ? found->codepoint : 0;
}

std::string encode_utf8(uint32_t codepoint) {
  std::string result;
  if (codepoint <= 0x7f) {
    result.push_back(static_cast<char>(codepoint));
  } else if (codepoint <= 0x7ff) {
    result.push_back(static_cast<char>(0xc0 | (codepoint >> 6)));
    result.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
  } else {
    result.push_back(static_cast<char>(0xe0 | (codepoint >> 12)));
    result.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f)));
    result.push_back(static_cast<char>(0x80 | (codepoint & 0x3f)));
  }
  return result;
}

uint32_t rendered_icon_codepoint(const plainroot_ui_context* context,
                                 uint32_t icon) {
  uint32_t codepoint = icon_codepoint(icon);
  if (context == nullptr || context->text_direction != PLAINROOT_UI_TEXT_RTL)
    return codepoint;
  switch (icon) {
    case PLAINROOT_UI_ICON_ARROW_BACK:
      return icon_codepoint(PLAINROOT_UI_ICON_ARROW_FORWARD);
    case PLAINROOT_UI_ICON_ARROW_FORWARD:
      return icon_codepoint(PLAINROOT_UI_ICON_ARROW_BACK);
    case PLAINROOT_UI_ICON_CHEVRON_LEFT:
      return icon_codepoint(PLAINROOT_UI_ICON_CHEVRON_RIGHT);
    case PLAINROOT_UI_ICON_CHEVRON_RIGHT:
      return icon_codepoint(PLAINROOT_UI_ICON_CHEVRON_LEFT);
    case PLAINROOT_UI_ICON_START_PANEL:
      return icon_codepoint(PLAINROOT_UI_ICON_END_PANEL);
    case PLAINROOT_UI_ICON_END_PANEL:
      return icon_codepoint(PLAINROOT_UI_ICON_START_PANEL);
    default:
      return codepoint;
  }
}


plainroot_ui_widget* create_icon_widget(
    plainroot_ui_context* context, uint32_t icon, float size,
    uint32_t text_color_role, const char* accessible_name,
    uint32_t accessible_name_length, bool decorative, float flex_weight) {
  const uint32_t codepoint = icon_codepoint(icon);
  if (context == nullptr || codepoint == 0 || !std::isfinite(size) ||
      size <= 0.0F || size > 4096.0F ||
      text_color_role >= PLAINROOT_UI_COLOR_ROLE_COUNT_V5 ||
      (!decorative && (accessible_name == nullptr ||
                       accessible_name_length == 0)) ||
      (decorative && (accessible_name != nullptr ||
                      accessible_name_length != 0)) ||
      !std::isfinite(flex_weight) || flex_weight < 0.0F)
    return nullptr;
  try {
    auto* widget = plainroot::ui::widgets::create_widget_internal(
        context, PLAINROOT_UI_WIDGET_ICON, flex_weight);
    if (widget == nullptr) return nullptr;
    widget->text = encode_utf8(rendered_icon_codepoint(context, icon));
    widget->icon_size = size;
    widget->color_role = text_color_role;
    widget->accessibility_decorative = decorative;
    if (!decorative)
      widget->accessible_name.assign(accessible_name, accessible_name_length);

    plainroot_render_text_layout_options_v1 options{};
    options.struct_size = sizeof(options);
    options.utf8 = widget->text.data();
    options.utf8_length = static_cast<uint32_t>(widget->text.size());
    options.font_size = size;
    options.direction = context->text_direction == PLAINROOT_UI_TEXT_RTL
        ? PLAINROOT_RENDER_TEXT_RTL : PLAINROOT_RENDER_TEXT_LTR;
    options.language = context->language.empty()
        ? nullptr : context->language.c_str();
    widget->text_layout = plainroot_render_text_layout_create_v1(
        context->icon_context, &options);
    if (widget->text_layout == nullptr) return nullptr;
    widget->text_metrics.struct_size = sizeof(widget->text_metrics);
    if (!plainroot_render_text_layout_metrics_v1(
            widget->text_layout, &widget->text_metrics))
      return nullptr;
    widget->text_metrics.advance_x = std::abs(widget->text_metrics.advance_x);
    return widget;
  } catch (...) {
    return nullptr;
  }
}

plainroot_ui_widget* create_icon_button(
    plainroot_ui_context* context, uint32_t icon, const char* name,
    uint32_t name_length, uint32_t checked, bool toggle, float flex_weight,
    float icon_size,
    plainroot_ui_button_activated_fn activated,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  const uint32_t codepoint = icon_codepoint(icon);
  if (context == nullptr || codepoint == 0 || name == nullptr ||
      name_length == 0 || checked > 1 || !std::isfinite(flex_weight) ||
      flex_weight < 0.0F)
    return nullptr;
  try {
    auto* widget = plainroot::ui::widgets::create_widget_internal(
        context, PLAINROOT_UI_WIDGET_BUTTON, flex_weight);
    if (widget == nullptr) return nullptr;
    widget->icon_button = true;
    widget->toggle_icon_button = toggle;
    widget->icon_size = icon_size;
    widget->text = encode_utf8(rendered_icon_codepoint(context, icon));
    widget->accessible_name.assign(name, name_length);
    widget->checked = checked != 0;
    widget->callback = activated;
    widget->value_changed = changed;
    widget->callback_data = user_data;

    plainroot_render_text_layout_options_v1 options{};
    options.struct_size = sizeof(options);
    options.utf8 = widget->text.data();
    options.utf8_length = static_cast<uint32_t>(widget->text.size());
    options.font_size = widget->icon_size;
    options.direction = context->text_direction == PLAINROOT_UI_TEXT_RTL
        ? PLAINROOT_RENDER_TEXT_RTL : PLAINROOT_RENDER_TEXT_LTR;
    options.language = context->language.empty()
        ? nullptr : context->language.c_str();
    widget->text_layout = plainroot_render_text_layout_create_v1(
        context->icon_context, &options);
    if (widget->text_layout == nullptr) return nullptr;
    widget->text_metrics.struct_size = sizeof(widget->text_metrics);
    if (!plainroot_render_text_layout_metrics_v1(
            widget->text_layout, &widget->text_metrics))
      return nullptr;
    widget->text_metrics.advance_x = std::abs(widget->text_metrics.advance_x);
    return widget;
  } catch (...) {
    return nullptr;
  }
}

plainroot_ui_widget* create_fab_icon(
    plainroot_ui_context* context, uint32_t icon, const char* accessible_name,
    uint32_t name_length, uint32_t size, float flex_weight,
    plainroot_ui_button_activated_fn activated, void* user_data) {
  const float icon_size = size == PLAINROOT_UI_FAB_SIZE_LARGE ? 36.0F : 24.0F;
  auto* widget = create_icon_button(
      context, icon, accessible_name, name_length, 0, false, flex_weight,
      icon_size, activated, nullptr, user_data);
  if (widget == nullptr) return nullptr;
  widget->icon_button = false;
  widget->fab_button = true;
  widget->fab_large = size == PLAINROOT_UI_FAB_SIZE_LARGE;
  widget->fab_icon_size = icon_size;
  return widget;
}

}  // namespace

namespace plainroot::ui::widgets {

plainroot_render_text_layout* create_bundled_icon_layout_internal(
    plainroot_ui_context* context, uint32_t icon, float size,
    plainroot_render_text_metrics_v1* metrics) {
  const std::string glyph = encode_utf8(rendered_icon_codepoint(context, icon));
  plainroot_render_text_layout_options_v1 options{};
  options.struct_size = sizeof(options);
  options.utf8 = glyph.data();
  options.utf8_length = static_cast<uint32_t>(glyph.size());
  options.font_size = size;
  options.direction = context->text_direction == PLAINROOT_UI_TEXT_RTL
      ? PLAINROOT_RENDER_TEXT_RTL : PLAINROOT_RENDER_TEXT_LTR;
  options.language = context->language.empty() ? nullptr : context->language.c_str();
  auto* layout = plainroot_render_text_layout_create_v1(
      context->icon_context, &options);
  if (layout == nullptr) return nullptr;
  metrics->struct_size = sizeof(*metrics);
  if (!plainroot_render_text_layout_metrics_v1(layout, metrics)) {
    plainroot_render_text_layout_destroy(layout);
    return nullptr;
  }
  metrics->advance_x = std::abs(metrics->advance_x);
  return layout;
}

}  // namespace plainroot::ui::widgets

extern "C" const char* plainroot_ui_icon_name_v1(uint32_t icon) {
  const auto* found = bundled_icon(icon);
  return found ? found->name.data() : nullptr;
}

extern "C" uint32_t plainroot_ui_icon_from_name_v1(const char* name, uint32_t length) {
  if (!name || !length) return 0;
  for (const auto& icon : bundled_icons)
    if (icon.name == std::string_view(name, length)) return icon.id;
  return 0;
}

extern "C" plainroot_ui_widget* plainroot_ui_icon_create_v1(
    plainroot_ui_context* context, uint32_t icon, float size,
    uint32_t text_color_role, const char* accessible_name_utf8,
    uint32_t accessible_name_length, float flex_weight) {
  return create_icon_widget(context, icon, size, text_color_role,
                            accessible_name_utf8, accessible_name_length,
                            false, flex_weight);
}

extern "C" plainroot_ui_widget* plainroot_ui_icon_create_v2(
    plainroot_ui_context* context, uint32_t icon, float size,
    uint32_t text_color_role, const char* accessible_name_utf8,
    uint32_t accessible_name_length, uint32_t decorative,
    float flex_weight) {
  if (decorative > 1 ||
      (decorative != 0 &&
       (accessible_name_utf8 != nullptr || accessible_name_length != 0)) ||
      (decorative == 0 &&
       (accessible_name_utf8 == nullptr || accessible_name_length == 0)))
    return nullptr;
  return create_icon_widget(context, icon, size, text_color_role,
                            accessible_name_utf8, accessible_name_length,
                            decorative != 0, flex_weight);
}

extern "C" plainroot_ui_widget* plainroot_ui_navigation_drawer_item_create_v2(
    plainroot_ui_context* context, const char* label_utf8,
    uint32_t label_length, int32_t value, uint32_t icon,
    float flex_weight) {
  if (context == nullptr || (icon != 0 && icon_codepoint(icon) == 0))
    return nullptr;
  auto* widget = plainroot_ui_navigation_drawer_item_create_v1(
      context, label_utf8, label_length, value, flex_weight);
  if (widget == nullptr || icon == 0) return widget;
  widget->leading_icon_layout = plainroot::ui::widgets::create_bundled_icon_layout_internal(
      context, icon, 24.0F, &widget->leading_icon_metrics);
  if (widget->leading_icon_layout == nullptr) return nullptr;
  return widget;
}

extern "C" plainroot_ui_widget* plainroot_ui_button_group_option_create_v2(
    plainroot_ui_context* context, const char* label_utf8,
    uint32_t label_length, int32_t value, uint32_t icon, float flex_weight) {
  if (icon != 0 && (icon_codepoint(icon) == 0 || label_length == 0)) return nullptr;
  auto* option = plainroot_ui_button_group_option_create_v1(
      context, label_utf8, label_length, value, flex_weight);
  if (option == nullptr || icon == 0) return option;
  option->leading_icon_layout = plainroot::ui::widgets::create_bundled_icon_layout_internal(
      context, icon, plainroot::ui::material::kButtonGroupIconSize,
      &option->leading_icon_metrics);
  if (option->leading_icon_layout != nullptr) return option;
  (void)plainroot_ui_widget_destroy_subtree_v1(option);
  return nullptr;
}

extern "C" plainroot_ui_widget* plainroot_ui_selection_tile_create_v1(
    plainroot_ui_context* context, uint32_t icon, const char* label,
    uint32_t label_length, uint32_t stacked, uint32_t selected,
    float flex_weight, plainroot_ui_button_activated_fn activated,
    void* user_data) {
  if (context == nullptr || icon_codepoint(icon) == 0 || label == nullptr ||
      label_length == 0 || stacked > 1 || selected > 1)
    return nullptr;
  auto* widget = plainroot_ui_button_create_v1(
      context, label, label_length, flex_weight, activated, user_data);
  if (widget == nullptr) return nullptr;
  widget->selection_tile = true;
  widget->selection_tile_stacked = stacked != 0;
  widget->checked = selected != 0;
  widget->leading_icon_layout = plainroot::ui::widgets::create_bundled_icon_layout_internal(
      context, icon, stacked ? 40.0F : 22.0F, &widget->leading_icon_metrics);
  if (widget->leading_icon_layout == nullptr) {
    (void)plainroot_ui_widget_destroy_subtree_v1(widget);
    return nullptr;
  }
  return widget;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_selection_tile_set_selected_v1(
    plainroot_ui_widget* tile, uint32_t selected) {
  if (tile == nullptr || selected > 1 || !tile->selection_tile ||
      !plainroot::ui::widgets::owns_widget(tile->owner, tile))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (tile->checked != (selected != 0)) {
    tile->checked = selected != 0;
    plainroot::ui::widgets::mark_dirty(tile->owner);
    plainroot::ui::widgets::notify_value_changed_internal(tile);
  }
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_widget* plainroot_ui_icon_button_create_v1(
    plainroot_ui_context* context, uint32_t icon, const char* name,
    uint32_t name_length, float flex_weight,
    plainroot_ui_button_activated_fn activated, void* user_data) {
  return create_icon_button(context, icon, name, name_length, 0, false,
                            flex_weight, 24.0F, activated, nullptr, user_data);
}

extern "C" plainroot_ui_result_v1 plainroot_ui_button_set_leading_icon_v1(
    plainroot_ui_widget* button, uint32_t icon) {
  if (button == nullptr || button->role != PLAINROOT_UI_WIDGET_BUTTON ||
      button->icon_button || button->fab_button || button->selection_tile ||
      !plainroot::ui::widgets::owns_widget(button->owner, button) ||
      (icon != 0 && icon_codepoint(icon) == 0))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;

  plainroot_render_text_metrics_v1 metrics{};
  auto* layout = icon == 0 ? nullptr
      : plainroot::ui::widgets::create_bundled_icon_layout_internal(
            button->owner, icon, 18.0F, &metrics);
  if (icon != 0 && layout == nullptr) return PLAINROOT_UI_RESULT_INTERNAL_ERROR;
  plainroot_render_text_layout_destroy(button->leading_icon_layout);
  button->leading_icon_layout = layout;
  button->leading_icon_metrics = metrics;
  plainroot::ui::widgets::mark_dirty(button->owner);
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_icon_button_set_image_v1(
    plainroot_ui_widget* button, plainroot_render_image_id image_id,
    uint32_t source_width, uint32_t source_height) {
  if (button == nullptr || (!button->icon_button && !button->selection_tile) ||
      !plainroot::ui::widgets::owns_widget(button->owner, button) ||
      (image_id != 0 && (source_width == 0 || source_height == 0)))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  if (button->image_id != image_id ||
      button->image_source_width != source_width ||
      button->image_source_height != source_height) {
    button->image_id = image_id;
    button->image_source_width = source_width;
    button->image_source_height = source_height;
    button->image_fit = PLAINROOT_UI_IMAGE_FIT_CONTAIN;
    plainroot::ui::widgets::mark_dirty(button->owner);
  }
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_widget* plainroot_ui_toggle_icon_button_create_v1(
    plainroot_ui_context* context, uint32_t icon, const char* name,
    uint32_t name_length, uint32_t checked, float flex_weight,
    plainroot_ui_value_changed_fn changed, void* user_data) {
  return create_icon_button(context, icon, name, name_length, checked, true,
                            flex_weight, 24.0F, nullptr, changed, user_data);
}

extern "C" plainroot_ui_widget* plainroot_ui_fab_create_v1(
    plainroot_ui_context* context, uint32_t icon, const char* name,
    uint32_t name_length, uint32_t size, float flex_weight,
    plainroot_ui_button_activated_fn activated, void* user_data) {
  if (context == nullptr || icon_codepoint(icon) == 0 || name == nullptr ||
      name_length == 0 ||
      (size != PLAINROOT_UI_FAB_SIZE_STANDARD &&
       size != PLAINROOT_UI_FAB_SIZE_LARGE))
    return nullptr;
  return create_fab_icon(context, icon, name, name_length, size, flex_weight,
                         activated, user_data);
}

extern "C" plainroot_ui_widget* plainroot_ui_extended_fab_create_v1(
    plainroot_ui_context* context, uint32_t icon, const char* label,
    uint32_t label_length, float flex_weight,
    plainroot_ui_button_activated_fn activated, void* user_data) {
  if (context == nullptr || label == nullptr || label_length == 0 ||
      (icon != 0 && icon_codepoint(icon) == 0))
    return nullptr;
  auto* widget = plainroot_ui_button_create_v1(
      context, label, label_length, flex_weight, activated, user_data);
  if (widget == nullptr) return nullptr;
  try {
    widget->fab_button = true;
    widget->extended_fab = true;
    widget->fab_icon_size = 24.0F;
    widget->accessible_name.assign(label, label_length);
    if (icon != 0) {
      widget->fab_icon_layout = plainroot::ui::widgets::create_bundled_icon_layout_internal(
          context, icon, widget->fab_icon_size, &widget->fab_icon_metrics);
      if (widget->fab_icon_layout == nullptr) return nullptr;
    }
    return widget;
  } catch (...) {
    return nullptr;
  }
}

extern "C" plainroot_ui_result_v1 plainroot_ui_icon_button_get_checked_v1(
    const plainroot_ui_widget* button, uint32_t* checked) {
  if (button == nullptr || checked == nullptr || !button->icon_button ||
      !button->toggle_icon_button ||
      !plainroot::ui::widgets::owns_widget(button->owner, button))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  *checked = button->checked ? 1u : 0u;
  return PLAINROOT_UI_RESULT_OK;
}

extern "C" plainroot_ui_result_v1 plainroot_ui_icon_button_set_checked_v1(
    plainroot_ui_widget* button, uint32_t checked) {
  if (button == nullptr || checked > 1 || !button->icon_button ||
      !button->toggle_icon_button ||
      !plainroot::ui::widgets::owns_widget(button->owner, button))
    return PLAINROOT_UI_RESULT_INVALID_ARGUMENT;
  const bool next = checked != 0;
  if (button->checked != next) {
    button->checked = next;
    plainroot::ui::widgets::mark_dirty(button->owner);
    plainroot::ui::widgets::notify_value_changed_internal(button);
  }
  return PLAINROOT_UI_RESULT_OK;
}
