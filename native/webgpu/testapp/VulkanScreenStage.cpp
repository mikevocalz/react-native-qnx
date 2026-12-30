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
                          const std::string& outDir) {
  std::string error;
  report.begin("vulkan-screen-swapchain-present");
  SurfacePresenter presenter(gpu, window);
  Image image;
  if (!presenter.create(error) || !presenter.drawFrame(kGreen, true, image, error)) {
    report.fail(error);
  } else {
    checkFrame(report, image, kGreen8, true, "Vulkan Screen triangle");
    if (!writeBmp(outDir + "/vulkan-screen-triangle.bmp", image, error))
      report.fail(error);
  }
  presenter.dropSurface();
  expectNoUncapturedErrors(gpu, report, "while presenting to Vulkan Screen");
  report.end();
}

}  // namespace rnqnx::webgpu
