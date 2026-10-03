#include "wayland_window.hpp"

#include <linux/input-event-codes.h>

#include <array>
#include <cmath>

namespace showcase {
namespace {

void set_error(std::string* error, const char* message) {
  if (error != nullptr)
    *error = message == nullptr ? "Wayland operation failed" : message;
}

uint32_t ui_modifiers(uint32_t modifiers) {
  uint32_t result = 0;
  if ((modifiers & LATTICE_WAYLAND_MODIFIER_SHIFT) != 0)
    result |= LATTICE_UI_MODIFIER_SHIFT;
  return result;
}

uint32_t ui_key(uint32_t code) {
  switch (code) {
    case KEY_ESC: return LATTICE_UI_KEY_ESCAPE;
    case KEY_TAB: return LATTICE_UI_KEY_TAB;
    case KEY_ENTER:
    case KEY_KPENTER: return LATTICE_UI_KEY_ENTER;
    case KEY_SPACE: return LATTICE_UI_KEY_SPACE;
    default: return 0;
  }
}

}  // namespace

WaylandWindow::~WaylandWindow() { close(); }

bool WaylandWindow::open(const char* title, std::string* error) {
  std::array<char, 512> message{};
  lattice_wayland_display_options_v1 display_options{};
  display_options.struct_size = sizeof(display_options);
  if (!lattice_wayland_display_create(&display_options, &display_,
                                      message.data(), message.size())) {
    set_error(error, message.data());
    return false;
  }

  lattice_wayland_window_options_v1 window_options{};
  window_options.struct_size = sizeof(window_options);
  window_options.title = title == nullptr ? "Lattice UI Showcase" : title;
  window_options.app_id = "org.praxion.lattice.ui-showcase";
  window_options.initial_width = width_;
  window_options.initial_height = height_;
  window_options.minimum_width = 480;
  window_options.minimum_height = 320;
  if (!lattice_wayland_window_create(display_, &window_options, &window_,
                                     message.data(), message.size())) {
    set_error(error, message.data());
    close();
    return false;
  }
  window_id_ = lattice_wayland_window_id(window_);
  while (!closed_ && generation_ == 0) {
    if (!dispatch(-1, error)) {
      close();
      return false;
    }
  }
  return !closed_;
}

void WaylandWindow::close() {
  if (window_ != nullptr) {
    lattice_wayland_window_destroy(window_);
    window_ = nullptr;
  }
  if (display_ != nullptr) {
    lattice_wayland_display_destroy(display_);
    display_ = nullptr;
  }
}

bool WaylandWindow::dispatch(int timeout_milliseconds, std::string* error) {
  if (display_ == nullptr) {
    set_error(error, "the Wayland display is not open");
    return false;
  }
  std::array<char, 512> message{};
  if (!lattice_wayland_display_dispatch(display_, timeout_milliseconds,
                                       message.data(), message.size())) {
    set_error(error, message.data());
    return false;
  }
  lattice_wayland_event_v1 event{};
  event.struct_size = sizeof(event);
  while (lattice_wayland_display_next_event(display_, &event))
    process_event(event);
  return true;
}

bool WaylandWindow::request_frame() {
  if (window_ == nullptr || frame_pending_ ||
      !lattice_wayland_window_request_frame(window_))
    return false;
  frame_pending_ = true;
  return true;
}

bool WaylandWindow::take_resize() noexcept {
  const bool result = resized_;
  resized_ = false;
  return result;
}

void* WaylandWindow::display() const noexcept {
  return lattice_wayland_display_native_handle(display_);
}

void* WaylandWindow::surface() const noexcept {
  return lattice_wayland_window_native_surface(window_);
}

uint32_t WaylandWindow::pixel_width() const noexcept {
  return static_cast<uint32_t>(std::lround(width_ * scale_));
}

uint32_t WaylandWindow::pixel_height() const noexcept {
  return static_cast<uint32_t>(std::lround(height_ * scale_));
}

void WaylandWindow::process_event(const lattice_wayland_event_v1& event) {
  if (event.window_id != 0 && event.window_id != window_id_) return;
  switch (event.type) {
    case LATTICE_WAYLAND_EVENT_WINDOW_CONFIGURED:
    case LATTICE_WAYLAND_EVENT_WINDOW_SCALE_CHANGED: {
      const auto next_width = event.width > 0
                                  ? static_cast<uint32_t>(event.width)
                                  : width_;
      const auto next_height = event.height > 0
                                   ? static_cast<uint32_t>(event.height)
                                   : height_;
      const float next_scale = event.scale > 0.0F ? event.scale : scale_;
      if (width_ != next_width || height_ != next_height ||
          std::abs(scale_ - next_scale) > 0.0001F || generation_ == 0) {
        width_ = next_width;
        height_ = next_height;
        scale_ = next_scale;
        resized_ = true;
        redraw_requested_ = true;
      }
      lattice_wayland_window_state_v1 state{};
      state.struct_size = sizeof(state);
      if (lattice_wayland_window_get_state(window_, &state))
        generation_ = state.generation;
      break;
    }
    case LATTICE_WAYLAND_EVENT_WINDOW_CLOSE_REQUESTED:
      closed_ = true;
      break;
    case LATTICE_WAYLAND_EVENT_WINDOW_FRAME_READY:
      frame_pending_ = false;
      redraw_requested_ = true;
      break;
    case LATTICE_WAYLAND_EVENT_KEY:
      if ((event.flags & LATTICE_WAYLAND_EVENT_FLAG_PRESSED) != 0) {
        const uint32_t key = ui_key(event.code);
        if (key != 0) {
          send_ui_event(LATTICE_UI_EVENT_KEY_DOWN, key,
                        ui_modifiers(event.modifiers));
          redraw_requested_ = true;
        }
      }
      break;
    case LATTICE_WAYLAND_EVENT_KEYBOARD_FOCUS_OUT:
      send_ui_event(LATTICE_UI_EVENT_FOCUS_LOST);
      redraw_requested_ = true;
      break;
    case LATTICE_WAYLAND_EVENT_POINTER_ENTER:
    case LATTICE_WAYLAND_EVENT_POINTER_MOTION:
      pointer_x_ = event.x;
      pointer_y_ = event.y;
      break;
    case LATTICE_WAYLAND_EVENT_POINTER_LEAVE:
      send_ui_event(LATTICE_UI_EVENT_POINTER_UP, 0, 0, -1.0F, -1.0F);
      redraw_requested_ = true;
      break;
    case LATTICE_WAYLAND_EVENT_POINTER_BUTTON:
      if (event.code == BTN_LEFT) {
        send_ui_event((event.flags & LATTICE_WAYLAND_EVENT_FLAG_PRESSED) != 0
                          ? LATTICE_UI_EVENT_POINTER_DOWN
                          : LATTICE_UI_EVENT_POINTER_UP,
                      0, 0, pointer_x_, pointer_y_);
        redraw_requested_ = true;
      }
      break;
    default:
      break;
  }
}

void WaylandWindow::send_ui_event(uint32_t type, uint32_t key,
                                  uint32_t modifiers, float x, float y) {
  if (!event_handler_) return;
  lattice_ui_event_v1 event{};
  event.struct_size = sizeof(event);
  event.type = type;
  event.key = key;
  event.modifiers = modifiers;
  event.x = x;
  event.y = y;
  event_handler_(event);
}

}  // namespace showcase
