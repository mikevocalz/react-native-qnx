#pragma once
// Owns the Screen context and window, the Vulkan instance, the Screen surface,
// the selected device and the objects that live as long as the device.
// The swapchain lives in Swapchain.h and borrows these handles.

#include "Vulkan.h"

namespace screenvk {
class GpuSession {
public:
  GpuSession() = default;
  ~GpuSession();
  GpuSession(const GpuSession &) = delete;
  GpuSession &operator=(const GpuSession &) = delete;
  GpuSession(GpuSession &&) = delete;
  GpuSession &operator=(GpuSession &&) = delete;

  // Throws std::runtime_error when a requirement is missing. Safe to destroy
  // after a throw: every handle is released only if it was created.
  void open();

  screen_context_t context{};
  screen_window_t window{};
  VkInstance instance{};
  VkSurfaceKHR surface{};
  VkPhysicalDevice gpu{};
  VkDevice device{};
  uint32_t family{};
  VkQueue queue{};
  VkCommandPool pool{};
  VkCommandBuffer cmd{};
  VkFence fence{};
  VkSemaphore acquired{};

private:
  void createInstanceAndSurface();
  void selectDevice();
  void createFrameObjects();
};
} // namespace screenvk
