#pragma once

#include <lattice/ui/widgets.h>
#include <lattice/wayland/wayland.h>

#include <cstdint>
#include <functional>
#include <string>
#include <utility>

namespace showcase {

class WaylandWindow final {
 public:
  WaylandWindow() = default;
  ~WaylandWindow();
  WaylandWindow(const WaylandWindow&) = delete;
  WaylandWindow& operator=(const WaylandWindow&) = delete;

  bool open(const char* title, std::string* error);
  void close();
  bool dispatch(int timeout_milliseconds, std::string* error);
  bool request_frame();
  bool take_resize() noexcept;
  bool frame_pending() const noexcept { return frame_pending_; }

  void* display() const noexcept;
  void* surface() const noexcept;
  uint32_t width() const noexcept { return width_; }
  uint32_t height() const noexcept { return height_; }
  uint32_t pixel_width() const noexcept;
  uint32_t pixel_height() const noexcept;
  float scale() const noexcept { return scale_; }
  uint64_t generation() const noexcept { return generation_; }
  bool should_close() const noexcept { return closed_; }
  bool needs_redraw() const noexcept { return redraw_requested_; }
  void clear_redraw() noexcept { redraw_requested_ = false; }
  void set_event_handler(
      std::function<void(const lattice_ui_event_v1&)> handler) {
    event_handler_ = std::move(handler);
  }

 private:
  void process_event(const lattice_wayland_event_v1& event);
  void send_ui_event(uint32_t type, uint32_t key = 0,
                     uint32_t modifiers = 0, float x = 0.0F,
                     float y = 0.0F);

  lattice_wayland_display* display_ = nullptr;
  lattice_wayland_window* window_ = nullptr;
  uint64_t window_id_ = 0;
  uint32_t width_ = 1024;
  uint32_t height_ = 720;
  uint64_t generation_ = 0;
  float scale_ = 1.0F;
  float pointer_x_ = 0.0F;
  float pointer_y_ = 0.0F;
  bool resized_ = true;
  bool closed_ = false;
  bool frame_pending_ = false;
  bool redraw_requested_ = true;
  std::function<void(const lattice_ui_event_v1&)> event_handler_;
};

}  // namespace showcase
