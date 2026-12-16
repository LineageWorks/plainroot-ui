#pragma once

#include <plainroot/ui/accessibility.h>
#include <plainroot/ui/widgets.h>
#include <plainroot/ui/content.h>
#include <plainroot/ui/tree.h>
#include <plainroot/ui/motion.h>
#include <plainroot/ui/style.h>

#include <chrono>
#include <array>
#include <cstdint>
#include <deque>
#include <memory>
#include <utility>
#include <string>
#include <string_view>
#include <vector>

struct plainroot_ui_natural_size {
  float width = 0.0F;
  float height = 0.0F;
};
using plainroot_ui_layout_stage =
    std::vector<std::pair<plainroot_ui_widget*, plainroot_ui_rect_v1>>;

struct plainroot_ui_text_line {
  size_t start = 0;
  size_t length = 0;
  size_t logical_number = 1;
  bool continuation = false;
  bool soft_end = false;
  uint32_t direction = PLAINROOT_UI_TEXT_LTR;
  std::string display_text;
  std::vector<size_t> source_to_display;
  std::vector<size_t> display_to_source;
  std::vector<bool> display_source_boundary;
  plainroot_render_text_layout* layout = nullptr;
  plainroot_render_text_metrics_v1 metrics{};
  bool caret_map_ready = false;
  std::vector<plainroot_render_text_caret_stop_v1> visual_caret_stops;
  std::vector<size_t> logical_caret_stop_indices;
};

struct plainroot_ui_text_area_visual_paragraph_cache;
class plainroot_ui_text_area_visual_paragraph_worker;

struct plainroot_ui_text_area_paragraph_summary_data {
  plainroot_ui_text_area_paragraph_summary_v1 summary{};
  std::string shaping_context_utf8;
  uint32_t shaping_context_item_offset = 0;
  bool shaping_context_is_complete_paragraph = false;
  uint64_t document_id = 0;
  uint64_t document_revision = 0;
  uint64_t paragraph_document_byte_base = 0;
  uint64_t source_window_byte_offset = 0;
  uint64_t source_visual_output_budget_bytes = 0;
  uint32_t source_has_preceding_level = 0;
  uint32_t source_preceding_resolved_level = 0;
  uint32_t source_has_following_level = 0;
  uint32_t source_following_resolved_level = 0;
  std::vector<plainroot_render_text_bidi_source_visual_run_v1>
      source_visual_runs;
  std::shared_ptr<const std::string> complete_paragraph_utf8;
  std::shared_ptr<plainroot_ui_text_area_visual_paragraph_cache>
      visual_paragraph_cache;
  std::weak_ptr<plainroot_ui_text_area_visual_paragraph_cache>
      async_visual_paragraph_cache;
};

struct plainroot_ui_line_number_layout {
  size_t line_index = 0;
  plainroot_render_text_layout* layout = nullptr;
  plainroot_render_text_metrics_v1 metrics{};
};

struct plainroot_ui_rich_text_run {
  std::string text;
  std::string link_uri;
  size_t text_offset = 0;
  uint32_t color_role = PLAINROOT_UI_COLOR_ON_SURFACE_V3;
  uint32_t decorations = 0;
  plainroot_ui_link_activated_fn activated = nullptr;
  void* user_data = nullptr;
  size_t link_start = static_cast<size_t>(-1);
  plainroot_render_image_id image_id = 0;
  float image_width = 0;
  float image_height = 0;
};

struct plainroot_ui_rich_text_layout_cache_entry {
  uint64_t text_revision = 0;
  float width = 0.0F;
  float font_size = 0.0F;
  uint32_t direction = PLAINROOT_UI_TEXT_LTR;
  std::string language;
  plainroot_render_text_paragraph_layout* layout = nullptr;
  plainroot_render_text_paragraph_metrics_v1 metrics{};
};

struct plainroot_ui_table_text_data {
  std::string text;
  plainroot_render_text_layout* layout = nullptr;
  plainroot_render_text_metrics_v1 metrics{};
  uint32_t layout_direction = PLAINROOT_UI_TEXT_DIRECTION_INHERIT;
};

struct plainroot_ui_table_column_data {
  plainroot_ui_table_text_data header;
  float width_weight = 1.0F;
};

struct plainroot_ui_table_row_data {
  std::vector<plainroot_ui_table_text_data> cells;
};

constexpr uint32_t kTableNoColumn = static_cast<uint32_t>(-1);

struct plainroot_ui_responsive_rule_data {
  plainroot_ui_widget* branch = nullptr;
  plainroot_ui_responsive_rule_v1 rule{};
};

struct plainroot_ui_tree_state;

struct plainroot_ui_cached_text {
  std::string text;
  plainroot_render_text_layout* layout = nullptr;
  plainroot_render_text_metrics_v1 metrics{};
  float font_size = 0.0F;
  uint32_t direction = PLAINROOT_UI_TEXT_DIRECTION_INHERIT;
};

