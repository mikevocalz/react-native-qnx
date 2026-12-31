// SPDX-License-Identifier: MIT
#pragma once

#include "HybridCameraDevice.hpp"

#include <MarathonCamera/HybridCameraDeviceFactorySpec.hpp>

#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace margelo::nitro::camera {

/// The ways the host's camera could face when the factory was created.
class HybridCameraDeviceFactory final : public HybridCameraDeviceFactorySpec {
 public:
  HybridCameraDeviceFactory(bool hasBack, bool hasFront);

  std::vector<std::shared_ptr<HybridCameraDeviceSpec>> getCameraDevices() override;
  std::optional<std::shared_ptr<HybridCameraDeviceSpec>> getCameraForId(const std::string& id) override;
  std::optional<std::shared_ptr<HybridCameraDeviceSpec>> getDefaultCamera(TargetCameraPosition position) override;

 private:
  std::shared_ptr<HybridCameraDevice> back_;
  std::shared_ptr<HybridCameraDevice> front_;
};

}  // namespace margelo::nitro::camera
