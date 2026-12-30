#include "VulkanScreenStage.h"

#include "FrameChecks.h"
#include "ImageWriter.h"
#include "Log.h"
#include "Scenarios.h"
#include "SurfacePresenter.h"

namespace rnqnx::webgpu {

std::unique_ptr<ScreenWindow> createVulkanScreenWindow(Report& report) {
  report.begin("vulkan-screen-window-create");
  ScreenWindow::Options windowOptions;
  windowOptions.vulkan = true;
  windowOptions.idString = "org.rnqnx.webgpu-vulkan";
  std::string error;
  auto window = ScreenWindow::create(windowOptions, error);
  if (!window) report.fail(error);
  report.end();
  return window;
}

void runVulkanScreenStage(GpuContext& gpu, ScreenWindow& window, Report& report,
                          const std::string& outDir, int holdSeconds) {
  std::string error;
  report.begin("vulkan-screen-swapchain-present");
  SurfacePresenter presenter(gpu, window);
  Image image;
  const bool configured = presenter.create(error);
  if (!configured || !presenter.drawFrame(kGreen, true, image, error)) {
    report.fail(error);
  } else {
    checkFrame(report, image, kGreen8, true, "Vulkan Screen triangle");
    if (!writeBmp(outDir + "/vulkan-screen-triangle.bmp", image, error)) report.fail(error);
  }
  expectNoUncapturedErrors(gpu, report, "while presenting to Vulkan Screen");
  report.end();
#ifdef RNQNX_SKIA_GRAPHITE
  report.begin("graphite-dawn-vulkan-screen-present");
  if (!configured) {
    report.fail("Vulkan Screen swapchain was not configured");
  } else if (!presenter.drawGraphiteFrame(image, error) ||
             !writeBmp(outDir + "/graphite-vulkan-screen.bmp", image, error)) {
    report.fail(error);
  }
  expectNoUncapturedErrors(gpu, report, "while presenting Graphite to Vulkan Screen");
  report.end();
#endif
  // Give the on-device capture harness a window to capture the last frame. The
  // wait returns early when the window manager closes the window.
  if (configured && holdSeconds > 0) {
    logLine("WINDOW", "holding Vulkan Screen frame for %d seconds", holdSeconds);
    window.waitForClose(holdSeconds * 1000);
  }
  presenter.dropSurface();
}

}  // namespace rnqnx::webgpu
