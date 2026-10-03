#include "demo_ui.hpp"
#include "vulkan_presenter.hpp"
#include "wayland_window.hpp"

#include <cstdio>
#include <string>

int main(int argc, char** argv) {
  const std::string font_path = argc > 1
                                    ? argv[1]
                                    : "/usr/share/fonts/TTF/DejaVuSans.ttf";
  std::string error;
  showcase::WaylandWindow window;
  if (!window.open("Lattice UI Showcase", &error)) {
    std::fprintf(stderr, "lattice-ui-showcase: %s\n", error.c_str());
    return 1;
  }

  showcase::DemoUi ui;
  if (!ui.initialize(font_path, &error)) {
    std::fprintf(stderr, "lattice-ui-showcase: %s\n", error.c_str());
    return 1;
  }
  window.set_event_handler([&ui](const lattice_ui_event_v1& event) {
    std::string event_error;
    if (!ui.handle_event(event, &event_error))
      std::fprintf(stderr, "lattice-ui-showcase: %s\n", event_error.c_str());
  });

  showcase::VulkanPresenter presenter(window);
  if (!presenter.initialize(&error)) {
    std::fprintf(stderr, "lattice-ui-showcase: %s\n", error.c_str());
    return 1;
  }

  while (!window.should_close()) {
    if (window.take_resize() &&
        !ui.set_size(window.width(), window.height(), &error)) {
      std::fprintf(stderr, "lattice-ui-showcase: %s\n", error.c_str());
      return 1;
    }
    if (window.needs_redraw() && !window.frame_pending()) {
      if (!window.request_frame()) {
        std::fprintf(stderr, "lattice-ui-showcase: unable to request a frame callback\n");
        return 1;
      }
      window.clear_redraw();
      if (!presenter.draw(ui.commands(), &error)) {
        std::fprintf(stderr, "lattice-ui-showcase: %s\n", error.c_str());
        return 1;
      }
    }
    if (!window.dispatch(-1, &error) && !window.should_close()) {
      std::fprintf(stderr, "lattice-ui-showcase: %s\n", error.c_str());
      return 1;
    }
  }
  return 0;
}
