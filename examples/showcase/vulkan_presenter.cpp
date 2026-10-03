#include "vulkan_presenter.hpp"

#include "wayland_window.hpp"

#include <vulkan/vulkan_wayland.h>

#include <array>

namespace showcase {
namespace {

void set_error(std::string* error, const char* message) {
  if (error != nullptr) *error = message == nullptr ? "Vulkan error" : message;
}

}  // namespace

VulkanPresenter::VulkanPresenter(WaylandWindow& window) : window_(window) {}

VulkanPresenter::~VulkanPresenter() {
  if (renderer_ != nullptr) {
    lattice_gfx_vulkan_renderer_shutdown(renderer_);
    lattice_gfx_vulkan_renderer_destroy(renderer_);
  }
}

bool VulkanPresenter::initialize(std::string* error) {
  lattice_gfx_vulkan_settings_v1 settings{};
  settings.struct_size = sizeof(settings);
  settings.clear_color[0] = 0.055F;
  settings.clear_color[1] = 0.065F;
  settings.clear_color[2] = 0.085F;
  settings.clear_color[3] = 1.0F;
  const std::array<const char*, 2> extensions = {
      VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME};
  lattice_gfx_vulkan_options_v1 options{};
  options.struct_size = sizeof(options);
  options.default_settings = settings;
  options.instance_extensions = extensions.data();
  options.instance_extension_count = extensions.size();

  lattice_gfx_vulkan_surface_provider_v1 provider{};
  provider.struct_size = sizeof(provider);
  provider.user_data = this;
  provider.target_count = target_count;
  provider.get_target = get_target;
  provider.create_surface = create_surface;
  std::array<char, 512> message{};
  renderer_ = lattice_gfx_vulkan_renderer_create(
      &options, &provider, message.data(), message.size());
  if (renderer_ == nullptr) {
    set_error(error, message.data());
    return false;
  }
  if (!lattice_gfx_vulkan_renderer_initialize(renderer_, message.data(),
                                               message.size())) {
    set_error(error, message.data());
    return false;
  }
  target_generation_ = window_.generation();
  return true;
}

bool VulkanPresenter::draw(lattice_render_command_list_v2* commands,
                           std::string* error) {
  if (renderer_ == nullptr || commands == nullptr) {
    set_error(error, "the Vulkan presenter is not initialized");
    return false;
  }
  std::array<char, 512> message{};
  if (target_generation_ != window_.generation()) {
    if (!lattice_gfx_vulkan_renderer_reconcile(renderer_, message.data(),
                                               message.size())) {
      set_error(error, message.data());
      return false;
    }
    target_generation_ = window_.generation();
  }
  lattice_gfx_vulkan_frame_v2 frame{};
  frame.struct_size = sizeof(frame);
  frame.target_id = 1;
  frame.target_generation = target_generation_;
  frame.scale = window_.scale();
  frame.commands = commands;
  if (!lattice_gfx_vulkan_renderer_submit_frame_v2(
          renderer_, &frame, message.data(), message.size())) {
    set_error(error, message.data());
    return false;
  }
  if (!lattice_gfx_vulkan_renderer_render_frame(renderer_, message.data(),
                                                message.size())) {
    set_error(error, message.data());
    return false;
  }
  return true;
}

int VulkanPresenter::target_count(void*, size_t* count) {
  if (count == nullptr) return 0;
  *count = 1;
  return 1;
}

int VulkanPresenter::get_target(void* data, size_t index,
                                lattice_gfx_vulkan_target_v1* target) {
  if (data == nullptr || index != 0 || target == nullptr ||
      target->struct_size < sizeof(*target))
    return 0;
  const auto& self = *static_cast<VulkanPresenter*>(data);
  target->target_id = 1;
  target->target_name = "lattice-ui-showcase";
  target->width = self.window_.pixel_width();
  target->height = self.window_.pixel_height();
  target->generation = self.window_.generation();
  target->flags = LATTICE_GFX_VULKAN_TARGET_CONFIGURED;
  return 1;
}

int VulkanPresenter::create_surface(
    void* data, VkInstance instance,
    const lattice_gfx_vulkan_target_v1*, VkSurfaceKHR* surface) {
  if (data == nullptr || surface == nullptr) return 0;
  auto& self = *static_cast<VulkanPresenter*>(data);
  VkWaylandSurfaceCreateInfoKHR info{};
  info.sType = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR;
  info.display = static_cast<wl_display*>(self.window_.display());
  info.surface = static_cast<wl_surface*>(self.window_.surface());
  return vkCreateWaylandSurfaceKHR(instance, &info, nullptr, surface) ==
         VK_SUCCESS;
}

}  // namespace showcase
