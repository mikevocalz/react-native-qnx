// SPDX-License-Identifier: MIT
#pragma once

#include "react-native-qnx/runtime/QnxInspector.h"
#include "react-native-qnx/runtime/QueuedCallTarget.h"

#include "InspectorThread.h"

#include <ReactCommon/RuntimeExecutor.h>
#include <jsinspector-modern/HostTarget.h>
#include <jsinspector-modern/InstanceTarget.h>
#include <jsinspector-modern/RuntimeTarget.h>

#include <memory>

namespace facebook::react::jsinspector_modern {
class InspectorPackagerConnection;
}

namespace rnqnx::runtime {

/// QnxInspector's state, shared with QnxInspectorRuntime. Also the
/// HostTargetDelegate (HostTarget.h): jsinspector-modern calls getMetadata,
/// onReload and onSetPausedInDebuggerMessage on the inspector thread, the
/// thread messages are dispatched to sessions on.
class QnxInspector::Impl final
    : public facebook::react::jsinspector_modern::HostTargetDelegate {
 public:
  /// The targets one registration holds. Inspector-thread objects; only the
  /// inspector thread dereferences them.
  struct Targets {
    facebook::react::jsinspector_modern::InstanceTarget* instance{nullptr};
    facebook::react::jsinspector_modern::RuntimeTarget* runtime{nullptr};
  };

  /// GUI thread. Starts the inspector thread and, on it, creates the
  /// HostTarget, adds the page and starts the Metro connection.
  explicit Impl(QnxInspector::Options options);
  /// GUI thread. Removes the page and closes the connection on the inspector
  /// thread, then joins it.
  ~Impl() override;

  Impl(const Impl&) = delete;
  Impl& operator=(const Impl&) = delete;

  // HostTargetDelegate, inspector thread.
  facebook::react::jsinspector_modern::HostTargetMetadata getMetadata() override;
  void onReload(const PageReloadRequest& request) override;
  void onSetPausedInDebuggerMessage(
      const OverlaySetPausedInDebuggerMessageRequest& request) override;

  // Registration, from any thread but the inspector thread; each call waits
  // for the inspector thread. HostTarget holds one instance at a time
  // (HostTarget::registerInstance's precondition), so a registration first
  // reserves the slot, then registers, and gives the slot back when it
  // unregisters or fails before registering.

  /// Throws std::logic_error when the slot is taken.
  void reserve();
  void releaseReservation();
  /// HostTarget::registerInstance, then InstanceTarget::registerRuntime.
  /// Needs a reservation. The delegates must outlive the registration.
  Targets registerRuntime(
      facebook::react::jsinspector_modern::InstanceTargetDelegate& instanceDelegate,
      facebook::react::jsinspector_modern::RuntimeTargetDelegate& runtimeDelegate,
      facebook::react::RuntimeExecutor executor);
  /// InstanceTarget::unregisterRuntime, then HostTarget::unregisterInstance,
  /// then releases the reservation.
  void unregisterRuntime(const Targets& targets);

  int pageId() const noexcept { return pageId_; }
  const QString& deviceId() const noexcept { return deviceId_; }
  const QUrl& deviceUrl() const noexcept { return deviceUrl_; }

 private:
  /// Inspector thread. Leaves nothing behind when it throws.
  void start();
  /// Inspector thread. Idempotent.
  void stop() noexcept;

  const QnxInspector::Options options_;
  const QString deviceName_;
  const QString deviceId_;
  const QUrl deviceUrl_;
  facebook::react::jsinspector_modern::HostTargetMetadata metadata_;
  /// GUI-thread receiver for onReload/onPausedMessage. Declared before the
  /// thread, so it is destroyed after the thread has stopped posting to it.
  std::unique_ptr<QueuedCallTarget> gui_;
  inspector::InspectorThread thread_;
  // Inspector thread only. pageId_ is written once before the constructor
  // returns (the blocking call orders it) and only read afterwards.
  std::shared_ptr<facebook::react::jsinspector_modern::HostTarget> hostTarget_;
  std::unique_ptr<facebook::react::jsinspector_modern::InspectorPackagerConnection> packager_;
  int pageId_{-1};
  bool reserved_{false};
};

}  // namespace rnqnx::runtime
