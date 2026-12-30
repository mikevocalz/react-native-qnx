#include "Swapchain.h"
#include <algorithm>
#include <stdexcept>
#include "Check.h"
#include "Damage.h"

namespace screenvk {
Swapchain::Swapchain(GpuSession &session) : s(session) { rebuild(); }

Swapchain::~Swapchain() {
  vkDeviceWaitIdle(s.device);
  drop();
}

void Swapchain::drop() {
  for (auto &f : frames) {
    vkDestroyFramebuffer(s.device, f.target, nullptr);
    vkDestroyImageView(s.device, f.view, nullptr);
    vkDestroySemaphore(s.device, f.ready, nullptr);
  }
  frames.clear();
  vkDestroyRenderPass(s.device, pass, nullptr);
  vkDestroySwapchainKHR(s.device, chain, nullptr);
  pass = {};
  chain = {};
}

void Swapchain::rebuild() {
  VK(vkDeviceWaitIdle(s.device));
  drop();
  VkSurfaceCapabilitiesKHR caps{};
  VK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(s.gpu, s.surface, &caps));
  uint32_t n = 0;
  VK(vkGetPhysicalDeviceSurfaceFormatsKHR(s.gpu, s.surface, &n, nullptr));
  if (!n || !(caps.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT))
    throw std::runtime_error("No Screen color attachment");
  std::vector<VkSurfaceFormatKHR> formats(n);
  VK(vkGetPhysicalDeviceSurfaceFormatsKHR(s.gpu, s.surface, &n, formats.data()));
  auto format = formats.front();
  if (format.format == VK_FORMAT_UNDEFINED) format.format = VK_FORMAT_B8G8R8A8_UNORM;
  size = caps.currentExtent;
  if (size.width == UINT32_MAX) {
    int pixels[2]{};
    screenCheck(screen_get_window_property_iv(s.window, SCREEN_PROPERTY_SIZE, pixels), "size");
    if (pixels[0] <= 0 || pixels[1] <= 0) throw std::runtime_error("Window suspended");
    size.width = std::clamp(uint32_t(pixels[0]), caps.minImageExtent.width, caps.maxImageExtent.width);
    size.height = std::clamp(uint32_t(pixels[1]), caps.minImageExtent.height, caps.maxImageExtent.height);
  }
  if (!size.width || !size.height) throw std::runtime_error("Zero extent");
  VkSwapchainCreateInfoKHR ci{};
  ci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
  ci.surface = s.surface;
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
  VK(vkCreateSwapchainKHR(s.device, &ci, nullptr, &chain));
  VK(vkGetSwapchainImagesKHR(s.device, chain, &n, nullptr));
  std::vector<VkImage> images(n);
  VK(vkGetSwapchainImagesKHR(s.device, chain, &n, images.data()));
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
  VK(vkCreateRenderPass(s.device, &pi, nullptr, &pass));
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
    VK(vkCreateImageView(s.device, &vi, nullptr, &f.view));
    VkFramebufferCreateInfo bi{};
    bi.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    bi.renderPass = pass;
    bi.attachmentCount = bi.layers = 1;
    bi.pAttachments = &f.view;
    bi.width = size.width;
    bi.height = size.height;
    VK(vkCreateFramebuffer(s.device, &bi, nullptr, &f.target));
    VkSemaphoreCreateInfo sem{};
    sem.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VK(vkCreateSemaphore(s.device, &sem, nullptr, &f.ready));
  }
}

bool Swapchain::draw(uint32_t tick) {
  constexpr uint64_t timeout = 3000000000ULL;
  VK(vkWaitForFences(s.device, 1, &s.fence, VK_TRUE, timeout));
  uint32_t index{};
  auto result = vkAcquireNextImageKHR(s.device, chain, timeout, s.acquired, VK_NULL_HANDLE, &index);
  if (result == VK_ERROR_OUT_OF_DATE_KHR) {
    rebuild();
    return false;
  }
  bool resize = result == VK_SUBOPTIMAL_KHR;
  if (!resize) VK(result);
  auto &f = frames.at(index);
  const auto damage = movement(size, f.previous, tick);
  VK(vkResetCommandBuffer(s.cmd, 0));
  VkCommandBufferBeginInfo begin{};
  begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  VK(vkBeginCommandBuffer(s.cmd, &begin));
  VkImageMemoryBarrier barrier{};
  barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
  barrier.oldLayout = f.previous < 0 ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
  barrier.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  barrier.srcQueueFamilyIndex = barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  barrier.image = f.image;
  barrier.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
  barrier.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
  VkPipelineStageFlags stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  vkCmdPipelineBarrier(s.cmd, stage, stage, 0, 0, nullptr, 0, nullptr, 1, &barrier);
  VkRenderPassBeginInfo rp{};
  rp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
  rp.renderPass = pass;
  rp.framebuffer = f.target;
  rp.renderArea = damage.dirty;
  vkCmdBeginRenderPass(s.cmd, &rp, VK_SUBPASS_CONTENTS_INLINE);
  VkClearAttachment paint{};
  paint.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
  paint.clearValue.color = {{0.015f, 0.03f, 0.10f, 1.f}};
  VkClearRect rect{damage.dirty, 0, 1};
  vkCmdClearAttachments(s.cmd, 1, &paint, 1, &rect);
  rect.rect = damage.tile;
  paint.clearValue.color = {{0.12f, 0.92f, 0.80f, 1.f}};
  vkCmdClearAttachments(s.cmd, 1, &paint, 1, &rect);
  vkCmdEndRenderPass(s.cmd);
  VK(vkEndCommandBuffer(s.cmd));
  VkSubmitInfo submit{};
  submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
  submit.waitSemaphoreCount = submit.signalSemaphoreCount = submit.commandBufferCount = 1;
  submit.pWaitSemaphores = &s.acquired;
  submit.pWaitDstStageMask = &stage;
  submit.pCommandBuffers = &s.cmd;
  submit.pSignalSemaphores = &f.ready;
  VK(vkResetFences(s.device, 1, &s.fence));
  VK(vkQueueSubmit(s.queue, 1, &submit, s.fence));
  VkPresentInfoKHR show{};
  show.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
  show.waitSemaphoreCount = show.swapchainCount = 1;
  show.pWaitSemaphores = &f.ready;
  show.pSwapchains = &chain;
  show.pImageIndices = &index;
  result = vkQueuePresentKHR(s.queue, &show);
  f.previous = damage.tile.offset.x;
  if (result != VK_SUCCESS && result != VK_ERROR_OUT_OF_DATE_KHR && result != VK_SUBOPTIMAL_KHR)
    VK(result);
  if (resize || result != VK_SUCCESS) rebuild();
  return result != VK_ERROR_OUT_OF_DATE_KHR;
}
} // namespace screenvk
