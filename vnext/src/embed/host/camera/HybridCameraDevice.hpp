// SPDX-License-Identifier: MIT
#pragma once

#include <MarathonCamera/HybridCameraDeviceSpec.hpp>

#include <string>

namespace margelo::nitro::camera {

/// One way the host's camera can face. The R1 has one sensor on a motor, so
/// its front and back devices are the same camera turned around.
class HybridCameraDevice final : public HybridCameraDeviceSpec {
 public:
  /// `front` selects the side facing the user.
  explicit HybridCameraDevice(bool front) : front_(front) {}

  std::string getId() override { return front_ ? "front" : "back"; }
  CameraPosition getPosition() override { return front_ ? CameraPosition::FRONT : CameraPosition::BACK; }
  bool isFront() const noexcept { return front_; }

 private:
  bool front_;
};

}  // namespace margelo::nitro::camera
