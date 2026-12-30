#pragma once
// Error helpers shared by the Screen Vulkan probe. Both throw std::runtime_error
// after printing the failing call to stderr.

#include "Vulkan.h"

namespace screenvk {
void check(VkResult rc, const char *operation);
void screenCheck(int rc, const char *operation);
} // namespace screenvk

#define VK(call) ::screenvk::check((call), #call)
