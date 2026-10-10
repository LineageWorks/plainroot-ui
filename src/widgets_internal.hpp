#pragma once

#include <lattice/ui/widgets.h>
#include <lattice/ui/content.h>
#include <lattice/ui/style.h>

#include <chrono>
#include <array>
#include <cstdint>
#include <memory>
#include <utility>
#include <string>
#include <string_view>
#include <vector>

struct lattice_ui_natural_size {
  float width = 0.0F;
  float height = 0.0F;
};
using lattice_ui_layout_stage =
    std::vector<std::pair<lattice_ui_widget*, lattice_ui_rect_v1>>;

struct lattice_ui_text_line {
  size_t start = 0;
  size_t length = 0;
  lattice_render_text_layout* layout = nullptr;
  lattice_render_text_metrics_v1 metrics{};
};

struct lattice_ui_rich_text_run {
  std::string text;
  std::string link_uri;
  size_t text_offset = 0;
  uint32_t color_role = LATTICE_UI_COLOR_ON_SURFACE_V3;
  uint32_t decorations = 0;
  lattice_ui_link_activated_fn activated = nullptr;
  void* user_data = nullptr;
};

struct lattice_ui_rich_text_layout_cache_entry {
  uint64_t text_revision = 0;
  float width = 0.0F;
  float font_size = 0.0F;
  uint32_t direction = LATTICE_UI_TEXT_LTR;
  std::string language;
  lattice_render_text_paragraph_layout* layout = nullptr;
  lattice_render_text_paragraph_metrics_v1 metrics{};
};

struct lattice_ui_widget {
  lattice_ui_context* owner = nullptr;
  uint32_t role = LATTICE_UI_WIDGET_CONTAINER;
  uint32_t axis = LATTICE_UI_AXIS_VERTICAL;
  uint32_t color_role = LATTICE_UI_COLOR_ON_SURFACE_V3;
  float spacing = 0.0F;
  float flex_weight = 0.0F;
  float corner_radius_override = -1.0F;
  lattice_ui_rect_v1 bounds{};
  lattice_ui_rect_v1 viewport_bounds{};
  lattice_ui_rect_v1 content_bounds{};
  float scroll_x = 0.0F;
  float scroll_y = 0.0F;
  float preferred_viewport_width = 0.0F;
  float preferred_viewport_height = 0.0F;
  float preferred_image_width = 0.0F;
  float preferred_image_height = 0.0F;
  float preferred_text_width = 0.0F;
  float padding_left = 0.0F;
  float padding_top = 0.0F;
  float padding_right = 0.0F;
  float padding_bottom = 0.0F;
  float column_spacing = 0.0F;
  float row_spacing = 0.0F;
  float split_ratio = 0.5F;
  float split_first_minimum = 0.0F;
  float split_second_minimum = 0.0F;
  float split_divider_size = 8.0F;
  uint32_t horizontal_alignment = LATTICE_UI_ALIGN_STRETCH;
  uint32_t vertical_alignment = LATTICE_UI_ALIGN_STRETCH;
  uint32_t grid_columns = 1;
  uint32_t active_index = 0;
  uint32_t divider_color_role = LATTICE_UI_COLOR_OUTLINE_VARIANT_V3;
  uint32_t image_source_width = 0;
  uint32_t image_source_height = 0;
  uint32_t image_fit = LATTICE_UI_IMAGE_FIT_CONTAIN;
  uint32_t button_style = LATTICE_UI_BUTTON_STYLE_RAISED;
  lattice_render_image_id image_id = 0;
  lattice_ui_widget* parent = nullptr;
  std::vector<lattice_ui_widget*> children;
  std::string text;
  std::vector<std::string> style_classes;
  bool enabled = true;
  std::string accessible_name;
  std::string form_label;
  std::string form_description;
  std::string form_error;
  std::string placeholder;
  std::string link_uri;
  std::vector<lattice_ui_rich_text_run> rich_text_runs;
  std::vector<lattice_ui_rich_text_layout_cache_entry>
      paragraph_layout_cache;
  uint64_t rich_text_revision = 0;
  lattice_render_text_paragraph_layout* paragraph_layout = nullptr;
  lattice_render_text_paragraph_metrics_v1 paragraph_metrics{};
  size_t active_link_run = 0;
  lattice_render_text_layout* text_layout = nullptr;
  lattice_render_text_layout* placeholder_layout = nullptr;
  lattice_render_text_layout* display_layout = nullptr;
  lattice_render_text_layout* form_error_layout = nullptr;
  lattice_render_text_layout* range_display_layout = nullptr;
  lattice_render_text_metrics_v1 text_metrics{};
  lattice_render_text_metrics_v1 display_metrics{};
  lattice_render_text_metrics_v1 form_error_metrics{};
  lattice_render_text_metrics_v1 range_display_metrics{};
  lattice_render_text_metrics_v1 placeholder_metrics{};
  std::vector<lattice_ui_text_line> text_lines;
  uint32_t visible_lines = 1;
  size_t first_visible_line = 0;
  size_t cursor = 0;
  size_t selection_anchor = 0;
  uint32_t max_bytes = 0;
  int32_t radio_value = 0;
  int32_t selected_value = 0;
  double range_minimum = 0.0;
  double range_maximum = 1.0;
  double range_step = 0.0;
  double range_value = 0.0;
  uint32_t field_mode = 0;
  bool checked = false;
  bool dropdown_open = false;
  bool expanded = false;
  bool has_selected_value = false;
  lattice_ui_button_activated_fn callback = nullptr;
  lattice_ui_button_activated_fn secondary_callback = nullptr;
  lattice_ui_link_activated_fn link_activated = nullptr;
  lattice_ui_value_changed_fn value_changed = nullptr;
  lattice_ui_widget_render_fn render_callback = nullptr;
  void* callback_data = nullptr;

