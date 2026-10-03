#include "demo_ui.hpp"

#include <fstream>
#include <iterator>
#include <string_view>
#include <utility>

namespace showcase {
namespace {

void set_error(std::string* error, std::string_view message) {
  if (error != nullptr) *error = message;
}

bool add_child(lattice_ui_widget* parent, lattice_ui_widget* child,
               std::string* error) {
  if (child != nullptr &&
      lattice_ui_widget_add_child_v1(parent, child) == LATTICE_UI_RESULT_OK)
    return true;
  set_error(error, "unable to add a widget to the showcase window");
  return false;
}

}  // namespace

DemoUi::~DemoUi() {
  if (commands_ != nullptr) lattice_render_command_list_v2_destroy(commands_);
  if (context_ != nullptr) lattice_ui_context_destroy(context_);
}

bool DemoUi::initialize(const std::string& font_path, std::string* error) {
  std::ifstream font(font_path, std::ios::binary);
  if (!font) {
    if (error != nullptr) *error = "unable to open the UI font: " + font_path;
    return false;
  }
  font_data_.assign(std::istreambuf_iterator<char>(font),
                    std::istreambuf_iterator<char>());
  if (font_data_.empty()) {
    set_error(error, "the UI font file is empty");
    return false;
  }

  lattice_ui_theme_v1 theme{};
  theme.struct_size = sizeof(theme);
  if (lattice_ui_theme_default_v1(theme_preset_, &theme) !=
      LATTICE_UI_RESULT_OK) {
    set_error(error, "unable to create the default UI theme");
    return false;
  }
  lattice_ui_context_options_v1 options{};
  options.struct_size = sizeof(options);
  options.theme = &theme;
  options.font_data = font_data_.data();
  options.font_data_size = font_data_.size();
  options.text_direction = LATTICE_UI_TEXT_LTR;
  options.language = "en-US";
  context_ = lattice_ui_context_create_v1(&options);
  commands_ = lattice_render_command_list_v2_create();
  if (context_ == nullptr || commands_ == nullptr) {
    set_error(error, "unable to create the UI context or command list");
    return false;
  }
  return build_screen(error);
}

bool DemoUi::set_size(uint32_t width, uint32_t height, std::string* error) {
  width_ = width;
  height_ = height;
  lattice_ui_rect_v1 bounds{};
  bounds.struct_size = sizeof(bounds);
  bounds.width = static_cast<float>(width);
  bounds.height = static_cast<float>(height);
  if (lattice_ui_context_layout_v1(context_, &bounds) != LATTICE_UI_RESULT_OK) {
    set_error(error, "unable to lay out the showcase window");
    return false;
  }
  lattice_render_command_list_v2_clear(commands_);
  if (lattice_ui_context_emit_v1(context_, commands_) != LATTICE_UI_RESULT_OK) {
    set_error(error, "unable to emit showcase render commands");
    return false;
  }
  return true;
}

bool DemoUi::handle_event(const lattice_ui_event_v1& event,
                          std::string* error) {
  const auto result = lattice_ui_context_handle_event_v1(context_, &event);
  if (result != LATTICE_UI_RESULT_OK) {
    set_error(error, "the UI rejected a Wayland input event");
    return false;
  }
  const Action action = std::exchange(pending_action_, Action::none);
  if (!apply_action(action, error)) return false;
  return width_ == 0 || height_ == 0 || set_size(width_, height_, error);
}

void DemoUi::button_activated(void* data, lattice_ui_widget*) {
  auto* binding = static_cast<ButtonBinding*>(data);
  binding->owner->pending_action_ = binding->action;
}

bool DemoUi::create_button(lattice_ui_widget* parent, const char* text,
                           Action action, std::string* error) {
  auto binding = std::make_unique<ButtonBinding>(ButtonBinding{this, action});
  const auto* label = text == nullptr ? "" : text;
  const auto length = static_cast<uint32_t>(std::string_view(label).size());
  auto* button = lattice_ui_button_create_v1(context_, label, length, 0.0F,
                                             button_activated, binding.get());
  if (button == nullptr || !add_child(parent, button, error)) return false;
  button_bindings_.push_back(std::move(binding));
  return true;
}

bool DemoUi::build_screen(std::string* error) {
  if (lattice_ui_context_clear(context_) != LATTICE_UI_RESULT_OK) {
    set_error(error, "unable to clear the previous UI screen");
    return false;
  }
  button_bindings_.clear();
  auto* root = lattice_ui_box_create_v1(
      context_, LATTICE_UI_AXIS_VERTICAL, 22.0F, 1.0F);
  if (root == nullptr) {
    set_error(error, "unable to create the showcase window layout");
    return false;
  }

  const char* heading = "Lattice UI Showcase";
  const char* description =
      "A Wayland window built from lattice-ui widgets. Use Tab and Enter to navigate.";
  auto* title = lattice_ui_label_create_v1(
      context_, heading, static_cast<uint32_t>(std::string_view(heading).size()),
      LATTICE_UI_COLOR_TEXT_PRIMARY, 0.0F);
  auto* detail = lattice_ui_label_create_v1(
      context_, description,
      static_cast<uint32_t>(std::string_view(description).size()),
      LATTICE_UI_COLOR_TEXT_SECONDARY, 0.0F);
  if (!add_child(root, title, error) || !add_child(root, detail, error))
    return false;

  if (!create_button(root, "Open dialog", Action::open_dialog, error) ||
      !create_button(root, "Change theme", Action::change_theme, error)) {
    return false;
  }
  if (lattice_ui_context_set_root_v1(context_, root) != LATTICE_UI_RESULT_OK) {
    set_error(error, "unable to set the showcase window content");
    return false;
  }
  return true;
}

bool DemoUi::build_dialog(std::string* error) {
  if (modal_root_ != nullptr) return true;
  modal_root_ = lattice_ui_box_create_v1(
      context_, LATTICE_UI_AXIS_VERTICAL, 14.0F, 0.0F);
  if (modal_root_ == nullptr) {
    set_error(error, "unable to create the showcase modal dialog");
    return false;
  }
  const char* heading = "About this demo";
  const char* description =
      "This in-window modal keeps focus here until you close it.";
  auto* title = lattice_ui_label_create_v1(
      context_, heading, static_cast<uint32_t>(std::string_view(heading).size()),
      LATTICE_UI_COLOR_TEXT_PRIMARY, 0.0F);
  auto* detail = lattice_ui_label_create_v1(
      context_, description,
      static_cast<uint32_t>(std::string_view(description).size()),
      LATTICE_UI_COLOR_TEXT_SECONDARY, 0.0F);
  if (!add_child(modal_root_, title, error) ||
      !add_child(modal_root_, detail, error) ||
      !create_button(modal_root_, "Close dialog", Action::close_dialog, error))
    return false;
  return true;
}

bool DemoUi::apply_action(Action action, std::string* error) {
  switch (action) {
    case Action::open_dialog:
      if (!build_dialog(error)) return false;
      {
        lattice_ui_modal_options_v1 options{};
        options.struct_size = sizeof(options);
        options.dismiss_on_escape = 1;
        options.dismiss_on_backdrop = 0;
        if (lattice_ui_context_show_modal_v1(context_, modal_root_, &options,
                                             nullptr, nullptr) !=
            LATTICE_UI_RESULT_OK) {
          set_error(error, "unable to show the showcase modal dialog");
          return false;
        }
      }
      return true;
    case Action::close_dialog:
      if (lattice_ui_context_dismiss_modal_v1(context_) !=
          LATTICE_UI_RESULT_OK) {
        set_error(error, "unable to close the showcase modal dialog");
        return false;
      }
      return true;
    case Action::change_theme: {
      theme_preset_ = theme_preset_ == LATTICE_UI_THEME_DARK
                          ? LATTICE_UI_THEME_LIGHT
                          : theme_preset_ == LATTICE_UI_THEME_LIGHT
                                ? LATTICE_UI_THEME_HIGH_CONTRAST
                                : LATTICE_UI_THEME_DARK;
      lattice_ui_theme_v1 theme{};
      theme.struct_size = sizeof(theme);
      if (lattice_ui_theme_default_v1(theme_preset_, &theme) !=
              LATTICE_UI_RESULT_OK ||
          lattice_ui_context_set_theme_v1(context_, &theme) !=
              LATTICE_UI_RESULT_OK) {
        set_error(error, "unable to apply the selected theme");
        return false;
      }
      return true;
    }
    case Action::none:
      return true;
  }
  return false;
}

}  // namespace showcase
