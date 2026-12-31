// SPDX-License-Identifier: MIT
#include "HybridCameraDeviceFactory.hpp"

namespace margelo::nitro::camera {

HybridCameraDeviceFactory::HybridCameraDeviceFactory(bool hasBack, bool hasFront)
    : back_(hasBack ? std::make_shared<HybridCameraDevice>(false) : nullptr),
      front_(hasFront ? std::make_shared<HybridCameraDevice>(true) : nullptr) {}

std::vector<std::shared_ptr<HybridCameraDeviceSpec>> HybridCameraDeviceFactory::getCameraDevices() {
  std::vector<std::shared_ptr<HybridCameraDeviceSpec>> devices;
  if (back_) devices.push_back(back_);
  if (front_) devices.push_back(front_);
  return devices;
}

std::optional<std::shared_ptr<HybridCameraDeviceSpec>> HybridCameraDeviceFactory::getCameraForId(
    const std::string& id) {
  for (const auto& device : {back_, front_}) {
    if (device && device->getId() == id) return device;
  }
  return std::nullopt;
}

std::optional<std::shared_ptr<HybridCameraDeviceSpec>> HybridCameraDeviceFactory::getDefaultCamera(
    TargetCameraPosition position) {
  // The host has no external camera.
  const auto& device = position == TargetCameraPosition::FRONT  ? front_
                       : position == TargetCameraPosition::BACK ? back_
                                                                : nullptr;
  if (!device) return std::nullopt;
  return device;
}

}  // namespace margelo::nitro::camera
