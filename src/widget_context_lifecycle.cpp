#include "widgets_internal.hpp"
#include "widget_text_area_visual_paragraph_worker.hpp"

plainroot_ui_context::~plainroot_ui_context() {
  visual_paragraph_worker.reset();
  widgets.clear();
  for (auto* faces : rich_text_faces) plainroot_render_text_context_destroy(faces);
  plainroot_render_text_context_destroy(icon_context);
  plainroot_render_text_context_destroy(text_context);
}
