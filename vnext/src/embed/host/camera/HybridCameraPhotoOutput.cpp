// SPDX-License-Identifier: MIT
#include "HybridCameraPhotoOutput.hpp"

#include "HostCamera.h"
#include "HostError.h"
#include "HostTable.h"
#include "../media/HostPhotos.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <string_view>
#include <utility>

namespace margelo::nitro::camera {
namespace {

using rnqnx::embedhost::rejection;
using rnqnx::embedhost::RootHostServices;
using rnqnx::embedhost::table;

/// The code for a capture the host reported as failed.
std::string_view captureFailureCode(std::int64_t reason) {
  switch (reason) {
    case RNQNX_HOST_CAPTURE_BUSY:
      return "device/busy";
    case RNQNX_HOST_CAPTURE_SENSOR:
      return "r1/sensor";
    case RNQNX_HOST_CAPTURE_TIMEOUT:
      return "r1/timeout";
    case RNQNX_HOST_CAPTURE_QUARANTINED:
      return "r1/quarantined";
    case RNQNX_HOST_CAPTURE_STORAGE_FULL:
      return rnqnx::embedhost::hasFeature(RNQNX_HOST_FEATURE_R1) ? "r1/storage-full" : "storage/full";
    case RNQNX_HOST_CAPTURE_STORAGE:
      return "storage/write-failed";
    default:
      return "capture/failed";
  }
}

/// The code for a capture the host refused to start.
std::string_view startFailureCode(int result) {
  switch (result) {
    case RNQNX_HOST_BUSY:
      return "device/busy";
    case RNQNX_HOST_UNREACHABLE:
      return "device/none";
    case RNQNX_HOST_FULL:
      return rnqnx::embedhost::hasFeature(RNQNX_HOST_FEATURE_R1) ? "r1/storage-full" : "storage/full";
    default:
      return "capture/failed";
  }
}

/// The stored photo as the app receives it, or nothing when the host has no
/// URL for it.
std::optional<PhotoFile> storedPhoto(std::uint64_t id) {
  auto url = rnqnx::embedhost::photoUrl(id, false);
  if (!url) return std::nullopt;
  // The store's record is what was written. A host whose list does not show
  // the photo yet still knows the size its camera shoots at.
  double width = 0;
  double height = 0;
  double seconds = std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
  const auto photos = rnqnx::embedhost::readPhotos();
  const auto record =
      std::find_if(photos.begin(), photos.end(), [id](const rnqnx_host_photo& photo) { return photo.id == id; });
  if (record != photos.end()) {
    width = record->width;
    height = record->height;
    seconds = static_cast<double>(record->created_ms) / 1000.0;
  } else if (const auto camera = rnqnx::embedhost::readCamera()) {
    width = camera->photo_width;
    height = camera->photo_height;
  }
  // The host stores photos upright and unmirrored, as JPEG.
  return PhotoFile(std::move(*url), width, height, CameraOrientation::UP, false, seconds, false,
                   PhotoContainerFormat::JPEG);
}

}  // namespace

HybridCameraPhotoOutput::HybridCameraPhotoOutput(std::shared_ptr<RootHostServices> services)
    : services_(std::move(services)) {}

void HybridCameraPhotoOutput::connect(std::shared_ptr<const rnqnx::embedhost::CaptureLink> link) {
  link_ = std::move(link);
}

Promise<PhotoFile> HybridCameraPhotoOutput::capturePhotoToFile(const CapturePhotoSettings& settings,
                                                               const CapturePhotoCallbacks& callbacks) {
  using Result = Promise<PhotoFile>;
  if (!link_ || !link_->connected || !link_->running) {
    return Result::rejected(rejection("session/disposed", "no running session holds this output"));
  }
  if (settings.flashMode == FlashMode::ON) {
    return Result::rejected(rejection("capture/failed", "the host's camera has no flash"));
  }
  const auto& host = table();
  if (host.camera_capture == nullptr) {
    return Result::rejected(rejection("capture/failed", "the host's camera cannot take photos"));
  }

  auto promise = Result::pending();
  const std::uint64_t token = RootHostServices::nextCaptureToken();
  // Listening starts before the host is asked: a host may report the result
  // from inside camera_capture().
  auto sinkId = std::make_shared<std::uint64_t>(0);
  std::weak_ptr<RootHostServices> weak = services_;
  *sinkId = services_->addEventSink(
      [promise, token, sinkId, weak, onDone = callbacks.onDidCapturePhoto](std::uint32_t kind, std::int64_t a,
                                                                           std::int64_t b) {
        if (kind != RNQNX_HOST_EVENT_CAPTURED || static_cast<std::uint64_t>(a) != token) return;
        if (const auto services = weak.lock()) services->remove(*sinkId);
        // A positive `b` is the stored photo; zero or less is minus the reason.
        if (b <= 0) {
          promise.reject(rejection(captureFailureCode(-b), "host capture reason " + std::to_string(-b)));
          return;
        }
        auto file = storedPhoto(static_cast<std::uint64_t>(b));
        if (!file) {
          promise.reject(rejection("capture/failed",
                                   "stored as photo " + std::to_string(b) + ", but the host gave no URL for it"));
          return;
        }
        if (onDone) onDone->callAndForget();
        promise.resolve(std::move(*file));
      });

  const int result = host.camera_capture(host.context, link_->front ? 1 : 0, token);
  if (result != RNQNX_HOST_OK) {
    // No shot was started, so no event follows.
    services_->remove(*sinkId);
    return Result::rejected(rejection(startFailureCode(result), "host result " + std::to_string(result)));
  }
  if (callbacks.onWillBeginCapture) callbacks.onWillBeginCapture->callAndForget();
  return promise;
}

}  // namespace margelo::nitro::camera
