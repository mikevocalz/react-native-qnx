#pragma once
// Single entry for the Vulkan headers. The Screen platform macro has to be
// defined before the first include of vulkan.h in every translation unit.

#ifndef VK_USE_PLATFORM_SCREEN_QNX
#define VK_USE_PLATFORM_SCREEN_QNX
#endif
#include <vulkan/vulkan.h>