struct plainroot_ui_widget {
  plainroot_ui_context* owner = nullptr;
  uint64_t accessibility_id = 0;
  uint32_t role = PLAINROOT_UI_WIDGET_CONTAINER;
  uint32_t axis = PLAINROOT_UI_AXIS_VERTICAL;
  uint32_t compact_axis = PLAINROOT_UI_AXIS_VERTICAL;
  uint32_t text_direction = PLAINROOT_UI_TEXT_DIRECTION_INHERIT;
  uint32_t text_layout_direction = PLAINROOT_UI_TEXT_DIRECTION_INHERIT;
  uint32_t color_role = PLAINROOT_UI_COLOR_ON_SURFACE_V3;
  float spacing = 0.0F;
  float compact_max_width = 0.0F;
  float flex_weight = 0.0F;
  bool adaptive_axis_enabled = false;
  bool adaptive_axis_fit = false;
  bool centered_row = false;
  float corner_radius_override = -1.0F;
  plainroot_ui_rect_v1 bounds{};
  plainroot_ui_rect_v1 viewport_bounds{};
  plainroot_ui_rect_v1 content_bounds{};
  float scroll_x = 0.0F;
  float scroll_y = 0.0F;
  float laid_out_scroll_x = 0.0F;
  float laid_out_scroll_y = 0.0F;
  float preferred_viewport_width = 0.0F;
  float preferred_viewport_height = 0.0F;
  float fixed_content_width = 0.0F;
  float fixed_content_scale = 1.0F;
  float content_scale = 1.0F;
  float fixed_content_height = 0.0F;
  bool vertical_scroll_only = false;
  bool horizontal_scroll_only = false;
  bool scroll_to_horizontal_end = false;
  bool scroll_keyboard_navigation = false;
  bool code_block = false;
  float preferred_image_width = 0.0F;
  float preferred_image_height = 0.0F;
  float preferred_text_width = 0.0F;
  float minimum_width = 0.0F;
  float minimum_height = 0.0F;
  float label_text_scale = 1.0F;
  float label_font_weight = 400.0F;
  float label_letter_spacing = 0.0F;
  float label_line_height = 0.0F;
  uint32_t label_typography = 0;
  uint32_t css_label_typography = 0;
  float style_opacity = 1.0F;
  float style_opacity_from = 1.0F;
  float style_opacity_to = 1.0F;
  float style_opacity_target = 1.0F;
  plainroot_ui_transition_state_v1 style_opacity_transition{};
  bool style_opacity_initialized = false;
  bool style_opacity_animating = false;
  uint32_t surface_color_role = UINT32_MAX;
  float icon_size = 0.0F;
  float padding_left = 0.0F;
  float padding_top = 0.0F;
  float padding_right = 0.0F;
  float padding_bottom = 0.0F;
  float column_spacing = 0.0F;
  float row_spacing = 0.0F;
  bool toolbar_end_slot = false;
  float grid_min_column_width = 0.0F;
  float split_ratio = 0.5F;
  float split_first_minimum = 0.0F;
  float split_second_minimum = 0.0F;
  float split_divider_size = 8.0F;
  uint32_t horizontal_alignment = PLAINROOT_UI_ALIGN_STRETCH;
  uint32_t vertical_alignment = PLAINROOT_UI_ALIGN_STRETCH;
  uint32_t grid_columns = 1;
  bool adaptive_grid_enabled = false;
  uint32_t list_item_variant = PLAINROOT_UI_LIST_ITEM_ONE_LINE;
  std::vector<plainroot_ui_table_column_data> table_columns;
  std::vector<plainroot_ui_table_row_data> table_rows;
  plainroot_ui_table_text_data table_sort_ascending_text;
  plainroot_ui_table_text_data table_sort_descending_text;
  plainroot_ui_table_sort_changed_fn table_sort_changed = nullptr;
  void* table_sort_user_data = nullptr;
  uint32_t table_sort_column = kTableNoColumn;
  uint32_t table_sort_direction = PLAINROOT_UI_TABLE_SORT_ASCENDING;
  uint32_t table_hover_column = kTableNoColumn;
  uint32_t table_keyboard_column = 0;
  uint32_t table_keyboard_pressed_key = 0;
  uint32_t table_pressed_column = kTableNoColumn;
  bool table_pressed_sort_chip = false;
  uint32_t pagination_page_index = 0;
  uint32_t pagination_page_count = 0;
  plainroot_ui_widget* pagination_previous_button = nullptr;
  plainroot_ui_widget* pagination_page_label = nullptr;
  plainroot_ui_widget* pagination_next_button = nullptr;
  plainroot_ui_pagination_page_changed_fn pagination_changed = nullptr;
  void* pagination_user_data = nullptr;
  plainroot_ui_widget* carousel_switcher = nullptr;
  plainroot_ui_widget* carousel_controls = nullptr;
  plainroot_ui_widget* carousel_pagination = nullptr;
  float carousel_scroll_delta = 0;
  uint32_t active_index = 0;
  bool responsive_view_enabled = false;
  plainroot_ui_widget* responsive_default_branch = nullptr;
  plainroot_ui_widget* responsive_saved_focus = nullptr;
  std::vector<plainroot_ui_responsive_rule_data> responsive_rules;
  uint32_t outgoing_view_index = 0;
  plainroot_ui_transition_state_v1 view_transition{};
  plainroot_ui_motion_state_v1 view_transition_motion{};
  bool has_outgoing_view = false;
  bool view_transition_animating = false;
  bool view_transition_uses_spring = false;
  plainroot_ui_transition_state_v1 presence_transition{};
  bool presence_visible = true;
  bool presence_transition_animating = false;
  plainroot_ui_motion_state_v1 tab_indicator_motion{};
  float tab_indicator_target = 0.0F;
  bool tab_indicator_initialized = false;
  bool tab_indicator_animating = false;
  plainroot_ui_motion_state_v1 interaction_state_motion{};
  bool interaction_state_initialized = false;
  uint32_t divider_color_role = PLAINROOT_UI_COLOR_OUTLINE_VARIANT_V3;
  uint32_t card_variant = PLAINROOT_UI_CARD_ELEVATED;
  uint32_t chip_type = PLAINROOT_UI_CHIP_ASSIST;
  uint32_t badge_variant = 0;
  std::string badge_label;
  std::string badge_accessible_description;
  std::string badge_layout_language;
  float badge_layout_font_size = 0.0F;
  uint32_t badge_layout_direction = PLAINROOT_UI_TEXT_DIRECTION_INHERIT;
  plainroot_render_text_layout* badge_layout = nullptr;
  plainroot_render_text_metrics_v1 badge_metrics{};
  plainroot_core_civil_date_v1 picker_selected_date{};
  plainroot_core_civil_date_v1 picker_today{};
  plainroot_core_civil_date_v1 picker_minimum_date{};
  plainroot_core_civil_date_v1 picker_maximum_date{};
  plainroot_core_civil_date_v1 picker_focused_date{};
  bool picker_has_selected_date = false;
  bool picker_has_today = false;
  bool picker_has_minimum_date = false;
  bool picker_has_maximum_date = false;
  uint32_t picker_display_year = 1970;
  uint32_t picker_display_month = 1;
  uint32_t picker_first_day_of_week = 0;
  uint32_t picker_calendar_system = PLAINROOT_UI_CALENDAR_GREGORIAN;
  std::string picker_calendar_locale;
  std::string picker_calendar_title;
  std::array<plainroot_core_civil_date_v1, 42> picker_calendar_cells{};
  std::array<uint32_t, 42> picker_calendar_cell_days{};
  std::array<bool, 42> picker_calendar_cell_in_month{};
  std::array<std::string, 12> picker_month_names{};
  std::array<std::string, 7> picker_weekday_names{};
  uint32_t picker_hover_date = 0;
  uint32_t picker_hour = 0;
  uint32_t picker_minute = 0;
  uint32_t picker_second = 0;
  uint32_t picker_nanosecond = 0;
  uint32_t picker_minimum_minute_of_day = 0;
  uint32_t picker_maximum_minute_of_day = 23 * 60 + 59;
  uint32_t picker_time_mode = PLAINROOT_UI_TIME_PICKER_DIAL;
  uint32_t picker_time_segment = 0;
  bool picker_use_24_hour_time = false;
  std::string picker_am_label;
  std::string picker_pm_label;
  std::string picker_dial_mode_name;
  std::string picker_input_mode_name;
  std::string picker_time_digit_buffer;
  uint32_t picker_time_digit_segment = 0;
  std::chrono::steady_clock::time_point picker_time_digit_at{};
  uint32_t picker_time_hover_index = static_cast<uint32_t>(-1);
  std::vector<plainroot_ui_cached_text> picker_text_cache;
  uint32_t image_source_width = 0;
  uint32_t image_source_height = 0;
  uint32_t image_fit = PLAINROOT_UI_IMAGE_FIT_CONTAIN;
  uint32_t button_style = PLAINROOT_UI_BUTTON_STYLE_RAISED;
  uint32_t button_text_alignment = PLAINROOT_UI_ALIGN_CENTER;
  bool icon_button = false;
  plainroot_ui_button_activated_fn pointer_clicked = nullptr;
  plainroot_ui_button_activated_fn pointer_double_clicked = nullptr;
  void* pointer_click_data = nullptr;
  plainroot_ui_pointer_click_fn pointer_click_v2 = nullptr;
  uint32_t pointer_press_modifiers = 0;
  plainroot_ui_button_activated_fn context_menu_callback = nullptr;
  void* context_menu_data = nullptr;
  plainroot_ui_rubber_band_fn rubber_band_callback = nullptr;
  plainroot_ui_rubber_band_update_fn rubber_band_update = nullptr;
  void* rubber_band_data = nullptr;
  bool selection_tile = false;
  bool selection_tile_stacked = false;
  bool navigation_drawer = false;
  bool navigation_drawer_compact = false;
  bool navigation_drawer_item = false;
  plainroot_render_text_layout* leading_icon_layout = nullptr;
  plainroot_render_text_metrics_v1 leading_icon_metrics{};
  bool toggle_icon_button = false;
  bool fab_button = false;
  bool extended_fab = false;
  bool fab_large = false;
  float fab_icon_size = 24.0F;
  uint32_t progress_type = PLAINROOT_UI_PROGRESS_LINEAR;
  uint32_t progress_style = PLAINROOT_UI_PROGRESS_STYLE_STANDARD;
  float progress_value = 0.0F;
  bool progress_determinate = true;
  bool progress_paused = false;
  float progress_phase_offset = 0.0F;
  float progress_phase_at_pause = 0.0F;
  plainroot_render_image_id image_id = 0;
  plainroot_ui_widget* parent = nullptr;
  std::vector<plainroot_ui_widget*> children;
  plainroot_ui_widget* tree_owner = nullptr;
  uint64_t tree_node_id = 0;
  uint64_t tree_action_id = 0;
  std::shared_ptr<plainroot_ui_tree_state> tree_state;
  bool pending_destroy = false;
  bool destroying = false;
  std::string text;
  std::string tooltip_text;
  std::string tooltip_supporting_text;
  std::vector<std::string> style_classes;
  bool enabled = true;
  bool accessibility_decorative = false;
  std::string accessible_name;
  std::string accessible_description;
  std::optional<std::string> accessible_text;
  mutable std::vector<plainroot_ui_accessible_text_span_v1> accessible_text_spans;
  uint32_t accessible_text_caret = 0;
  std::string accessibility_value;
  std::string form_label;
  std::string form_description;
  std::string form_error;
  std::string placeholder;
  std::string link_uri;
  std::vector<plainroot_ui_rich_text_run> rich_text_runs;
  std::vector<plainroot_ui_rich_text_layout_cache_entry>
      paragraph_layout_cache;
  uint64_t rich_text_revision = 0;
  plainroot_render_text_paragraph_layout* paragraph_layout = nullptr;
  plainroot_render_text_paragraph_metrics_v1 paragraph_metrics{};
  size_t active_link_run = 0;
  plainroot_render_text_layout* text_layout = nullptr;
  plainroot_render_text_layout* ellipsis_layout = nullptr;
  const plainroot_render_text_layout* ellipsis_source_layout = nullptr;
  float ellipsis_width = -1.0F;
  bool overflow_tooltip = false;
  plainroot_render_text_layout* placeholder_layout = nullptr;
  plainroot_render_text_layout* display_layout = nullptr;
  plainroot_render_text_layout* form_error_layout = nullptr;
  plainroot_render_text_layout* range_display_layout = nullptr;
  plainroot_render_text_layout* chip_check_layout = nullptr;
  plainroot_render_text_layout* chip_remove_layout = nullptr;
  plainroot_render_text_layout* fab_icon_layout = nullptr;
  plainroot_render_text_layout* tooltip_layout = nullptr;
  plainroot_render_text_paragraph_layout* tooltip_supporting_layout = nullptr;
  plainroot_render_text_metrics_v1 text_metrics{};
  plainroot_render_text_metrics_v1 ellipsis_metrics{};
  plainroot_render_text_metrics_v1 display_metrics{};
  plainroot_render_text_metrics_v1 form_error_metrics{};
  plainroot_render_text_metrics_v1 range_display_metrics{};
  plainroot_render_text_metrics_v1 chip_check_metrics{};
  plainroot_render_text_metrics_v1 chip_remove_metrics{};
  plainroot_render_text_metrics_v1 fab_icon_metrics{};
  plainroot_render_text_metrics_v1 tooltip_metrics{};
  plainroot_render_text_paragraph_metrics_v1 tooltip_supporting_metrics{};
  plainroot_render_text_metrics_v1 placeholder_metrics{};
  std::vector<plainroot_ui_text_line> text_lines;
  std::vector<plainroot_ui_text_color_range_v1> text_area_color_ranges;
  std::vector<plainroot_ui_text_area_paragraph_summary_data>
      text_area_paragraph_summaries;
  std::vector<plainroot_ui_line_number_layout> line_number_layouts;
  plainroot_render_text_layout* line_number_measure_layout = nullptr;
  plainroot_render_text_metrics_v1 line_number_measure_metrics{};
  uint32_t line_number_measure_digits = 0;
  bool text_area_line_numbers = false;
  uint32_t text_area_wrap_column = 0;
  float text_area_wrap_width = 0.0F;
  float text_area_column_advance = 0.0F;
  bool async_paragraph_analysis = false;
  uint32_t visible_lines = 1;
  size_t first_visible_line = 0;
  size_t cursor = 0;
  size_t selection_anchor = 0;
  uint32_t cursor_affinity = PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
  uint32_t selection_anchor_affinity =
      PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING;
  float text_area_preferred_caret_x = 0.0F;
  bool text_area_preferred_caret_x_valid = false;
  uint32_t max_bytes = 0;
  int32_t radio_value = 0;
  int32_t selected_value = 0;
  double range_minimum = 0.0;
  double range_maximum = 1.0;
  double range_step = 0.0;
  double range_value = 0.0;
  uint32_t field_mode = 0;
  float text_field_scroll_x = 0.0F;
  bool checked = false;
  bool form_supporting_text = false;
  bool dropdown_open = false;
  bool menu_open = false;
  bool menu_click_through = false;
  bool menu_has_pointer_position = false;
  bool menu_item_radio = false;
  bool menu_item_check = false;
  bool menu_item_selected = false;
  float menu_pointer_x = 0.0F;
  float menu_pointer_y = 0.0F;
  float menu_max_height = 0.0F;
  bool popup_follow_focus = true;
  plainroot_ui_widget* menu_anchor = nullptr;
  plainroot_ui_widget* menu_owner = nullptr;
  std::vector<plainroot_ui_widget*> owned_menus;
  plainroot_ui_widget* menu_parent = nullptr;
  plainroot_ui_widget* menu_parent_item = nullptr;
  plainroot_ui_widget* menu_submenu = nullptr;
  plainroot_ui_widget* disclosure_header_action = nullptr;
  bool expanded = false;
  bool has_selected_value = false;
  plainroot_ui_button_activated_fn callback = nullptr;
  plainroot_ui_button_activated_fn secondary_callback = nullptr;
  plainroot_ui_link_activated_fn link_activated = nullptr;
  plainroot_ui_value_changed_fn value_changed = nullptr;
  plainroot_ui_value_changed_fn text_submitted = nullptr;
  void* text_submit_data = nullptr;
  plainroot_ui_value_changed_fn text_area_selection_changed = nullptr;
  void* text_area_selection_data = nullptr;
  plainroot_ui_value_changed_fn tabs_changed = nullptr;
  void* tabs_changed_data = nullptr;
  plainroot_ui_widget_render_fn render_callback = nullptr;
  void* callback_data = nullptr;
  plainroot_ui_widget_input_fn input_callback = nullptr;
  plainroot_ui_widget_text_input_fn text_input_callback = nullptr;
  plainroot_ui_widget_scroll_fn scroll_callback = nullptr;
  void* input_callback_data = nullptr;
  plainroot_ui_widget_scroll_input_fn scroll_input_callback = nullptr;
  plainroot_ui_widget_middle_fn middle_callback = nullptr;
  void* pointer_callback_data = nullptr;
  uint32_t accessibility_role_override = 0;

