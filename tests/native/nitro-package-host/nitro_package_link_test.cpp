// Links every generated VisionCamera class, registers the package and checks
// that the constructible roots are present under the keys the generated
// JavaScript looks up. Runs on the build host; for a QNX build it only has to
// link.
#include <NitroModules/HybridClassRegistry.hpp>
#include <cstdio>

namespace rnqnx::nitro::packages {
void registerVisionCamera();
}

int main() {
  rnqnx::nitro::packages::registerVisionCamera();
  int missing = 0;
  for (const char* key : {"camera.CameraFactory", "camera.NativeThreadFactory", "camera.FrameConverter",
                          "camera.CameraSession", "camera.CameraPhotoOutput"}) {
    if (!margelo::nitro::HybridClassRegistry::hasHybridClass(key)) {
      std::fprintf(stderr, "missing %s\n", key);
      ++missing;
    }
  }
  if (missing == 0) std::puts("nitro-package-link: VisionCamera registered");
  return missing == 0 ? 0 : 1;
}
