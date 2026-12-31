// SPDX-License-Identifier: MIT
#pragma once

#include "CaptureLink.h"
#include "RootHostServices.h"

#include <MarathonCamera/HybridCameraPhotoOutputSpec.hpp>

#include <memory>

namespace margelo::nitro::camera {

/// Takes photos through the host's camera_capture(). The host stores each
/// one and reports it with RNQNX_HOST_EVENT_CAPTURED.
class HybridCameraPhotoOutput final : public HybridCameraPhotoOutputSpec {
 public:
  explicit HybridCameraPhotoOutput(std::shared_ptr<rnqnx::embedhost::RootHostServices> services);

  Promise<PhotoFile> capturePhotoToFile(const CapturePhotoSettings& settings,
                                        const CapturePhotoCallbacks& callbacks) override;

  /// Called by the session that takes this output in configure(); null when
  /// it lets the output go.
  void connect(std::shared_ptr<const rnqnx::embedhost::CaptureLink> link);

 private:
  std::shared_ptr<rnqnx::embedhost::RootHostServices> services_;
  std::shared_ptr<const rnqnx::embedhost::CaptureLink> link_;
};

}  // namespace margelo::nitro::camera
