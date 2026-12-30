#pragma once
#include <vulkan/vulkan.h>
#include <algorithm>

struct Damage {
  VkRect2D dirty;
  VkRect2D tile;
};

// Each acquired image has its own history. A new swapchain starts fully dirty.
inline Damage movement(VkExtent2D size, int previous, uint32_t tick) {
  const auto side = std::min({size.width, size.height, 48u});
  const int x = int((uint64_t(tick) * 3) % (size.width - side + 1));
  const int y = int((size.height - side) / 2);
  Damage d{{{0, 0}, size}, {{x, y}, {side, side}}};
  if (previous >= 0 && uint32_t(previous) <= size.width - side) {
    const auto left = std::min(previous, x);
    d.dirty = {{left, y}, {uint32_t(std::max(previous, x) - left) + side, side}};
  }
  return d;
}
