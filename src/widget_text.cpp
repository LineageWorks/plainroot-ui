#include "widgets_internal.hpp"

#include <new>

namespace lattice::ui::widgets {

lattice_ui_result_v1 make_text_layout(
    const lattice_ui_context* context, const std::string& text,
    lattice_render_text_context* text_context,
    lattice_render_text_layout** layout,
    lattice_render_text_metrics_v1* metrics) {
  if (context == nullptr || text_context == nullptr || layout == nullptr ||
      metrics == nullptr || text.size() > UINT32_MAX)
    return LATTICE_UI_RESULT_INVALID_ARGUMENT;

  lattice_render_text_layout_options_v1 options{};
  options.struct_size = sizeof(options);
  options.utf8 = text.data();
  options.utf8_length = static_cast<uint32_t>(text.size());
  options.font_size = context->theme.font_size;
  options.direction = context->text_direction == LATTICE_UI_TEXT_RTL
                          ? LATTICE_RENDER_TEXT_RTL
                          : LATTICE_RENDER_TEXT_LTR;
  options.language = context->language.empty() ? nullptr : context->language.c_str();
  lattice_render_text_layout* value =
      lattice_render_text_layout_create_v1(text_context, &options);
  if (value == nullptr) return LATTICE_UI_RESULT_INVALID_ARGUMENT;

  lattice_render_text_metrics_v1 measured{};
  measured.struct_size = sizeof(measured);
  if (!lattice_render_text_layout_metrics_v1(value, &measured)) {
    lattice_render_text_layout_destroy(value);
    return LATTICE_UI_RESULT_RENDER_ERROR;
  }
  *layout = value;
  *metrics = measured;
  return LATTICE_UI_RESULT_OK;
}

}  // namespace lattice::ui::widgets
