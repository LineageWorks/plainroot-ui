#pragma once

#include <lattice/gfx/vulkan.h>

#include <string>

namespace showcase {

class WaylandWindow;

class VulkanPresenter final {
 public:
  explicit VulkanPresenter(WaylandWindow& window);
  ~VulkanPresenter();
  VulkanPresenter(const VulkanPresenter&) = delete;
  VulkanPresenter& operator=(const VulkanPresenter&) = delete;

  bool initialize(std::string* error);
  bool draw(lattice_render_command_list_v2* commands, std::string* error);

 private:
  static int target_count(void* data, size_t* count);
  static int get_target(void* data, size_t index,
                        lattice_gfx_vulkan_target_v1* target);
  static int create_surface(void* data, VkInstance instance,
                            const lattice_gfx_vulkan_target_v1* target,
                            VkSurfaceKHR* surface);

  WaylandWindow& window_;
  lattice_gfx_vulkan_renderer* renderer_ = nullptr;
  uint64_t target_generation_ = 0;
};

}  // namespace showcase
