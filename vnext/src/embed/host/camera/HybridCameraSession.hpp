// SPDX-License-Identifier: MIT
#pragma once

#include "CaptureLink.h"
#include "HybridCameraPhotoOutput.hpp"
#include "RootHostServices.h"

#include <MarathonCamera/HybridCameraSessionSpec.hpp>

#include <cstdint>
#include <memory>
#include <vector>

namespace margelo::nitro::camera {

/// Holds the host's camera open (camera_hold) between start() and stop(),
/// and until the app is unmounted if it never stops.
class HybridCameraSession final : public HybridCameraSessionSpec {
 public:
  explicit HybridCameraSession(std::shared_ptr<rnqnx::embedhost::RootHostServices> services);
  ~HybridCameraSession() override;

  bool getIsRunning() override;
  Promise<std::vector<std::shared_ptr<HybridCameraControllerSpec>>> configure(
      const std::vector<CameraSessionConnection>& connections) override;
  Promise<void> start() override;
  Promise<void> stop() override;
  /// Releases the camera and lets the outputs go.
  void dispose() override;

 private:
  /// Hands the camera back to the host if this session holds it.
  void release();
  /// Marks the current link unconnected, so its outputs and controller stop
  /// answering for this session.
  void disconnect();

  std::shared_ptr<rnqnx::embedhost::RootHostServices> services_;
  /// Null until configure(); replaced by each configure().
  std::shared_ptr<rnqnx::embedhost::CaptureLink> link_;
  /// True while this session holds the host's camera. Shared with the close
  /// action, which may run after the session is gone.
  std::shared_ptr<bool> held_{std::make_shared<bool>(false)};
  /// The services' close action that releases the camera at unmount.
  std::uint64_t closeAction_{0};
};

}  // namespace margelo::nitro::camera
