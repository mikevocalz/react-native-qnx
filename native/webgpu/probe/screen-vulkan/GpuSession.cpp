#include "GpuSession.h"
#include <cstdio>
#include <stdexcept>
#include <vector>
#include "../../../../vnext/probes/gpu/Verdict.h"
#include "Check.h"

namespace screenvk {
GpuSession::~GpuSession() {
  if (device) {
    vkDeviceWaitIdle(device);
    vkDestroyFence(device, fence, nullptr);
    vkDestroySemaphore(device, acquired, nullptr);
    vkDestroyCommandPool(device, pool, nullptr);
    vkDestroyDevice(device, nullptr);
  }
  if (surface) vkDestroySurfaceKHR(instance, surface, nullptr);
  if (instance) vkDestroyInstance(instance, nullptr);
  if (window) screen_destroy_window(window);
  if (context) screen_destroy_context(context);
}

void GpuSession::open() {
  createInstanceAndSurface();
  selectDevice();
  createFrameObjects();
}

void GpuSession::createInstanceAndSurface() {
  const char *extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_QNX_SCREEN_SURFACE_EXTENSION_NAME};
  auto enumerate = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
      vkGetInstanceProcAddr(VK_NULL_HANDLE, "vkEnumerateInstanceVersion"));
  uint32_t version = VK_API_VERSION_1_0;
  if (enumerate) VK(enumerate(&version));
  std::fprintf(stderr, "Vulkan loader %u.%u.%u\n", VK_VERSION_MAJOR(version),
               VK_VERSION_MINOR(version), VK_VERSION_PATCH(version));
  if (!rnqnx::gpu::supportsTarget(static_cast<int>(VK_VERSION_MAJOR(version)),
                                  static_cast<int>(VK_VERSION_MINOR(version))))
    throw std::runtime_error("Vulkan 1.4 loader required");
  VkApplicationInfo app{};
  app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
  app.apiVersion = VK_MAKE_API_VERSION(0, 1, rnqnx::gpu::targetMinor, 0);
  VkInstanceCreateInfo info{};
  info.pApplicationInfo = &app;
  info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
  info.enabledExtensionCount = 2;
  info.ppEnabledExtensionNames = extensions;
  VK(vkCreateInstance(&info, nullptr, &instance));
  auto create = reinterpret_cast<PFN_vkCreateScreenSurfaceQNX>(
      vkGetInstanceProcAddr(instance, "vkCreateScreenSurfaceQNX"));
  if (!create) throw std::runtime_error("No QNX Screen surface entry point");
  screenCheck(screen_create_context(&context, SCREEN_APPLICATION_CONTEXT), "context");
  screenCheck(screen_create_window(&window, context), "window");
  VkScreenSurfaceCreateInfoQNX si{};
  si.sType = VK_STRUCTURE_TYPE_SCREEN_SURFACE_CREATE_INFO_QNX;
  si.context = context;
  si.window = window;
  VK(create(instance, &si, nullptr, &surface));
}

void GpuSession::selectDevice() {
  uint32_t count = 0;
  VK(vkEnumeratePhysicalDevices(instance, &count, nullptr));
  if (!count) throw std::runtime_error("No Vulkan physical devices");
  std::vector<VkPhysicalDevice> devices(count);
  VK(vkEnumeratePhysicalDevices(instance, &count, devices.data()));
  for (auto candidate : devices) {
    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(candidate, &props);
    std::fprintf(stderr, "%s Vulkan %u.%u\n", props.deviceName,
                 VK_VERSION_MAJOR(props.apiVersion), VK_VERSION_MINOR(props.apiVersion));
    if (rnqnx::gpu::classify(true, true, props.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU,
                             VK_VERSION_MAJOR(props.apiVersion), VK_VERSION_MINOR(props.apiVersion))
        != rnqnx::gpu::Verdict::Ready) continue;
    uint32_t n = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(candidate, &n, nullptr);
    std::vector<VkQueueFamilyProperties> queues(n);
    vkGetPhysicalDeviceQueueFamilyProperties(candidate, &n, queues.data());
    for (uint32_t i = 0; i < n; ++i) {
      VkBool32 present = VK_FALSE;
      VK(vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, surface, &present));
      if (!present || !(queues[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) continue;
      float priority = 1;
      VkDeviceQueueCreateInfo qi{};
      qi.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
      qi.queueFamilyIndex = i;
      qi.queueCount = 1;
      qi.pQueuePriorities = &priority;
      const char *ext = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
      VkDeviceCreateInfo di{};
      di.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
      di.queueCreateInfoCount = 1;
      di.pQueueCreateInfos = &qi;
      di.enabledExtensionCount = 1;
      di.ppEnabledExtensionNames = &ext;
      VkDevice selected{};
      auto result = vkCreateDevice(candidate, &di, nullptr, &selected);
      if (result == VK_ERROR_EXTENSION_NOT_PRESENT) continue;
      VK(result);
      device = selected;
      gpu = candidate;
      family = i;
      break;
    }
    if (device) break;
  }
  if (!device) throw std::runtime_error("No Vulkan 1.4 non-CPU graphics + Screen presentation queue with swapchain");
  vkGetDeviceQueue(device, family, 0, &queue);
}

void GpuSession::createFrameObjects() {
  VkCommandPoolCreateInfo ci{};
  ci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
  ci.queueFamilyIndex = family;
  ci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
  VK(vkCreateCommandPool(device, &ci, nullptr, &pool));
  VkCommandBufferAllocateInfo ai{};
  ai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
  ai.commandPool = pool;
  ai.commandBufferCount = 1;
  VK(vkAllocateCommandBuffers(device, &ai, &cmd));
  VkFenceCreateInfo fi{};
  fi.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
  fi.flags = VK_FENCE_CREATE_SIGNALED_BIT;
  VK(vkCreateFence(device, &fi, nullptr, &fence));
  VkSemaphoreCreateInfo sem{};
  sem.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
  VK(vkCreateSemaphore(device, &sem, nullptr, &acquired));
}
} // namespace screenvk
