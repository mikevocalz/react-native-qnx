// SPDX-License-Identifier: MIT
#include "HybridR1CameraStatus.hpp"

#include "HostCamera.h"
#include "HostSubscription.h"
#include "HostTable.h"

#include <climits>
#include <optional>

namespace margelo::nitro::marathon {
namespace {

R1CameraState state(std::uint32_t host) {
  switch (host) {
    case RNQNX_HOST_CAMERA_READY:
      return R1CameraState::READY;
    case RNQNX_HOST_CAMERA_BUSY:
      return R1CameraState::BUSY;
    case RNQNX_HOST_CAMERA_TOO_HOT:
      return R1CameraState::TOO_HOT;
    case RNQNX_HOST_CAMERA_TOO_COLD:
      return R1CameraState::TOO_COLD;
    case RNQNX_HOST_CAMERA_QUARANTINED:
      return R1CameraState::QUARANTINED;
    case RNQNX_HOST_CAMERA_DISABLED:
      return R1CameraState::DISABLED;
    default:
      // UNAVAILABLE, and a state a newer host knows and this library does not.
      return R1CameraState::UNAVAILABLE;
  }
}

R1CameraFacing facing(std::uint32_t host) {
  switch (host) {
    case RNQNX_HOST_FACING_FRONT:
      return R1CameraFacing::FRONT;
    case RNQNX_HOST_FACING_BACK:
      return R1CameraFacing::BACK;
    case RNQNX_HOST_FACING_PARKED:
      return R1CameraFacing::PARKED;
    default:
      return R1CameraFacing::UNKNOWN;
  }
}

/// The camera's own failures only. A shot that was taken and could not be
/// stored (RNQNX_HOST_CAPTURE_STORAGE*) is not a camera failure, and the apps
/// have no R1CaptureFailure for it.
std::optional<R1CaptureFailure> failure(std::uint32_t host) {
  switch (host) {
    case RNQNX_HOST_CAPTURE_INVALID:
      return R1CaptureFailure::INVALID;
    case RNQNX_HOST_CAPTURE_BUSY:
      return R1CaptureFailure::BUSY;
    case RNQNX_HOST_CAPTURE_SENSOR:
      return R1CaptureFailure::SENSOR;
    case RNQNX_HOST_CAPTURE_RECEIVER:
      return R1CaptureFailure::RECEIVER;
    case RNQNX_HOST_CAPTURE_RESET:
      return R1CaptureFailure::RESET;
    case RNQNX_HOST_CAPTURE_QUEUE:
      return R1CaptureFailure::QUEUE;
    case RNQNX_HOST_CAPTURE_IRQ:
      return R1CaptureFailure::IRQ;
    case RNQNX_HOST_CAPTURE_TIMEOUT:
      return R1CaptureFailure::TIMEOUT;
    case RNQNX_HOST_CAPTURE_SYNC:
      return R1CaptureFailure::SYNC;
    case RNQNX_HOST_CAPTURE_QUARANTINED:
      return R1CaptureFailure::QUARANTINED;
    case RNQNX_HOST_CAPTURE_DISABLED:
      return R1CaptureFailure::DISABLED;
    default:
      return std::nullopt;
  }
}

R1CameraStatusSnapshot snapshot() {
  const auto camera = rnqnx::embedhost::readCamera();
  if (!camera) {
    return R1CameraStatusSnapshot(R1CameraState::UNAVAILABLE, R1CameraFacing::UNKNOWN, std::nullopt, std::nullopt, 0);
  }
  return R1CameraStatusSnapshot(
      state(camera->state), facing(camera->facing),
      camera->board_milli_celsius == INT32_MIN ? std::nullopt
                                               : std::optional<double>(camera->board_milli_celsius),
      failure(camera->last_failure), static_cast<double>(camera->generation));
}

}  // namespace

HybridR1CameraStatus::HybridR1CameraStatus() : services_(rnqnx::embedhost::RootHostServices::current()) {}

bool HybridR1CameraStatus::getIsR1() {
  return rnqnx::embedhost::hasFeature(RNQNX_HOST_FEATURE_R1);
}

R1CameraStatusSnapshot HybridR1CameraStatus::getSnapshot() {
  return snapshot();
}

ListenerSubscription HybridR1CameraStatus::addOnChangedListener(
    const Callback<void(const R1CameraStatusSnapshot& /* snapshot */)>& onChanged) {
  const auto id = services_->addEventSink([onChanged](std::uint32_t kind, std::int64_t, std::int64_t) {
    if (kind != RNQNX_HOST_EVENT_CAMERA) return;
    onChanged.callAndForget(snapshot());
  });
  return rnqnx::embedhost::makeSubscription<ListenerSubscription>(services_, id);
}

}  // namespace margelo::nitro::marathon
