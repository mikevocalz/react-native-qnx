// Standalone QNX Screen WSI exercise. No EGL, Dawn or Qt runtime dependency.
#define VK_USE_PLATFORM_SCREEN_QNX
#include <vulkan/vulkan.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <vector>
#include "Damage.h"
#include "../../../../vnext/probes/gpu/Verdict.h"

namespace {
using Clock = std::chrono::steady_clock;
void check(VkResult rc, const char *operation) {
  if (rc != VK_SUCCESS) {
    std::fprintf(stderr, "%s: VkResult %d\n", operation, int(rc));
    throw std::runtime_error("Vulkan operation failed");
  }
}
#define VK(call) check((call), #call)
void screenCheck(int rc, const char *operation) {
  if (rc) {
    std::perror(operation);
    throw std::runtime_error("Screen operation failed");
  }
}

struct Session {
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
  VkSwapchainKHR chain{};
  VkRenderPass pass{};
  VkExtent2D size{};
  struct Frame {
    VkImage image{};
    VkImageView view{};
    VkFramebuffer target{};
    VkSemaphore ready{};
    int previous = -1;
  };
  std::vector<Frame> frames;

  void dropChain() {
    for (auto &f : frames) {
      vkDestroyFramebuffer(device, f.target, nullptr);
      vkDestroyImageView(device, f.view, nullptr);
      vkDestroySemaphore(device, f.ready, nullptr);
    }
    frames.clear();
    vkDestroyRenderPass(device, pass, nullptr);
    vkDestroySwapchainKHR(device, chain, nullptr);
    pass = {};
    chain = {};
  }

  ~Session() {
    if (device) {
      vkDeviceWaitIdle(device);
      dropChain();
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

  void open() {
    const char *extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_QNX_SCREEN_SURFACE_EXTENSION_NAME};
    auto enumerate = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
        vkGetInstanceProcAddr(VK_NULL_HANDLE, "vkEnumerateInstanceVersion"));
    uint32_t version = VK_API_VERSION_1_0;
    if (enumerate) VK(enumerate(&version));
    std::fprintf(stderr, "Vulkan loader %u.%u.%u\n", VK_VERSION_MAJOR(version),
                 VK_VERSION_MINOR(version), VK_VERSION_PATCH(version));
    if (!rnqnx::gpu::supportsTarget(VK_VERSION_MAJOR(version), VK_VERSION_MINOR(version)))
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
    rebuild();
  }