  ~lattice_ui_widget() {
    lattice_render_text_layout_destroy(text_layout);
    lattice_render_text_layout_destroy(placeholder_layout);
    lattice_render_text_layout_destroy(display_layout);
    lattice_render_text_layout_destroy(form_error_layout);
    lattice_render_text_layout_destroy(range_display_layout);
    for (const auto& entry : paragraph_layout_cache)
      lattice_render_text_paragraph_layout_destroy(entry.layout);
    for (const auto& line : text_lines)
      lattice_render_text_layout_destroy(line.layout);
  }
};

struct lattice_ui_style_rule_data {
  uint32_t widget_role = 0;
  std::vector<std::string> classes;
  uint32_t state_mask = 0;
  uint32_t state_values = 0;
  lattice_ui_style_declarations_v1 declarations{};
  lattice_ui_style_declarations_v2 declarations_v2{};
  lattice_ui_style_declarations_v3 declarations_v3{};
  bool is_v2 = false;
  bool is_v3 = false;
};

struct lattice_ui_context {
  lattice_ui_theme_v1 theme{};
  std::array<std::array<float, 4>, LATTICE_UI_COLOR_ROLE_COUNT_V3>
      semantic_colors{};
  std::array<float, LATTICE_UI_SPACING_COUNT_V2> spacing_tokens{};
  lattice_render_text_context* text_context = nullptr;
  std::string language;
  uint32_t text_direction = LATTICE_UI_TEXT_LTR;
  std::vector<std::unique_ptr<lattice_ui_widget>> widgets;
  std::vector<lattice_ui_style_rule_data> style_rules;
  std::string stylesheet_source;
  bool stylesheet_active = false;
  lattice_ui_widget* hovered = nullptr;
  lattice_ui_widget* root = nullptr;
  lattice_ui_widget* modal_root = nullptr;
  lattice_ui_widget* open_dropdown = nullptr;
  lattice_ui_widget* focused = nullptr;
  size_t focused_link_run = static_cast<size_t>(-1);
  lattice_ui_widget* focus_before_modal = nullptr;
  lattice_ui_widget* pressed = nullptr;
  size_t pressed_link_run = static_cast<size_t>(-1);
  lattice_ui_widget* scroll_drag_widget = nullptr;
  float scroll_drag_grab_offset = 0.0F;
  bool scroll_drag_horizontal = false;
  lattice_ui_rect_v1 modal_panel_bounds{};
  lattice_ui_modal_options_v1 modal_options{};
  lattice_ui_modal_dismissed_fn modal_dismissed = nullptr;
  void* modal_user_data = nullptr;
  bool laid_out = false;
  bool has_layout = false;
  bool has_active_clip = false;
  lattice_ui_rect_v1 active_clip{};
  bool text_selection_dragging = false;
  bool dropdown_dismissed_on_pointer_down = false;
  uint32_t text_drag_mode = 0;
  uint32_t text_click_count = 0;
  size_t text_drag_word_start = 0;
  size_t text_drag_word_end = 0;
  size_t text_drag_line_start = 0;
  size_t text_drag_line_end = 0;
  size_t text_drag_line_index = 0;
  lattice_ui_widget* last_text_click_widget = nullptr;
  float last_text_click_x = 0.0F;
  float last_text_click_y = 0.0F;
  std::chrono::steady_clock::time_point last_text_click_time{};

