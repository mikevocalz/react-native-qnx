// SPDX-License-Identifier: MIT
#include "HybridCameraFactory.hpp"

#include "HostCamera.h"
#include "HostError.h"
#include "HybridCameraDeviceFactory.hpp"
#include "HybridCameraPhotoOutput.hpp"
#include "HybridCameraSession.hpp"

namespace margelo::nitro::camera {

using rnqnx::embedhost::rejection;

HybridCameraFactory::HybridCameraFactory() : services_(rnqnx::embedhost::RootHostServices::current()) {}

PermissionStatus HybridCameraFactory::getCameraPermissionStatus() {
  // The host decides which apps get its camera by lending it or not; there
  // is nobody else to ask.
  return rnqnx::embedhost::readCamera() ? PermissionStatus::AUTHORIZED : PermissionStatus::DENIED;
}

bool HybridCameraFactory::getSupportsMultiCamSessions() {
  return false;
}

Promise<bool> HybridCameraFactory::requestCameraPermission() {
  return Promise<bool>::resolved(getCameraPermissionStatus() == PermissionStatus::AUTHORIZED);
}

Promise<std::shared_ptr<HybridCameraSessionSpec>> HybridCameraFactory::createCameraSession(bool enableMultiCam) {
  using Result = Promise<std::shared_ptr<HybridCameraSessionSpec>>;
  if (enableMultiCam) {
    return Result::rejected(rejection("session/start-failed", "the host has one camera; multi-cam is not available"));
  }
  return Result::resolved(std::make_shared<HybridCameraSession>(services_));
}

Promise<std::shared_ptr<HybridCameraDeviceFactorySpec>> HybridCameraFactory::createDeviceFactory() {
  const auto camera = rnqnx::embedhost::readCamera();
  return Promise<std::shared_ptr<HybridCameraDeviceFactorySpec>>::resolved(
      std::make_shared<HybridCameraDeviceFactory>(camera && camera->has_back != 0, camera && camera->has_front != 0));
}

std::shared_ptr<HybridCameraPhotoOutputSpec> HybridCameraFactory::createPhotoOutput(const PhotoOutputOptions&) {
  // The options are preferences the host's camera has no setting for: it
  // stores JPEG at its own size, and PhotoFile reports what was stored.
  return std::make_shared<HybridCameraPhotoOutput>(services_);
}

}  // namespace margelo::nitro::camera