  void rebuild() {
    VK(vkDeviceWaitIdle(device));
    dropChain();
    VkSurfaceCapabilitiesKHR caps{};
    VK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(gpu, surface, &caps));
    uint32_t n = 0;
    VK(vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &n, nullptr));
    if (!n || !(caps.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT))
      throw std::runtime_error("No Screen color attachment");
    std::vector<VkSurfaceFormatKHR> formats(n);
    VK(vkGetPhysicalDeviceSurfaceFormatsKHR(gpu, surface, &n, formats.data()));
    auto format = formats.front();
    if (format.format == VK_FORMAT_UNDEFINED) format.format = VK_FORMAT_B8G8R8A8_UNORM;
    size = caps.currentExtent;
    if (size.width == UINT32_MAX) {
      int pixels[2]{};
      screenCheck(screen_get_window_property_iv(window, SCREEN_PROPERTY_SIZE, pixels), "size");
      if (pixels[0] <= 0 || pixels[1] <= 0) throw std::runtime_error("Window suspended");
      size.width = std::clamp(uint32_t(pixels[0]), caps.minImageExtent.width, caps.maxImageExtent.width);
      size.height = std::clamp(uint32_t(pixels[1]), caps.minImageExtent.height, caps.maxImageExtent.height);
    }
    if (!size.width || !size.height) throw std::runtime_error("Zero extent");
    VkSwapchainCreateInfoKHR ci{};
    ci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
    ci.surface = surface;
    ci.minImageCount = caps.minImageCount + 1;
    if (caps.maxImageCount) ci.minImageCount = std::min(ci.minImageCount, caps.maxImageCount);
    ci.imageFormat = format.format;
    ci.imageColorSpace = format.colorSpace;
    ci.imageExtent = size;
    ci.imageArrayLayers = 1;
    ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    ci.preTransform = caps.currentTransform;
    ci.compositeAlpha = VkCompositeAlphaFlagBitsKHR(caps.supportedCompositeAlpha & -caps.supportedCompositeAlpha);
    ci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
    ci.clipped = VK_FALSE;
    VK(vkCreateSwapchainKHR(device, &ci, nullptr, &chain));
    VK(vkGetSwapchainImagesKHR(device, chain, &n, nullptr));
    std::vector<VkImage> images(n);
    VK(vkGetSwapchainImagesKHR(device, chain, &n, images.data()));
    VkAttachmentDescription color{};
    color.format = format.format;
    color.samples = VK_SAMPLE_COUNT_1_BIT;
    color.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
    color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    color.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    color.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{};
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &ref;
    VkRenderPassCreateInfo pi{};
    pi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    pi.attachmentCount = pi.subpassCount = 1;
    pi.pAttachments = &color;
    pi.pSubpasses = &sub;
    VK(vkCreateRenderPass(device, &pi, nullptr, &pass));
    frames.resize(n);
    for (uint32_t i = 0; i < n; ++i) {
      auto &f = frames[i];
      VkImageViewCreateInfo vi{};
      vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
      vi.image = images[i];
      f.image = images[i];
      vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
      vi.format = format.format;
      vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
      VK(vkCreateImageView(device, &vi, nullptr, &f.view));
      VkFramebufferCreateInfo bi{};
      bi.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
      bi.renderPass = pass;
      bi.attachmentCount = bi.layers = 1;
      bi.pAttachments = &f.view;
      bi.width = size.width;
      bi.height = size.height;
      VK(vkCreateFramebuffer(device, &bi, nullptr, &f.target));
      VkSemaphoreCreateInfo sem{};
      sem.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
      VK(vkCreateSemaphore(device, &sem, nullptr, &f.ready));
    }
  }

  bool draw(uint32_t tick) {
    constexpr uint64_t timeout = 3000000000ULL;
    VK(vkWaitForFences(device, 1, &fence, VK_TRUE, timeout));
    uint32_t index{};
    auto result = vkAcquireNextImageKHR(device, chain, timeout, acquired, VK_NULL_HANDLE, &index);
    if (result == VK_ERROR_OUT_OF_DATE_KHR) {
      rebuild();
      return false;
    }
    bool resize = result == VK_SUBOPTIMAL_KHR;
    if (!resize) VK(result);
    auto &f = frames.at(index);
    const auto damage = movement(size, f.previous, tick);
    VK(vkResetCommandBuffer(cmd, 0));
    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    VK(vkBeginCommandBuffer(cmd, &begin));
    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = f.previous < 0 ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    barrier.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = f.image;
    barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    barrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    VkPipelineStageFlags stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    vkCmdPipelineBarrier(cmd, stage, stage, 0, 0, nullptr, 0, nullptr, 1, &barrier);
    VkRenderPassBeginInfo rp{};
    rp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rp.renderPass = pass;
    rp.framebuffer = f.target;
    rp.renderArea = damage.dirty;
    vkCmdBeginRenderPass(cmd, &rp, VK_SUBPASS_CONTENTS_INLINE);
    VkClearAttachment paint{};
    paint.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    paint.clearValue.color = {{0.015f, 0.03f, 0.10f, 1.f}};
    VkClearRect rect{damage.dirty, 0, 1};
    vkCmdClearAttachments(cmd, 1, &paint, 1, &rect);
    rect.rect = damage.tile;
    paint.clearValue.color = {{0.12f, 0.92f, 0.80f, 1.f}};
    vkCmdClearAttachments(cmd, 1, &paint, 1, &rect);
    vkCmdEndRenderPass(cmd);
    VK(vkEndCommandBuffer(cmd));
    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    submit.waitSemaphoreCount = submit.signalSemaphoreCount = submit.commandBufferCount = 1;
    submit.pWaitSemaphores = &acquired;
    submit.pWaitDstStageMask = &stage;
    submit.pCommandBuffers = &cmd;
    submit.pSignalSemaphores = &f.ready;
    VK(vkResetFences(device, 1, &fence));
    VK(vkQueueSubmit(queue, 1, &submit, fence));
    VkPresentInfoKHR show{};
    show.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
    show.waitSemaphoreCount = show.swapchainCount = 1;
    show.pWaitSemaphores = &f.ready;
    show.pSwapchains = &chain;
    show.pImageIndices = &index;
    result = vkQueuePresentKHR(queue, &show);
    f.previous = damage.tile.offset.x;
    if (result != VK_SUCCESS && result != VK_ERROR_OUT_OF_DATE_KHR && result != VK_SUBOPTIMAL_KHR)
      VK(result);
    if (resize || result != VK_SUCCESS) rebuild();
    return result != VK_ERROR_OUT_OF_DATE_KHR;
  }
};
} // namespace

int main() try {
  Session session;
  session.open();
  std::vector<double> intervals;
  intervals.reserve(300);
  auto last = Clock::now();
  unsigned retries = 0;
  for (unsigned tick = 0; tick < 331;) {
    if (!session.draw(tick)) {
      if (++retries > 8) throw std::runtime_error("Repeated out-of-date swapchain");
      continue;
    }
    auto now = Clock::now();
    if (tick > 30) intervals.push_back(std::chrono::duration<double, std::milli>(now-last).count());
    last = now;
    ++tick;
  }
  VK(vkDeviceWaitIdle(session.device));
  std::sort(intervals.begin(), intervals.end());
  std::printf("queue_present_return_ms samples=%zu p50=%.3f p95=%.3f max=%.3f over_16_67ms=%zu retries=%u\n",
              intervals.size(), intervals[149], intervals[284], intervals.back(),
              size_t(intervals.end() - std::upper_bound(intervals.begin(), intervals.end(), 16.67)), retries);
  return 0;
} catch (const std::exception &e) {
  std::fprintf(stderr, "Screen Vulkan: %s\n", e.what());
  return 1;
}
