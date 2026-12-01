#include "test_support.hpp"
#include <plainroot/ui/accessibility.h>
#include <plainroot/i18n/i18n.h>
#include <cstring>

using namespace ui_test;

int main(int argc, char **argv) {
  plainroot_i18n_options_v1 options{sizeof(options), nullptr, "en"};
  if (plainroot_i18n_initialize_v1(&options, nullptr, 0)) return 1;
  Context context;
  auto *ui = context.get();
  if (!ui) return 1;
  auto *root = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  auto *password = plainroot_ui_password_field_create_v1(ui, "private", 7, nullptr, 0, 40, 0, nullptr, nullptr);
  auto *field = plainroot_ui_text_field_create_v1(ui, "aβc", 4, nullptr, 0, 40, 0, nullptr, nullptr);
  if (!add(root, password) || !add(root, field) || plainroot_ui_context_set_root_v1(ui, root) ||
      !layout(ui, 0, 0, 350, 160)) return 1;
  plainroot_ui_accessible_details_v1 details{};
  details.struct_size = sizeof(details);
  if (!require(!plainroot_ui_widget_accessible_details_v1(password, &details) && details.protected_text &&
      !details.text_length && !details.caret_byte && !details.anchor_byte && !*details.text_utf8,
      "password length, contents and selection stay private")) return 1;
  plainroot_ui_accessibility_info_v1 info{};
  info.struct_size = sizeof(info);
  if (argc == 2 && !require(!plainroot_ui_widget_accessibility_v1(password, &info) &&
          std::strcmp(info.name_utf8, argv[1]) == 0, "fallback accessible name uses the UI catalog")) return 1;
  if (!require(!plainroot_ui_widget_accessible_select_text_v1(field, 1, 3) &&
          plainroot_ui_widget_accessible_select_text_v1(field, 1, 2) == PLAINROOT_UI_RESULT_INVALID_ARGUMENT &&
          !plainroot_ui_widget_accessible_details_v1(field, &details) &&
          details.anchor_byte == 1 && details.caret_byte == 3, "selection validates UTF-8 boundaries")) return 1;
  const plainroot_ui_widget *surface = nullptr;
  if (!require(!plainroot_ui_context_accessible_surface_v1(ui,0,&surface) && surface == root,
               "the ordinary root is the first accessible surface")) return 1;
  auto *modal = plainroot_ui_box_create_v1(ui, PLAINROOT_UI_AXIS_VERTICAL, 0, 1);
  plainroot_ui_modal_options_v1 modal_options{};
  modal_options.struct_size = sizeof(modal_options);
  if (!require(!plainroot_ui_context_show_modal_v1(ui, modal, &modal_options, nullptr, nullptr) &&
      !plainroot_ui_context_accessible_surface_v1(ui,0,&surface) && surface == modal &&
      plainroot_ui_widget_accessible_select_text_v1(field,0,1) == PLAINROOT_UI_RESULT_INVALID_ARGUMENT,
      "modal replaces the accessible surface and blocks background editing")) return 1;
  return 0;
}
