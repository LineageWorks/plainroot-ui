#pragma once

#include <lattice/ui/widgets.h>

#include <cstdint>
#include <functional>
#include <string>
#include <utility>

#include <wayland-client.h>

struct xdg_wm_base;
struct xdg_surface;
struct xdg_toplevel;
struct xkb_context;
struct xkb_keymap;
struct xkb_state;

namespace showcase {

class WaylandWindow final {
 public:
  WaylandWindow() = default;
  ~WaylandWindow();
  WaylandWindow(const WaylandWindow&) = delete;
  WaylandWindow& operator=(const WaylandWindow&) = delete;

  bool open(const char* title, std::string* error);
  void close();
  bool request_frame();
  bool wait_for_frame(std::string* error);

  wl_display* display() const noexcept { return display_; }
  wl_surface* surface() const noexcept { return surface_; }
  uint32_t width() const noexcept { return width_; }
  uint32_t height() const noexcept { return height_; }
  uint64_t generation() const noexcept { return generation_; }
  bool should_close() const noexcept { return closed_; }
  bool take_resize() noexcept;
  void set_event_handler(
      std::function<void(const lattice_ui_event_v1&)> handler) {
    event_handler_ = std::move(handler);
  }

  // Protocol callbacks are public so C listener tables can reference them.
  static void registry_global(void*, wl_registry*, uint32_t, const char*,
                              uint32_t);
  static void registry_remove(void*, wl_registry*, uint32_t);
  static void wm_ping(void*, xdg_wm_base*, uint32_t);
  static void surface_configure(void*, xdg_surface*, uint32_t);
  static void toplevel_configure(void*, xdg_toplevel*, int32_t, int32_t,
                                wl_array*);
  static void toplevel_close(void*, xdg_toplevel*);
  static void toplevel_configure_bounds(void*, xdg_toplevel*, int32_t, int32_t);
  static void toplevel_wm_capabilities(void*, xdg_toplevel*, wl_array*);
  static void seat_capabilities(void*, wl_seat*, uint32_t);
  static void seat_name(void*, wl_seat*, const char*);
  static void pointer_enter(void*, wl_pointer*, uint32_t, wl_surface*,
                            wl_fixed_t, wl_fixed_t);
  static void pointer_leave(void*, wl_pointer*, uint32_t, wl_surface*);
  static void pointer_motion(void*, wl_pointer*, uint32_t, wl_fixed_t,
                            wl_fixed_t);
  static void pointer_button(void*, wl_pointer*, uint32_t, uint32_t, uint32_t,
                             uint32_t);
  static void pointer_axis(void*, wl_pointer*, uint32_t, uint32_t, wl_fixed_t);
  static void keyboard_keymap(void*, wl_keyboard*, uint32_t, int32_t, uint32_t);
  static void keyboard_enter(void*, wl_keyboard*, uint32_t, wl_surface*,
                            wl_array*);
  static void keyboard_leave(void*, wl_keyboard*, uint32_t, wl_surface*);
  static void keyboard_key(void*, wl_keyboard*, uint32_t, uint32_t, uint32_t,
                          uint32_t);
  static void keyboard_modifiers(void*, wl_keyboard*, uint32_t, uint32_t,
                                uint32_t, uint32_t, uint32_t);
  static void keyboard_repeat_info(void*, wl_keyboard*, int32_t, int32_t);
  static void frame_done(void*, wl_callback*, uint32_t);

 private:
  void update_seat(uint32_t capabilities);
  void send_event(uint32_t type, uint32_t key = 0, uint32_t modifiers = 0,
                  float x = 0.0F, float y = 0.0F);

  wl_display* display_ = nullptr;
  wl_registry* registry_ = nullptr;
  wl_compositor* compositor_ = nullptr;
  wl_seat* seat_ = nullptr;
  wl_pointer* pointer_ = nullptr;
  wl_keyboard* keyboard_ = nullptr;
  wl_surface* surface_ = nullptr;
  xdg_wm_base* wm_base_ = nullptr;
  xdg_surface* xdg_surface_ = nullptr;
  xdg_toplevel* toplevel_ = nullptr;
  wl_callback* frame_callback_ = nullptr;
  ::xkb_context* xkb_context_ = nullptr;
  ::xkb_keymap* xkb_keymap_ = nullptr;
  ::xkb_state* xkb_state_ = nullptr;
  uint32_t shift_modifier_ = UINT32_MAX;
  uint32_t width_ = 1024;
  uint32_t height_ = 720;
  uint64_t generation_ = 1;
  float pointer_x_ = 0.0F;
  float pointer_y_ = 0.0F;
  bool configured_ = false;
  bool resized_ = true;
  bool closed_ = false;
  bool frame_ready_ = true;
  std::function<void(const lattice_ui_event_v1&)> event_handler_;
};

}  // namespace showcase
