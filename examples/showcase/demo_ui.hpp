#pragma once

#include <lattice/ui/widgets.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace showcase {

class DemoUi final {
 public:
  DemoUi() = default;
  ~DemoUi();
  DemoUi(const DemoUi&) = delete;
  DemoUi& operator=(const DemoUi&) = delete;

  bool initialize(const std::string& font_path, std::string* error);
  bool set_size(uint32_t width, uint32_t height, std::string* error);
  bool handle_event(const lattice_ui_event_v1& event, std::string* error);
  lattice_render_command_list_v2* commands() const noexcept { return commands_; }

 private:
  enum class Action { none, open_dialog, close_dialog, change_theme };
  struct ButtonBinding {
    DemoUi* owner;
    Action action;
  };

  static void button_activated(void* data, lattice_ui_widget* button);
  bool build_screen(std::string* error);
  bool build_dialog(std::string* error);
  bool create_button(lattice_ui_widget* parent, const char* text,
                     Action action, std::string* error);
  bool apply_action(Action action, std::string* error);

  std::vector<uint8_t> font_data_;
  std::vector<std::unique_ptr<ButtonBinding>> button_bindings_;
  lattice_ui_context* context_ = nullptr;
  lattice_ui_widget* modal_root_ = nullptr;
  lattice_render_command_list_v2* commands_ = nullptr;
  uint32_t width_ = 0;
  uint32_t height_ = 0;
  lattice_ui_theme_preset_v1 theme_preset_ = LATTICE_UI_THEME_DARK;
  Action pending_action_ = Action::none;
};

}  // namespace showcase