  ~plainroot_ui_widget() {
    plainroot_render_text_layout_destroy(text_layout);
    plainroot_render_text_layout_destroy(leading_icon_layout);
    plainroot_render_text_layout_destroy(ellipsis_layout);
    plainroot_render_text_layout_destroy(placeholder_layout);
    plainroot_render_text_layout_destroy(display_layout);
    plainroot_render_text_layout_destroy(form_error_layout);
    plainroot_render_text_layout_destroy(range_display_layout);
    plainroot_render_text_layout_destroy(chip_check_layout);
    plainroot_render_text_layout_destroy(chip_remove_layout);
    plainroot_render_text_layout_destroy(fab_icon_layout);
    plainroot_render_text_layout_destroy(tooltip_layout);
    plainroot_render_text_paragraph_layout_destroy(tooltip_supporting_layout);
    plainroot_render_text_layout_destroy(badge_layout);
    for (const auto& entry : paragraph_layout_cache)
      plainroot_render_text_paragraph_layout_destroy(entry.layout);
    for (const auto& line : text_lines)
      plainroot_render_text_layout_destroy(line.layout);
    for (const auto& line_number : line_number_layouts)
      plainroot_render_text_layout_destroy(line_number.layout);
    plainroot_render_text_layout_destroy(line_number_measure_layout);
    for (const auto& column : table_columns)
      plainroot_render_text_layout_destroy(column.header.layout);
    plainroot_render_text_layout_destroy(table_sort_ascending_text.layout);
    plainroot_render_text_layout_destroy(table_sort_descending_text.layout);
    for (const auto& row : table_rows)
      for (const auto& cell : row.cells)
        plainroot_render_text_layout_destroy(cell.layout);
    for (const auto& cached : picker_text_cache)
      plainroot_render_text_layout_destroy(cached.layout);
  }
};

