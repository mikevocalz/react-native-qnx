// SPDX-License-Identifier: MIT
#pragma once

#include "CaptureLink.h"
#include "HybridCameraDevice.hpp"

#include <MarathonCamera/HybridCameraControllerSpec.hpp>

#include <memory>
#include <utility>

namespace margelo::nitro::camera {

/// The camera one configure() connection bound.
class HybridCameraController final : public HybridCameraControllerSpec {
 public:
  HybridCameraController(std::shared_ptr<HybridCameraDevice> device,
                         std::shared_ptr<const rnqnx::embedhost::CaptureLink> link)
      : device_(std::move(device)), link_(std::move(link)) {}

  std::shared_ptr<HybridCameraDeviceSpec> getDevice() override { return device_; }
  bool getIsConnected() override { return link_->connected; }

 private:
  std::shared_ptr<HybridCameraDevice> device_;
  std::shared_ptr<const rnqnx::embedhost::CaptureLink> link_;
};

}  // namespace margelo::nitro::camera
