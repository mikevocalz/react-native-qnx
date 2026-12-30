#include "FrameChecks.h"

#include <string>

namespace rnqnx::webgpu {
namespace {

bool near(Rgba8 got, Rgba8 want, int tolerance = 3) {
  auto d = [](int a, int b) { return a > b ? a - b : b - a; };
  return d(got.r, want.r) <= tolerance && d(got.g, want.g) <= tolerance &&
         d(got.b, want.b) <= tolerance && d(got.a, want.a) <= tolerance;
}

std::string describe(Rgba8 p) {
  return "(" + std::to_string(p.r) + "," + std::to_string(p.g) + "," + std::to_string(p.b) + "," +
         std::to_string(p.a) + ")";
}

}  // namespace

void checkFrame(Report& report, const Image& image, Rgba8 clear, bool triangle, const char* what) {
  const Rgba8 corner = image.at(2, 2);
  if (!near(corner, clear)) {
    report.fail(std::string(what) + ": corner " + describe(corner) + " != clear " + describe(clear));
    return;
  }
  const Rgba8 center = image.at(image.width / 2, image.height / 2);
  const Rgba8 want = triangle ? Rgba8{255, 0, 0, 255} : clear;
  if (!near(center, want)) {
    report.fail(std::string(what) + ": center " + describe(center) + " != " + describe(want));
    return;
  }
  report.note(std::string(what) + " corner=" + describe(corner) + " center=" + describe(center));
}

void expectNoUncapturedErrors(GpuContext& gpu, Report& report, const char* where) {
  const int count = gpu.takeUncapturedErrors();
  if (count != 0) report.fail(std::to_string(count) + " uncaptured errors " + where);
}

}  // namespace rnqnx::webgpu
