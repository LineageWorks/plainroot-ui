#pragma once
#include <plainroot/ui/accessibility.h>
namespace plainroot::ui::widgets {
plainroot_ui_result_v1 visit_accessible_dates(const plainroot_ui_widget *widget,
    plainroot_ui_accessible_part_fn visit, void *data);
plainroot_ui_result_v1 activate_accessible_date(plainroot_ui_widget *widget, uint64_t key);
plainroot_ui_result_v1 set_accessible_time(plainroot_ui_widget *widget, double value);
}
