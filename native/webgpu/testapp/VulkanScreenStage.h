// The Vulkan-to-QNX-Screen stage of the test app.
#pragma once

#include <memory>
#include <string>

#include "Check.h"
#include "GpuContext.h"
#include "ScreenWindow.h"

namespace rnqnx::webgpu {

// Creates the Screen window the Vulkan adapter must be chosen against, so it
// has to exist before GpuContext::create. Reports its own stage; returns null
// after recording the failure when Screen is unavailable.
std::unique_ptr<ScreenWindow> createVulkanScreenWindow(Report& report);

// Presents a triangle through Dawn's Vulkan swap chain on `window`, reads it
// back and writes vulkan-screen-triangle.bmp into `outDir`. With Graphite built
// in, also presents a Graphite frame. A positive `holdSeconds` keeps the last
// frame up for the capture harness, ending early if the window is closed.
void runVulkanScreenStage(GpuContext& gpu, ScreenWindow& window, Report& report,
                          const std::string& outDir, int holdSeconds);

}  // namespace rnqnx::webgpu