struct plainroot_ui_style_rule_data {
  uint32_t widget_role = 0;
  std::vector<std::string> classes;
  uint32_t state_mask = 0;
  uint32_t state_values = 0;
  plainroot_ui_style_declarations_v1 declarations{};
  plainroot_ui_style_declarations_v2 declarations_v2{};
  plainroot_ui_style_declarations_v3 declarations_v3{};
  plainroot_ui_responsive_rule_v1 viewport_condition{};
  uint32_t css_typography = 0;
  uint32_t css_transition_easing = PLAINROOT_UI_TRANSITION_EASING_STANDARD;
  float css_opacity = 1.0F;
  float css_transition_duration_seconds = 0.0F;
  bool is_v2 = false;
  bool is_v3 = false;
  bool has_viewport_condition = false;
  bool viewport_condition_impossible = false;
  bool has_css_typography = false;
  bool has_css_opacity = false;
  bool has_css_transition = false;
};

struct plainroot_ui_style_effects_internal {
  uint32_t typography = 0;
  uint32_t transition_easing = PLAINROOT_UI_TRANSITION_EASING_STANDARD;
  float opacity = 1.0F;
  float transition_duration_seconds = 0.0F;
  bool has_typography = false;
  bool has_opacity = false;
  bool has_transition = false;
};

