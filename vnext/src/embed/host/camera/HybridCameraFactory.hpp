// SPDX-License-Identifier: MIT
#pragma once

#include "RootHostServices.h"

#include <MarathonCamera/HybridCameraFactorySpec.hpp>

#include <memory>

namespace margelo::nitro::camera {

/// camera.CameraFactory over the host's camera: the members of VisionCamera's
/// factory that a host taking one stored photo at a time can back.
class HybridCameraFactory final : public HybridCameraFactorySpec {
 public:
  HybridCameraFactory();

  PermissionStatus getCameraPermissionStatus() override;
  bool getSupportsMultiCamSessions() override;
  Promise<bool> requestCameraPermission() override;
  Promise<std::shared_ptr<HybridCameraSessionSpec>> createCameraSession(bool enableMultiCam) override;
  Promise<std::shared_ptr<HybridCameraDeviceFactorySpec>> createDeviceFactory() override;
  std::shared_ptr<HybridCameraPhotoOutputSpec> createPhotoOutput(const PhotoOutputOptions& options) override;

 private:
  std::shared_ptr<rnqnx::embedhost::RootHostServices> services_;
};

}  // namespace margelo::nitro::camera
