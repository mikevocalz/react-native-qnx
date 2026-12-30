#pragma once
// Swapchain, render pass and per-image state for one GpuSession.

#include <vector>
#include "GpuSession.h"

namespace screenvk {
class Swapchain {
public:
  // `session` must stay open and outlive this object.
  explicit Swapchain(GpuSession &session);
  ~Swapchain();
  Swapchain(const Swapchain &) = delete;
  Swapchain &operator=(const Swapchain &) = delete;
  Swapchain(Swapchain &&) = delete;
  Swapchain &operator=(Swapchain &&) = delete;

  // Discards every image history and builds a new swapchain at the current extent.
  void rebuild();

  // Draws and presents one frame. Returns false when the swapchain was out of
  // date and has been rebuilt without presenting.
  bool draw(uint32_t tick);

private:
  struct Frame {
    VkImage image{};
    VkImageView view{};
    VkFramebuffer target{};
    VkSemaphore ready{};
    int previous = -1;
  };

  void drop();

  GpuSession &s;
  VkSwapchainKHR chain{};
  VkRenderPass pass{};
  VkExtent2D size{};
  std::vector<Frame> frames;
};
} // namespace screenvk