struct plainroot_ui_accessibility_event_data {
  uint64_t node_id = 0;
  uint32_t changes = 0;
  uint32_t priority = 0;
  std::string message;
};

struct plainroot_ui_context {
  plainroot_ui_theme_v1 theme{};
  uint32_t motion_scheme = PLAINROOT_UI_MOTION_SCHEME_STANDARD;
  bool has_active_animations = false;
  std::array<std::array<float, 4>, PLAINROOT_UI_COLOR_ROLE_COUNT_V5>
      semantic_colors{};
  std::array<float, PLAINROOT_UI_SPACING_COUNT_V2> spacing_tokens{};
  plainroot_render_text_context* text_context = nullptr;
  plainroot_render_text_context* icon_context = nullptr;
  std::array<plainroot_render_text_context*, 3> rich_text_faces{};
  std::string language;
  std::string selected_text;
  uint32_t text_direction = PLAINROOT_UI_TEXT_LTR;
  std::vector<std::unique_ptr<plainroot_ui_widget>> widgets;
  std::unique_ptr<plainroot_ui_text_area_visual_paragraph_worker>
      visual_paragraph_worker;
  plainroot_ui_text_analysis_wakeup_fn_v1 text_analysis_wakeup = nullptr;
  void* text_analysis_wakeup_data = nullptr;
  uint64_t next_accessibility_id = 1;
  uint64_t accessibility_revision = 1;
  std::deque<plainroot_ui_accessibility_event_data> accessibility_events;
  std::string last_accessibility_message;
  bool accessibility_tree_changed = false;
  std::size_t operation_depth = 0;
  bool clear_pending = false;
  std::vector<plainroot_ui_style_rule_data> style_rules;
  std::string stylesheet_source;
  bool stylesheet_active = false;
  float logical_viewport_width = 0.0F;
  float logical_viewport_height = 0.0F;
  bool has_logical_viewport = false;
  plainroot_ui_widget* hovered = nullptr;
  plainroot_ui_widget* root = nullptr;
  plainroot_ui_widget* modal_root = nullptr;
  plainroot_ui_widget* open_dropdown = nullptr;
  std::string popup_prefix;
  std::chrono::steady_clock::time_point popup_prefix_deadline{};
  plainroot_ui_widget* open_menu = nullptr;
  plainroot_ui_widget* snackbar_widget = nullptr;
  plainroot_ui_widget* focus_before_snackbar = nullptr;
  float progress_phase = 0.0F;
  bool compact_typography = false;
  plainroot_ui_widget* menu_focus_before = nullptr;
  plainroot_ui_widget* tooltip_target = nullptr;
  plainroot_ui_widget* tooltip_visible = nullptr;
  plainroot_ui_overflow_tooltip_fn overflow_tooltip_callback = nullptr;
  void* overflow_tooltip_data = nullptr;
  std::chrono::steady_clock::time_point tooltip_show_at{};
  bool pointer_modality = false;
  bool tab_navigation_pending = false;
  bool tab_navigation_held = false;
  bool tab_navigation_backwards = false;
  std::chrono::steady_clock::time_point tab_navigation_started_at{};
  bool tooltip_refresh_pending = false;
  uint64_t preedit_field = 0, ime_caret_field = 0;
  std::unique_ptr<plainroot_render_text_layout, decltype(&plainroot_render_text_layout_destroy)>
      preedit_layout{nullptr, plainroot_render_text_layout_destroy};
  plainroot_render_text_metrics_v1 preedit_metrics{};
  size_t preedit_length = 0;
  int32_t preedit_cursor_begin = 0, preedit_cursor_end = 0;
  plainroot_ui_rect_v1 ime_caret{};
  plainroot_ui_widget* focused = nullptr;
  size_t focused_link_run = static_cast<size_t>(-1);
  plainroot_ui_widget* focus_before_modal = nullptr;
  plainroot_ui_widget* pressed = nullptr;
  plainroot_ui_widget* middle_owner = nullptr;
  float middle_x = 0.0F;
  float middle_y = 0.0F;
  bool middle_callback_active = false;
  plainroot_ui_widget* keyboard_pressed = nullptr;
  uint32_t keyboard_pressed_key = 0;
  size_t pressed_link_run = static_cast<size_t>(-1);
  plainroot_ui_widget* scroll_drag_widget = nullptr;
  float scroll_drag_grab_offset = 0.0F;
  bool scroll_drag_horizontal = false;
  plainroot_ui_rect_v1 modal_panel_bounds{};
  plainroot_ui_rect_v1 modal_sheet_handle_bounds{};
  plainroot_ui_modal_options_v1 modal_options{};
  uint32_t modal_sheet_edge = 0;
  bool modal_sheet_adaptive = false;
  bool modal_sheet_drag_enabled = false;
  bool modal_sheet_dragging = false;
  float modal_sheet_drag_start_x = 0.0F;
  float modal_sheet_drag_start_y = 0.0F;
  plainroot_ui_transition_state_v1 modal_sheet_transition{};
  uint32_t modal_sheet_pending_dismiss_reason = 0;
  bool modal_sheet_animating = false;
  bool modal_sheet_dismissing = false;
  plainroot_ui_modal_dismissed_fn modal_dismissed = nullptr;
  void* modal_user_data = nullptr;
  bool laid_out = false;
  bool has_layout = false;
  uint8_t last_custom_event_handling = PLAINROOT_UI_EVENT_UNHANDLED;
  bool has_active_clip = false;
  plainroot_ui_rect_v1 active_clip{};
  bool text_selection_dragging = false;
  bool dropdown_dismissed_on_pointer_down = false;
  bool menu_dismissed_on_pointer_down = false;
  uint32_t text_drag_mode = 0;
  struct pending_click {
    plainroot_ui_widget* widget;
    float x;
    float y;
    std::chrono::steady_clock::time_point at;
  };
  std::vector<pending_click> pending_clicks;
  struct {
    plainroot_ui_widget* area = nullptr;
    plainroot_ui_widget* modal_scope = nullptr;
    float start_x = 0;
    float start_y = 0;
    uint32_t modifiers = 0;
    bool active = false;
    plainroot_ui_rect_v1 bounds{};
  } rubber_band;
  uint32_t text_click_count = 0;
  size_t text_drag_word_start = 0;
  size_t text_drag_word_end = 0;
  size_t text_drag_line_start = 0;
  size_t text_drag_line_end = 0;
  size_t text_drag_line_index = 0;
  plainroot_ui_widget* last_text_click_widget = nullptr;
  float last_text_click_x = 0.0F;
  float last_text_click_y = 0.0F;
  std::chrono::steady_clock::time_point last_text_click_time{};

