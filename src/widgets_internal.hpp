#pragma once

#include <lattice/ui/widgets.h>

#include <memory>
#include <string>
#include <vector>

struct lattice_ui_widget {
  lattice_ui_context* owner = nullptr;
  uint32_t role = LATTICE_UI_WIDGET_CONTAINER;
  uint32_t axis = LATTICE_UI_AXIS_VERTICAL;
  uint32_t color_role = LATTICE_UI_COLOR_TEXT_PRIMARY;
  float spacing = 0.0F;
  float flex_weight = 0.0F;
  lattice_ui_rect_v1 bounds{};
  lattice_ui_widget* parent = nullptr;
  std::vector<lattice_ui_widget*> children;
  std::string text;
  lattice_render_text_layout* text_layout = nullptr;
  lattice_render_text_metrics_v1 text_metrics{};
  lattice_ui_button_activated_fn callback = nullptr;
  void* callback_data = nullptr;

  ~lattice_ui_widget() {
    lattice_render_text_layout_destroy(text_layout);
  }
};

struct lattice_ui_context {
  lattice_ui_theme_v1 theme{};
  lattice_render_text_context* text_context = nullptr;
  std::string language;
  uint32_t text_direction = LATTICE_UI_TEXT_LTR;
  std::vector<std::unique_ptr<lattice_ui_widget>> widgets;
  lattice_ui_widget* root = nullptr;
  lattice_ui_widget* modal_root = nullptr;
  lattice_ui_widget* focused = nullptr;
  lattice_ui_widget* focus_before_modal = nullptr;
  lattice_ui_widget* pressed = nullptr;
  lattice_ui_rect_v1 modal_panel_bounds{};
  lattice_ui_modal_options_v1 modal_options{};
  lattice_ui_modal_dismissed_fn modal_dismissed = nullptr;
  void* modal_user_data = nullptr;
  bool laid_out = false;

  ~lattice_ui_context() {
    widgets.clear();
    lattice_render_text_context_destroy(text_context);
  }
};

namespace lattice::ui::widgets {

lattice_ui_result_v1 make_text_layout(
    const lattice_ui_context* context, const std::string& text,
    lattice_render_text_context* text_context,
    lattice_render_text_layout** layout,
    lattice_render_text_metrics_v1* metrics);

bool owns_widget(const lattice_ui_context* context,
                const lattice_ui_widget* widget);
void mark_dirty(lattice_ui_context* context);
lattice_ui_result_v1 dismiss_modal(lattice_ui_context* context,
                                   uint32_t reason);

}  // namespace lattice::ui::widgets
