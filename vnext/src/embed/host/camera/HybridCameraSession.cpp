// SPDX-License-Identifier: MIT
#include "HybridCameraSession.hpp"

#include "HostCamera.h"
#include "HostError.h"
#include "HostTable.h"
#include "HybridCameraController.hpp"
#include "HybridCameraDevice.hpp"

#include <QCoreApplication>
#include <QThread>

#include <optional>
#include <string_view>
#include <utility>
#include <variant>

namespace margelo::nitro::camera {
namespace {

using rnqnx::embedhost::rejection;
using rnqnx::embedhost::table;

/// The side a connection asks for, or nothing for a camera the host does not
/// have (an external one, or a device that is not one of this library's).
std::optional<bool> wantsFront(const CameraSessionConnection& connection) {
  if (const auto* position = std::get_if<TargetCameraPosition>(&connection.input)) {
    if (*position == TargetCameraPosition::FRONT) return true;
    if (*position == TargetCameraPosition::BACK) return false;
    return std::nullopt;
  }
  const auto device = std::dynamic_pointer_cast<HybridCameraDevice>(
      std::get<std::shared_ptr<HybridCameraDeviceSpec>>(connection.input));
  if (!device) return std::nullopt;
  return device->isFront();
}

/// Why the host would not open its camera. The host's result says only
/// "failed" for heat, cold and quarantine, so the camera's state is read.
std::string_view holdFailureCode(int result) {
  if (result == RNQNX_HOST_UNREACHABLE) return "device/none";
  if (result == RNQNX_HOST_BUSY) return "device/busy";
  if (const auto camera = rnqnx::embedhost::readCamera()) {
    switch (camera->state) {
      case RNQNX_HOST_CAMERA_TOO_HOT:
        return "r1/too-hot";
      case RNQNX_HOST_CAMERA_TOO_COLD:
        return "r1/too-cold";
      case RNQNX_HOST_CAMERA_QUARANTINED:
        return "r1/quarantined";
      default:
        break;
    }
  }
  return "session/start-failed";
}

void releaseHostCamera() {
  const auto& host = table();
  // The camera is going away either way; a refusal leaves nothing to undo.
  if (host.camera_hold != nullptr) (void)host.camera_hold(host.context, 0);
}

}  // namespace

HybridCameraSession::HybridCameraSession(std::shared_ptr<rnqnx::embedhost::RootHostServices> services)
    : services_(std::move(services)) {}

HybridCameraSession::~HybridCameraSession() {
  const QCoreApplication* application = QCoreApplication::instance();
  if (application == nullptr || QThread::currentThread() == application->thread()) {
    disconnect();
    release();
    return;
  }
  // Hermes may free the object on its collector thread. The link, the
  // services and the host table belong to the GUI thread, so the release is
  // handed to it with everything it needs, since `this` is gone by then.
  QMetaObject::invokeMethod(
      QCoreApplication::instance(),
      [services = services_, link = link_, held = held_, closeAction = closeAction_] {
        if (link) {
          link->connected = false;
          link->running = false;
        }
        if (!*held) return;
        *held = false;
        services->remove(closeAction);
        releaseHostCamera();
      },
      Qt::QueuedConnection);
}

void HybridCameraSession::dispose() {
  disconnect();
  release();
}

bool HybridCameraSession::getIsRunning() {
  return *held_;
}

void HybridCameraSession::disconnect() {
  if (!link_) return;
  link_->connected = false;
  link_->running = false;
  link_.reset();
}

void HybridCameraSession::release() {
  if (link_) link_->running = false;
  if (!*held_) return;
  *held_ = false;
  services_->remove(closeAction_);
  closeAction_ = 0;
  releaseHostCamera();
}

Promise<std::vector<std::shared_ptr<HybridCameraControllerSpec>>> HybridCameraSession::configure(
    const std::vector<CameraSessionConnection>& connections) {
  using Result = Promise<std::vector<std::shared_ptr<HybridCameraControllerSpec>>>;
  if (connections.size() != 1) {
    return Result::rejected(rejection("session/start-failed", "the host has one camera; give one connection"));
  }
  const CameraSessionConnection& connection = connections.front();
  const auto front = wantsFront(connection);
  const auto camera = rnqnx::embedhost::readCamera();
  if (!front || !camera || (*front ? camera->has_front : camera->has_back) == 0) {
    return Result::rejected(rejection("device/none", "the host has no camera facing that way"));
  }
  std::vector<std::shared_ptr<HybridCameraPhotoOutput>> outputs;
  for (const CameraOutputConfiguration& configuration : connection.outputs) {
    auto output = std::dynamic_pointer_cast<HybridCameraPhotoOutput>(configuration.output);
    if (!output) {
      return Result::rejected(rejection("session/start-failed", "an output is not a photo output of this camera"));
    }
    outputs.push_back(std::move(output));
  }

  // The new configuration replaces the old one: outputs and the controller
  // of the old one keep their link and read it as unconnected.
  if (link_) link_->connected = false;
  link_ = std::make_shared<rnqnx::embedhost::CaptureLink>();
  link_->front = *front;
  link_->running = *held_;
  // The host's live picture shows the side the session is set to.
  if (const auto& host = table(); host.camera_facing != nullptr) host.camera_facing(host.context, *front ? 1 : 0);
  for (const auto& output : outputs) output->connect(link_);
  std::vector<std::shared_ptr<HybridCameraControllerSpec>> controllers;
  controllers.push_back(
      std::make_shared<HybridCameraController>(std::make_shared<HybridCameraDevice>(*front), link_));
  return Result::resolved(std::move(controllers));
}

Promise<void> HybridCameraSession::start() {
  if (!link_) {
    return Promise<void>::rejected(rejection("session/start-failed", "configure the session before starting it"));
  }
  if (*held_) return Promise<void>::resolved();
  const auto& host = table();
  if (host.camera_hold == nullptr) {
    return Promise<void>::rejected(rejection("device/none", "the host lends no camera"));
  }
  const int result = host.camera_hold(host.context, 1);
  if (result != RNQNX_HOST_OK) {
    return Promise<void>::rejected(rejection(holdFailureCode(result), "host result " + std::to_string(result)));
  }
  *held_ = true;
  link_->running = true;
  // An app unmounted with its camera screen open must not leave the camera
  // powered: the services run this if stop() never comes.
  closeAction_ = services_->addCloseAction([held = held_, link = link_] {
    if (!*held) return;
    *held = false;
    link->running = false;
    releaseHostCamera();
  });
  return Promise<void>::resolved();
}

Promise<void> HybridCameraSession::stop() {
  release();
  return Promise<void>::resolved();
}

}  // namespace margelo::nitro::camera