  ~lattice_ui_context() {
    widgets.clear();
    lattice_render_text_context_destroy(text_context);
  }
};

namespace lattice::ui::widgets {

inline constexpr float kScrollBarSize = 10.0F;
inline constexpr float kScrollBarEndMargin = 4.0F;

lattice_ui_style_declarations_v1 resolve_style_internal(
    const lattice_ui_widget* widget);
lattice_ui_style_declarations_v2 resolve_style_internal_v2(
    const lattice_ui_widget* widget);
lattice_ui_style_declarations_v3 resolve_style_internal_v3(
    const lattice_ui_widget* widget);
float styled_padding_internal(const lattice_ui_widget* widget,
                              uint32_t edge, float fallback);
float styled_gap_internal(const lattice_ui_widget* widget, float fallback);
float styled_margin_internal(const lattice_ui_widget* widget,
                             uint32_t edge, float fallback);
float spacing_token_internal(const lattice_ui_context* context,
                            uint32_t token);

lattice_ui_result_v1 make_text_layout(
    const lattice_ui_context* context, const std::string& text,
    lattice_render_text_context* text_context,
    lattice_render_text_layout** layout,
    lattice_render_text_metrics_v1* metrics);

bool color_role_for_variable_internal(std::string_view name, uint32_t* role);

bool owns_widget(const lattice_ui_context* context,
                const lattice_ui_widget* widget);
bool is_container(const lattice_ui_widget* widget);
lattice_ui_natural_size natural_size_internal(
    const lattice_ui_widget* widget);
float wrap_height_for_width_internal(const lattice_ui_widget* widget,
                                    float width);
void stage_layout_internal(lattice_ui_widget* widget,
                           const lattice_ui_rect_v1& bounds,
                           lattice_ui_layout_stage& staged);
lattice_ui_rect_v1 split_divider_bounds_internal(
    const lattice_ui_widget* widget);
lattice_ui_widget* create_widget_internal(lattice_ui_context* context,
                                          uint32_t role,
                                          float flex_weight);
lattice_ui_result_v1 set_widget_text_internal(lattice_ui_widget* widget,
                                              const std::string& text);
lattice_ui_result_v1 set_text_area_internal(lattice_ui_widget* widget,
                                            const std::string& text);
void ensure_text_area_cursor_visible_internal(lattice_ui_widget* widget);
void scroll_area_keep_visible_internal(lattice_ui_context* context,
                                       lattice_ui_widget* widget);
void scroll_area_by_internal(lattice_ui_widget* widget, float dx, float dy);
void scroll_area_set_from_pointer_internal(lattice_ui_context* context,
                                           float pointer_x, float pointer_y);
void scroll_area_page_internal(lattice_ui_context* context,
                               lattice_ui_widget* focused, float direction);
void dropdown_select_option_internal(lattice_ui_widget* option);
lattice_ui_widget* dropdown_hit_option_internal(lattice_ui_widget* root,
                                                float x, float y);
bool dropdown_contains_point_internal(const lattice_ui_widget* dropdown,
                                      float x, float y);
bool dropdown_handle_key_internal(lattice_ui_context* context, uint32_t key);
float tabs_header_height_internal(const lattice_ui_widget* tabs);
bool tabs_header_contains_internal(const lattice_ui_widget* tabs,
                                   float x, float y);
void tabs_select_pointer_internal(lattice_ui_widget* tabs, float x);
void view_switch_set_active_internal(lattice_ui_widget* switcher,
                                     uint32_t index);
float scroll_area_thumb_top_internal(const lattice_ui_widget* widget);
float scroll_area_thumb_height_internal(const lattice_ui_widget* widget);
float scroll_area_thumb_left_internal(const lattice_ui_widget* widget);
float scroll_area_thumb_width_internal(const lattice_ui_widget* widget);
bool scroll_area_viewport_contains_internal(const lattice_ui_widget* widget,
                                           float x, float y);
float text_area_thumb_top_internal(const lattice_ui_widget* widget);
float text_area_thumb_height_internal(const lattice_ui_widget* widget);
void mark_dirty(lattice_ui_context* context);
lattice_ui_result_v1 dismiss_modal(lattice_ui_context* context,
                                   uint32_t reason);

}  // namespace lattice::ui::widgets
