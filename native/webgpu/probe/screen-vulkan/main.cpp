// Standalone QNX Screen WSI exercise. No EGL, Dawn or Qt runtime dependency.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <vector>
#include "Check.h"
#include "GpuSession.h"
#include "Swapchain.h"

namespace {
using Clock = std::chrono::steady_clock;
}

int main() try {
  screenvk::GpuSession session;
  session.open();
  screenvk::Swapchain swapchain(session);
  std::vector<double> intervals;
  intervals.reserve(300);
  auto last = Clock::now();
  unsigned retries = 0;
  for (unsigned tick = 0; tick < 331;) {
    if (!swapchain.draw(tick)) {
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
