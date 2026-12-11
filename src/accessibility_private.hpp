#pragma once
#include <plainroot/ui/accessibility.h>
#include <vector>

namespace plainroot::ui::widgets {
struct AccessibleGeometry {
  plainroot_ui_rect_v1 bounds{};
  bool showing = false;
  plainroot_ui_rect_v1 visible{};
};
AccessibleGeometry accessible_widget_geometry(const plainroot_ui_widget *widget);
AccessibleGeometry accessible_geometry(const plainroot_ui_widget *widget,
                                       plainroot_ui_rect_v1 bounds,
                                       const plainroot_ui_rect_v1 *local_clip = nullptr);
std::vector<plainroot_ui_accessible_text_span_v1>
rich_text_accessible_spans_internal(const plainroot_ui_widget *widget);
std::vector<plainroot_ui_accessible_text_span_v1>
editable_text_accessible_spans_internal(const plainroot_ui_widget* widget);
void accessible_part_geometry(const plainroot_ui_widget *widget, plainroot_ui_accessible_part_v1 &part);
plainroot_ui_result_v1 visit_accessible_dates(const plainroot_ui_widget *widget,
    plainroot_ui_accessible_part_fn visit, void *data);
plainroot_ui_result_v1 activate_accessible_date(plainroot_ui_widget *widget, uint64_t key);
plainroot_ui_result_v1 set_accessible_time(plainroot_ui_widget *widget, double value);
}
