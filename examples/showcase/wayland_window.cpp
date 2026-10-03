#include "wayland_window.hpp"

#include "showcase-xdg-shell-client-protocol.h"

#include <algorithm>
#include <cstring>
#include <linux/input-event-codes.h>
#include <string_view>
#include <utility>

#include <sys/mman.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon.h>

namespace showcase {
namespace {

void set_error(std::string* error, std::string_view message) {
  if (error != nullptr) *error = message;
}

const wl_registry_listener registry_listener = {
    WaylandWindow::registry_global, WaylandWindow::registry_remove};
const xdg_wm_base_listener wm_base_listener = {WaylandWindow::wm_ping};
const xdg_surface_listener xdg_surface_listener = {
    WaylandWindow::surface_configure};
const xdg_toplevel_listener toplevel_listener = {
    WaylandWindow::toplevel_configure,
    WaylandWindow::toplevel_close,
    WaylandWindow::toplevel_configure_bounds,
    WaylandWindow::toplevel_wm_capabilities};
const wl_seat_listener seat_listener = {
    WaylandWindow::seat_capabilities, WaylandWindow::seat_name};
const wl_pointer_listener pointer_listener = {
    WaylandWindow::pointer_enter,
    WaylandWindow::pointer_leave,
    WaylandWindow::pointer_motion,
    WaylandWindow::pointer_button,
    WaylandWindow::pointer_axis,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr,
    nullptr};
const wl_keyboard_listener keyboard_listener = {
    WaylandWindow::keyboard_keymap,
    WaylandWindow::keyboard_enter,
    WaylandWindow::keyboard_leave,
    WaylandWindow::keyboard_key,
    WaylandWindow::keyboard_modifiers,
    WaylandWindow::keyboard_repeat_info};
const wl_callback_listener frame_listener = {WaylandWindow::frame_done};

}  // namespace

WaylandWindow::~WaylandWindow() { close(); }

bool WaylandWindow::open(const char* title, std::string* error) {
  display_ = wl_display_connect(nullptr);
  if (display_ == nullptr) {
    set_error(error, "unable to connect to the Wayland display");
    return false;
  }
  registry_ = wl_display_get_registry(display_);
  if (registry_ == nullptr ||
      wl_registry_add_listener(registry_, &registry_listener, this) != 0 ||
      wl_display_roundtrip(display_) < 0) {
    set_error(error, "unable to discover Wayland globals");
    close();
    return false;
  }
  if (compositor_ == nullptr || wm_base_ == nullptr) {
    set_error(error, "the compositor lacks wl_compositor or xdg_wm_base");
    close();
    return false;
  }

  surface_ = wl_compositor_create_surface(compositor_);
  if (surface_ == nullptr) {
    set_error(error, "unable to create a Wayland surface");
    close();
    return false;
  }
  xdg_surface_ = xdg_wm_base_get_xdg_surface(wm_base_, surface_);
  if (xdg_surface_ == nullptr ||
      xdg_surface_add_listener(xdg_surface_, &xdg_surface_listener, this) != 0) {
    set_error(error, "unable to create an xdg surface");
    close();
    return false;
  }
  toplevel_ = xdg_surface_get_toplevel(xdg_surface_);
  if (toplevel_ == nullptr ||
      xdg_toplevel_add_listener(toplevel_, &toplevel_listener, this) != 0) {
    set_error(error, "unable to create an xdg toplevel");
    close();
    return false;
  }
  xdg_toplevel_set_title(toplevel_, title == nullptr ? "Lattice UI Showcase" : title);
  xdg_toplevel_set_app_id(toplevel_, "org.praxion.lattice.ui-showcase");
  xdg_toplevel_set_min_size(toplevel_, 480, 320);
  wl_surface_commit(surface_);
  while (!configured_ && !closed_) {
    if (wl_display_dispatch(display_) < 0) {
      set_error(error, "Wayland disconnected before the window was configured");
      close();
      return false;
    }
  }
  return configured_;
}

void WaylandWindow::close() {
  if (frame_callback_ != nullptr) {
    wl_callback_destroy(frame_callback_);
    frame_callback_ = nullptr;
  }
  if (pointer_ != nullptr) {
    wl_pointer_destroy(pointer_);
    pointer_ = nullptr;
  }
  if (keyboard_ != nullptr) {
    wl_keyboard_destroy(keyboard_);
    keyboard_ = nullptr;
  }
  if (seat_ != nullptr) {
    wl_seat_destroy(seat_);
    seat_ = nullptr;
  }
  if (toplevel_ != nullptr) {
    xdg_toplevel_destroy(toplevel_);
    toplevel_ = nullptr;
  }
  if (xdg_surface_ != nullptr) {
    xdg_surface_destroy(xdg_surface_);
    xdg_surface_ = nullptr;
  }
  if (surface_ != nullptr) {
    wl_surface_destroy(surface_);
    surface_ = nullptr;
  }
  if (wm_base_ != nullptr) {
    xdg_wm_base_destroy(wm_base_);
    wm_base_ = nullptr;
  }
  if (compositor_ != nullptr) {
    wl_compositor_destroy(compositor_);
    compositor_ = nullptr;
  }
  if (registry_ != nullptr) {
    wl_registry_destroy(registry_);
    registry_ = nullptr;
  }
  if (xkb_state_ != nullptr) {
    xkb_state_unref(xkb_state_);
    xkb_state_ = nullptr;
  }
  if (xkb_keymap_ != nullptr) {
    xkb_keymap_unref(xkb_keymap_);
    xkb_keymap_ = nullptr;
  }
  if (xkb_context_ != nullptr) {
    xkb_context_unref(xkb_context_);
    xkb_context_ = nullptr;
  }
  if (display_ != nullptr) {
    wl_display_disconnect(display_);
    display_ = nullptr;
  }
}

bool WaylandWindow::request_frame() {
  if (surface_ == nullptr || frame_callback_ != nullptr) return false;
  frame_ready_ = false;
  frame_callback_ = wl_surface_frame(surface_);
  return frame_callback_ != nullptr &&
         wl_callback_add_listener(frame_callback_, &frame_listener, this) == 0;
}

bool WaylandWindow::wait_for_frame(std::string* error) {
  while (!frame_ready_ && !closed_) {
    if (wl_display_dispatch(display_) < 0) {
      set_error(error, "Wayland event dispatch failed while waiting for a frame");
      return false;
    }
  }
  return !closed_;
}

bool WaylandWindow::take_resize() noexcept {
  const bool result = resized_;
  resized_ = false;
  return result;
}

void WaylandWindow::registry_global(void* data, wl_registry* registry,
                                   uint32_t name, const char* interface,
                                   uint32_t version) {
  auto& self = *static_cast<WaylandWindow*>(data);
  if (std::strcmp(interface, wl_compositor_interface.name) == 0) {
    self.compositor_ = static_cast<wl_compositor*>(wl_registry_bind(
        registry, name, &wl_compositor_interface, std::min(version, 4U)));
  } else if (std::strcmp(interface, xdg_wm_base_interface.name) == 0) {
    self.wm_base_ = static_cast<xdg_wm_base*>(wl_registry_bind(
        registry, name, &xdg_wm_base_interface, 1));
    if (self.wm_base_ != nullptr)
      xdg_wm_base_add_listener(self.wm_base_, &wm_base_listener, &self);
  } else if (std::strcmp(interface, wl_seat_interface.name) == 0) {
    self.seat_ = static_cast<wl_seat*>(wl_registry_bind(
        registry, name, &wl_seat_interface, std::min(version, 7U)));
    if (self.seat_ != nullptr)
      wl_seat_add_listener(self.seat_, &seat_listener, &self);
  }
}

void WaylandWindow::registry_remove(void*, wl_registry*, uint32_t) {}

void WaylandWindow::wm_ping(void*, xdg_wm_base* wm_base, uint32_t serial) {
  xdg_wm_base_pong(wm_base, serial);
}

void WaylandWindow::surface_configure(void* data, xdg_surface* surface,
                                      uint32_t serial) {
  auto& self = *static_cast<WaylandWindow*>(data);
  xdg_surface_ack_configure(surface, serial);
  self.configured_ = true;
}

void WaylandWindow::toplevel_configure(void* data, xdg_toplevel*, int32_t width,
                                       int32_t height, wl_array*) {
  auto& self = *static_cast<WaylandWindow*>(data);
  if (width <= 0 || height <= 0) return;
  const auto next_width = static_cast<uint32_t>(width);
  const auto next_height = static_cast<uint32_t>(height);
  if (self.width_ == next_width && self.height_ == next_height) return;
  self.width_ = next_width;
  self.height_ = next_height;
  ++self.generation_;
  self.resized_ = true;
}

void WaylandWindow::toplevel_close(void* data, xdg_toplevel*) {
  static_cast<WaylandWindow*>(data)->closed_ = true;
}

void WaylandWindow::toplevel_configure_bounds(void*, xdg_toplevel*, int32_t,
                                               int32_t) {}
void WaylandWindow::toplevel_wm_capabilities(void*, xdg_toplevel*, wl_array*) {}

void WaylandWindow::seat_capabilities(void* data, wl_seat*, uint32_t caps) {
  static_cast<WaylandWindow*>(data)->update_seat(caps);
}

void WaylandWindow::seat_name(void*, wl_seat*, const char*) {}

void WaylandWindow::update_seat(uint32_t capabilities) {
  if ((capabilities & WL_SEAT_CAPABILITY_POINTER) != 0 && pointer_ == nullptr) {
    pointer_ = wl_seat_get_pointer(seat_);
    if (pointer_ != nullptr)
      wl_pointer_add_listener(pointer_, &pointer_listener, this);
  } else if ((capabilities & WL_SEAT_CAPABILITY_POINTER) == 0 &&
             pointer_ != nullptr) {
    wl_pointer_destroy(pointer_);
    pointer_ = nullptr;
  }
  if ((capabilities & WL_SEAT_CAPABILITY_KEYBOARD) != 0 && keyboard_ == nullptr) {
    keyboard_ = wl_seat_get_keyboard(seat_);
    if (keyboard_ != nullptr)
      wl_keyboard_add_listener(keyboard_, &keyboard_listener, this);
  } else if ((capabilities & WL_SEAT_CAPABILITY_KEYBOARD) == 0 &&
             keyboard_ != nullptr) {
    wl_keyboard_destroy(keyboard_);
    keyboard_ = nullptr;
  }
}

void WaylandWindow::pointer_enter(void* data, wl_pointer*, uint32_t, wl_surface*,
                                  wl_fixed_t x, wl_fixed_t y) {
  auto& self = *static_cast<WaylandWindow*>(data);
  self.pointer_x_ = static_cast<float>(wl_fixed_to_double(x));
  self.pointer_y_ = static_cast<float>(wl_fixed_to_double(y));
}

void WaylandWindow::pointer_leave(void* data, wl_pointer*, uint32_t,
                                  wl_surface*) {
  auto& self = *static_cast<WaylandWindow*>(data);
  self.send_event(LATTICE_UI_EVENT_POINTER_UP, 0, 0, -1.0F, -1.0F);
}

void WaylandWindow::pointer_motion(void* data, wl_pointer*, uint32_t,
                                   wl_fixed_t x, wl_fixed_t y) {
  auto& self = *static_cast<WaylandWindow*>(data);
  self.pointer_x_ = static_cast<float>(wl_fixed_to_double(x));
  self.pointer_y_ = static_cast<float>(wl_fixed_to_double(y));
}

void WaylandWindow::pointer_button(void* data, wl_pointer*, uint32_t, uint32_t,
                                   uint32_t button, uint32_t state) {
  auto& self = *static_cast<WaylandWindow*>(data);
  if (button != BTN_LEFT) return;
  self.send_event(state == WL_POINTER_BUTTON_STATE_PRESSED
                      ? LATTICE_UI_EVENT_POINTER_DOWN
                      : LATTICE_UI_EVENT_POINTER_UP,
                  0, 0, self.pointer_x_, self.pointer_y_);
}

void WaylandWindow::pointer_axis(void*, wl_pointer*, uint32_t, uint32_t,
                                 wl_fixed_t) {}

void WaylandWindow::keyboard_keymap(void* data, wl_keyboard*, uint32_t format,
                                    int32_t fd, uint32_t size) {
  auto& self = *static_cast<WaylandWindow*>(data);
  if (format != WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 || size == 0) {
    ::close(fd);
    return;
  }
  void* mapping = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
  ::close(fd);
  if (mapping == MAP_FAILED) return;
  if (self.xkb_context_ == nullptr)
    self.xkb_context_ = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
  if (self.xkb_context_ == nullptr) {
    munmap(mapping, size);
    return;
  }
  const std::string keymap_text(static_cast<const char*>(mapping), size);
  auto* keymap = xkb_keymap_new_from_string(
      self.xkb_context_, keymap_text.c_str(), XKB_KEYMAP_FORMAT_TEXT_V1,
      XKB_KEYMAP_COMPILE_NO_FLAGS);
  munmap(mapping, size);
  if (keymap == nullptr) return;
  auto* state = xkb_state_new(keymap);
  if (state == nullptr) {
    xkb_keymap_unref(keymap);
    return;
  }
  if (self.xkb_state_ != nullptr) xkb_state_unref(self.xkb_state_);
  if (self.xkb_keymap_ != nullptr) xkb_keymap_unref(self.xkb_keymap_);
  self.xkb_keymap_ = keymap;
  self.xkb_state_ = state;
  self.shift_modifier_ = xkb_keymap_mod_get_index(keymap, XKB_MOD_NAME_SHIFT);
}

void WaylandWindow::keyboard_enter(void*, wl_keyboard*, uint32_t, wl_surface*,
                                   wl_array*) {}

void WaylandWindow::keyboard_leave(void* data, wl_keyboard*, uint32_t,
                                   wl_surface*) {
  static_cast<WaylandWindow*>(data)->send_event(LATTICE_UI_EVENT_FOCUS_LOST);
}

void WaylandWindow::keyboard_key(void* data, wl_keyboard*, uint32_t, uint32_t,
                                 uint32_t key, uint32_t state) {
  if (state != WL_KEYBOARD_KEY_STATE_PRESSED) return;
  auto& self = *static_cast<WaylandWindow*>(data);
  uint32_t ui_key = 0;
  switch (key) {
    case KEY_TAB: ui_key = LATTICE_UI_KEY_TAB; break;
    case KEY_ENTER:
    case KEY_KPENTER: ui_key = LATTICE_UI_KEY_ENTER; break;
    case KEY_SPACE: ui_key = LATTICE_UI_KEY_SPACE; break;
    default: return;
  }
  uint32_t modifiers = 0;
  if (self.xkb_state_ != nullptr && self.shift_modifier_ != UINT32_MAX &&
      xkb_state_mod_index_is_active(self.xkb_state_, self.shift_modifier_,
                                    XKB_STATE_MODS_EFFECTIVE) > 0)
    modifiers |= LATTICE_UI_MODIFIER_SHIFT;
  self.send_event(LATTICE_UI_EVENT_KEY_DOWN, ui_key, modifiers);
}

void WaylandWindow::keyboard_modifiers(void* data, wl_keyboard*, uint32_t,
                                      uint32_t depressed, uint32_t latched,
                                      uint32_t locked, uint32_t group) {
  auto& self = *static_cast<WaylandWindow*>(data);
  if (self.xkb_state_ != nullptr)
    xkb_state_update_mask(self.xkb_state_, depressed, latched, locked, 0, 0,
                          group);
}

void WaylandWindow::keyboard_repeat_info(void*, wl_keyboard*, int32_t,
                                         int32_t) {}

void WaylandWindow::frame_done(void* data, wl_callback* callback, uint32_t) {
  auto& self = *static_cast<WaylandWindow*>(data);
  if (self.frame_callback_ == callback) self.frame_callback_ = nullptr;
  wl_callback_destroy(callback);
  self.frame_ready_ = true;
}

void WaylandWindow::send_event(uint32_t type, uint32_t key, uint32_t modifiers,
                               float x, float y) {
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