  ~plainroot_ui_context();
};

namespace plainroot::ui::widgets {

void flush_deferred_widget_destruction_internal(
    plainroot_ui_context* context) noexcept;
void cancel_visual_paragraph_analysis_internal(
    plainroot_ui_context* context) noexcept;

void cancel_rubber_band_internal(plainroot_ui_context* context);
bool cancel_hidden_rubber_band_internal(plainroot_ui_context* context);

struct context_operation_scope {
  explicit context_operation_scope(plainroot_ui_context* value) noexcept
      : context(value) {
    if (context != nullptr) ++context->operation_depth;
  }

  ~context_operation_scope() {
    if (context == nullptr || context->operation_depth == 0) return;
    --context->operation_depth;
    if (context->operation_depth == 0)
      flush_deferred_widget_destruction_internal(context);
  }

  context_operation_scope(const context_operation_scope&) = delete;
  context_operation_scope& operator=(const context_operation_scope&) = delete;

 private:
  plainroot_ui_context* context;
};

const unsigned char* bundled_icon_font_data(size_t* size) noexcept;
plainroot_render_text_layout* create_bundled_icon_layout_internal(
    plainroot_ui_context* context, uint32_t icon, float size,
    plainroot_render_text_metrics_v1* metrics);

inline constexpr float kScrollBarSize = 10.0F;
inline constexpr float kScrollBarEndMargin = 4.0F;
inline constexpr float kTextAreaScrollBarGutter = 14.0F;
inline constexpr float kDropdownIndicatorReserve = 28.0F;

plainroot_ui_style_declarations_v1 resolve_style_internal(
    const plainroot_ui_widget* widget);
plainroot_ui_style_declarations_v2 resolve_style_internal_v2(
    const plainroot_ui_widget* widget);
plainroot_ui_style_effects_internal resolve_style_effects_internal(
    const plainroot_ui_widget* widget);
void update_style_opacity_targets_internal(plainroot_ui_context* context);
float styled_padding_internal(const plainroot_ui_widget* widget,
                              uint32_t edge, float fallback);
float styled_gap_internal(const plainroot_ui_widget* widget, float fallback);
struct StyledMargins {
  float left = 0.0F;
  float top = 0.0F;
  float right = 0.0F;
  float bottom = 0.0F;
};
StyledMargins styled_margins_internal(const plainroot_ui_widget* widget);
float spacing_token_internal(const plainroot_ui_context* context,
                            uint32_t token);
float effective_label_text_scale_internal(const plainroot_ui_widget* widget);
float effective_label_letter_spacing_internal(
    const plainroot_ui_widget* widget);
float effective_label_line_height_internal(const plainroot_ui_widget* widget);
float effective_label_font_weight_internal(const plainroot_ui_widget* widget);
uint32_t stylesheet_typography_internal(const plainroot_ui_widget* widget);
struct label_typography_metrics_internal {
  float size = 0.0F;
  float line_height = 0.0F;
  float weight = 400.0F;
  float tracking = 0.0F;
};
label_typography_metrics_internal label_typography_metrics_for_role_internal(
    uint32_t typography);
float effective_rich_text_font_size_internal(
    const plainroot_ui_context* context);
uint32_t text_direction_internal(const plainroot_ui_widget* widget);

plainroot_ui_result_v1 make_text_layout(
    const plainroot_ui_context* context, std::string_view text,
    plainroot_render_text_context* text_context,
    plainroot_render_text_layout** layout,
    plainroot_render_text_metrics_v1* metrics,
    uint32_t text_direction = PLAINROOT_UI_TEXT_DIRECTION_INHERIT,
    float text_scale = 1.0F, float font_weight = 400.0F,
    float letter_spacing = 0.0F, float line_height = 0.0F,
    const plainroot_render_text_ascii_summary_v1* ascii_summary = nullptr,
    const plainroot_render_text_uniform_paragraph_summary_v1*
        uniform_summary = nullptr,
    const char* shaping_context_utf8 = nullptr,
    uint32_t shaping_context_utf8_length = 0,
    uint32_t shaping_context_item_offset = 0,
    bool shaping_context_is_complete_paragraph = false,
    bool use_shaping_context_for_bidi = false);
bool overflow_tooltip_needed(const plainroot_ui_widget* widget);
plainroot_ui_result_v1 update_label_ellipsis_internal(
    plainroot_ui_widget* widget, float available_width);

bool color_role_for_variable_internal(std::string_view name, uint32_t* role);

bool owns_widget(const plainroot_ui_context* context,
                const plainroot_ui_widget* widget);
bool is_container(const plainroot_ui_widget* widget);
bool disclosure_header_action_visible_internal(
    const plainroot_ui_widget* disclosure);
void resolve_responsive_views_internal(plainroot_ui_context* context,
                                       plainroot_ui_widget* root,
                                       float width, float height);
void responsive_branch_changed_internal(
    plainroot_ui_context* context, plainroot_ui_widget* responsive_view,
    plainroot_ui_widget* old_branch, plainroot_ui_widget* new_branch);
plainroot_ui_natural_size natural_size_internal(
    const plainroot_ui_widget* widget);
float minimum_reflow_width_internal(const plainroot_ui_widget* widget);
float adaptive_child_minimum_width_internal(const plainroot_ui_widget* child,
                                            float natural_width);
uint32_t layout_axis_for_width_internal(const plainroot_ui_widget* widget,
                                        float width);
uint32_t grid_columns_for_width_internal(const plainroot_ui_widget* widget,
                                         float width);
float wrap_height_for_width_internal(const plainroot_ui_widget* widget,
                                    float width);
std::array<plainroot_ui_rect_v1, 3> centered_row_bounds_internal(
    const plainroot_ui_widget* widget, const plainroot_ui_rect_v1& bounds);
void stage_layout_internal(plainroot_ui_widget* widget,
                           const plainroot_ui_rect_v1& bounds,
                           plainroot_ui_layout_stage& staged);
plainroot_ui_rect_v1 split_divider_bounds_internal(
    const plainroot_ui_widget* widget);
plainroot_ui_widget* create_widget_internal(plainroot_ui_context* context,
                                          uint32_t role,
                                          float flex_weight);
plainroot_ui_result_v1 set_widget_text_internal(plainroot_ui_widget* widget,
                                              const std::string& text);
plainroot_ui_result_v1 set_text_area_internal(plainroot_ui_widget* widget,
                                            const std::string& text,
                                            bool force_rebuild = false);
plainroot_ui_result_v1 set_text_area_internal(plainroot_ui_widget* widget,
                                            std::string&& text,
                                            bool force_rebuild = false);
plainroot_ui_result_v1 set_text_area_with_paragraph_summaries_internal(
    plainroot_ui_widget* widget, std::string&& text,
    const plainroot_ui_text_area_paragraph_summary_v2* summaries,
    size_t summary_count,
    const plainroot_ui_text_area_paragraph_summary_v3* identities = nullptr,
    const plainroot_ui_text_area_paragraph_summary_v4* source_runs = nullptr,
    const plainroot_ui_text_area_paragraph_summary_v5* source_edges = nullptr);
bool try_create_text_area_visual_paragraph_range_layout(
    plainroot_ui_widget* widget,
    plainroot_ui_text_area_paragraph_summary_data* summary,
    size_t source_slice_byte_offset, size_t source_slice_byte_length,
    plainroot_render_text_layout** layout,
    plainroot_render_text_metrics_v1* metrics);
void ensure_text_area_cursor_visible_internal(plainroot_ui_widget* widget);
float text_layout_cursor_x_internal(plainroot_render_text_layout* layout,
                                    size_t byte_position, size_t text_length,
                                    uint32_t affinity =
                                        PLAINROOT_RENDER_TEXT_CARET_AFFINITY_LEADING);
bool text_layout_caret_from_x_internal(
    plainroot_render_text_layout* layout, size_t text_length, float x,
    plainroot_render_text_caret_stop_v1* stop);
std::vector<std::pair<float, float>> text_layout_selection_spans_internal(
    plainroot_render_text_layout* layout, size_t text_length, size_t begin,
    size_t end);
bool scroll_area_keep_visible_internal(plainroot_ui_context* context,
                                       plainroot_ui_widget* widget);
void scroll_project_rect_internal(const plainroot_ui_widget* area,
                                  plainroot_ui_rect_v1& rect);
void scroll_unproject_point_internal(const plainroot_ui_widget* area,
                                     float& x, float& y);
plainroot_ui_event_v1 local_pointer_event_internal(
    const plainroot_ui_widget* widget, const plainroot_ui_event_v1& event);
void scroll_area_by_internal(plainroot_ui_widget* widget, float dx, float dy);
void scroll_area_set_from_pointer_internal(plainroot_ui_context* context,
                                           float pointer_x, float pointer_y);
void scroll_area_page_internal(plainroot_ui_context* context,
                               plainroot_ui_widget* focused, float direction,
                               bool shift);
void dropdown_select_option_internal(plainroot_ui_widget* option);
plainroot_ui_widget* dropdown_hit_option_internal(plainroot_ui_widget* root,
                                                float x, float y);
bool dropdown_contains_point_internal(const plainroot_ui_widget* dropdown,
                                      float x, float y);
bool dropdown_handle_key_internal(plainroot_ui_context* context, uint32_t key);
plainroot_ui_widget* menu_hit_item_internal(plainroot_ui_widget* menu,
                                            float x, float y);
plainroot_ui_widget* menu_hit_item_any_internal(
    const plainroot_ui_context* context, float x, float y);
bool menu_contains_point_internal(const plainroot_ui_widget* menu,
                                  float x, float y);
bool menu_chain_contains_point_internal(const plainroot_ui_context* context,
                                        float x, float y);
bool popup_scroll_pointer_internal(plainroot_ui_context* context,
                                   const plainroot_ui_event_v1& event);
bool popup_handle_text_internal(plainroot_ui_context* context, const char* utf8,
                                uint32_t length);
bool menu_handle_scroll_internal(plainroot_ui_context* context, float x,
                                 float y, float delta_y);
void menu_open_submenu_internal(plainroot_ui_context* context,
                                plainroot_ui_widget* item);
void set_menu_radio_selection_internal(plainroot_ui_widget* item,
                                       bool selected);
void menu_hover_item_internal(plainroot_ui_context* context,
                              plainroot_ui_widget* item);
void menu_close_deepest_internal(plainroot_ui_context* context);
bool menu_handle_key_internal(plainroot_ui_context* context, uint32_t key);
bool input_chip_remove_hit_internal(const plainroot_ui_widget* chip,
                                    float x, float y);
bool snackbar_contains_point_internal(const plainroot_ui_context* context,
                                      float x, float y);
bool emit_custom_widget_internal(plainroot_ui_context* context,
                                 plainroot_ui_widget* widget,
                                 plainroot_render_command_list_v2* commands);
bool emit_progress_indicator_internal(
    plainroot_ui_context* context, const plainroot_ui_widget* widget,
    plainroot_render_command_list_v2* commands);
bool emit_badge_internal(plainroot_ui_context* context,
                         plainroot_ui_widget* widget,
                         plainroot_render_command_list_v2* commands);
void menu_close_internal(plainroot_ui_context* context, bool restore_anchor);
plainroot_ui_rect_v1 tab_header_bounds_internal(const plainroot_ui_widget* tabs, size_t index);
float tabs_header_height_internal(const plainroot_ui_widget* tabs);
plainroot_ui_natural_size table_natural_size_internal(
    const plainroot_ui_widget* table);
plainroot_ui_result_v1 ensure_table_text_direction_internal(
    const plainroot_ui_widget* table);
float table_row_height_internal(const plainroot_ui_widget* table);
std::vector<float> table_column_widths_internal(
    const plainroot_ui_widget* table, float available_width);
plainroot_ui_rect_v1 table_column_bounds_internal(
    const plainroot_ui_widget* table, uint32_t column);
bool table_header_has_keyboard_focus_internal(
    const plainroot_ui_widget* table, size_t column);
uint32_t table_column_at_internal(const plainroot_ui_widget* table,
                                  float x, float y);
bool table_sort_chip_contains_internal(const plainroot_ui_widget* table,
                                       uint32_t column, float x, float y);
void update_table_header_hover_internal(plainroot_ui_context* context,
                                        float x, float y);
bool table_handle_input_internal(plainroot_ui_context* context,
                                 plainroot_ui_widget* table,
                                 const plainroot_ui_event_v1* event);
std::string format_number_internal(const plainroot_ui_context* context,
                                   double value,
                                   uint32_t minimum_integer_digits,
                                   uint32_t minimum_fraction_digits,
                                   uint32_t maximum_fraction_digits,
                                   bool use_grouping);
bool emit_table_widget_internal(plainroot_ui_context* context,
                                plainroot_ui_widget* table,
                                plainroot_render_command_list_v2* commands);
bool emit_tree_row_internal(plainroot_ui_context* context,
                            plainroot_ui_widget* row,
                            plainroot_render_command_list_v2* commands);
plainroot_ui_natural_size date_time_picker_natural_size_internal(
    const plainroot_ui_widget* widget);
float date_time_picker_minimum_width_internal(
    const plainroot_ui_widget* widget);
bool emit_date_time_picker_internal(
    plainroot_ui_context* context, plainroot_ui_widget* widget,
    plainroot_render_command_list_v2* commands);
bool date_time_picker_pointer_internal(plainroot_ui_context* context,
                                       plainroot_ui_widget* widget,
                                       uint32_t event_type, float x, float y);
bool date_time_picker_consumes_key_internal(const plainroot_ui_widget* widget,
                                            uint32_t key);
bool date_time_picker_key_internal(plainroot_ui_context* context,
                                   plainroot_ui_widget* widget,
                                   const plainroot_ui_event_v1* event);
plainroot_ui_result_v1 date_time_picker_ensure_accessible_name_internal(
    plainroot_ui_widget* widget);
bool tabs_header_contains_internal(const plainroot_ui_widget* tabs,
                                   float x, float y);
void tabs_select_pointer_internal(plainroot_ui_widget* tabs, float x);
void view_switch_set_active_internal(plainroot_ui_widget* switcher,
                                     uint32_t index, bool notify = true);
float scroll_area_thumb_top_internal(const plainroot_ui_widget* widget);
float scroll_area_thumb_height_internal(const plainroot_ui_widget* widget);
float scroll_area_thumb_left_internal(const plainroot_ui_widget* widget);
float scroll_area_thumb_width_internal(const plainroot_ui_widget* widget);
bool scroll_area_viewport_contains_internal(const plainroot_ui_widget* widget,
                                           float x, float y);
float text_area_thumb_top_internal(const plainroot_ui_widget* widget);
float text_area_thumb_height_internal(const plainroot_ui_widget* widget);
void mark_dirty(plainroot_ui_context* context);
void cancel_middle_internal(plainroot_ui_context* context);
void bind_accessibility_domain();
bool accessible_focusable(const plainroot_ui_widget *widget);
void queue_accessibility_change_internal(
    plainroot_ui_context* context, uint64_t node_id, uint32_t changes) noexcept;
void notify_value_changed_internal(plainroot_ui_widget* widget);
plainroot_ui_result_v1 dismiss_modal(plainroot_ui_context* context,
                                   uint32_t reason);
plainroot_ui_result_v1 finish_modal_dismiss(plainroot_ui_context* context,
                                            uint32_t reason);
plainroot_ui_result_v1 start_modal_sheet_transition(
    plainroot_ui_context* context, bool entering, uint32_t dismiss_reason);

}  // namespace plainroot::ui::widgets
