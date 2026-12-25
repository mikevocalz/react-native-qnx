// SPDX-License-Identifier: MIT
#pragma once

#include "react-native-qnx/runtime/QueuedCallTarget.h"

#include <functional>
#include <memory>
#include <mutex>
#include <thread>

class QThread;

namespace rnqnx::runtime::inspector {

/// The way onto the inspector thread that any thread may hold.
///
/// jsinspector-modern calls its executors and the packager delegate from the
/// JavaScript thread as well as from the inspector thread (a console message,
/// a CDP response leaving Hermes through RemoteConnection::onMessage). Those
/// callers keep a shared_ptr to this object, never to the receiver: after
/// close(), post() drops the work instead of reaching a receiver that is being
/// destroyed. The mutex guards only the receiver pointer. While it is held the
/// only call made is QCoreApplication::postEvent (through
/// QueuedCallTarget::postCall), which queues and runs no user code: the same
/// pattern as QtRuntimeTaskQueue::post.
class InspectorQueue final {
 public:
  InspectorQueue(QueuedCallTarget& receiver, std::thread::id owner);

  /// Queues `work` on the inspector thread. False when closed; the work is
  /// then destroyed on the calling thread without running.
  bool post(std::function<void()> work);
  /// Runs `work` now when already on the inspector thread, otherwise queues
  /// it. The executor shape React Native's own hosts give HostTarget (RCTHost
  /// runs a main-queue callback inline when it is already on the main queue).
  bool runOrPost(std::function<void()> work);
  bool isCurrent() const noexcept;
  /// Rejects every later post. Waits for a post in progress on another thread.
  void close();

 private:
  std::mutex mutex_;
  QueuedCallTarget* receiver_;
  const std::thread::id owner_;
};

/// A Qt event-loop thread owned by the inspector.
///
/// It carries the Metro connection (Qt WebSockets), the reconnect timers and
/// every HostTarget/InstanceTarget/RuntimeTarget call. It is never the
/// JavaScript thread: while Hermes is paused at a breakpoint the thread that
/// owns the runtime is blocked inside Hermes, and CDP messages (resume, step,
/// evaluate) must still arrive. That is why this thread exists in both host
/// modes, including the default one where JavaScript runs on the GUI thread.
/// Work running on it never waits on the GUI or JavaScript thread, so a
/// blocking `call` from either of them cannot deadlock.
class InspectorThread final {
 public:
  /// Starts the thread and returns once its event loop accepts work.
  InspectorThread();
  /// Closes the queue, quits the loop and joins. Work not yet run is dropped.
  /// The receiver and its children (sockets, timers) are deleted on the
  /// inspector thread itself, as its last step. Terminates the process when
  /// called on the inspector thread.
  ~InspectorThread();

  InspectorThread(const InspectorThread&) = delete;
  InspectorThread& operator=(const InspectorThread&) = delete;

  const std::shared_ptr<InspectorQueue>& queue() const noexcept { return queue_; }
  /// Lives on the inspector thread for as long as the thread runs: the parent
  /// for sockets and timers created there.
  QObject& context() noexcept { return *receiver_; }
  bool isCurrent() const noexcept { return queue_->isCurrent(); }

  /// Runs `work` on the inspector thread and waits; inline when already there.
  /// Rethrows what `work` throws. Throws std::runtime_error when closed. Must
  /// not race with the destructor.
  void call(const std::function<void()>& work);

 private:
  std::unique_ptr<QThread> thread_;
  /// Owned by the thread: deleted there through QThread::finished ->
  /// deleteLater. Valid until the destructor has joined.
  QueuedCallTarget* receiver_;
  std::shared_ptr<InspectorQueue> queue_;
};

}  // namespace rnqnx::runtime::inspector
