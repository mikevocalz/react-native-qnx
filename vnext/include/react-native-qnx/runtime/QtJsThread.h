#pragma once

#include <QObject>

#include "react-native-qnx/runtime/QueuedCallTarget.h"

#include <functional>
#include <memory>
#include <mutex>
#include <thread>

class QThread;

namespace rnqnx::runtime {

/// A thread with a Qt event loop that owns one JavaScript runtime.
///
/// ADR-0021. The thread exists only while a `QtReactHost` runs in JS-thread
/// mode. It is the single owner of Hermes, the RuntimeScheduler, JS timers and
/// the JavaScript task queue. Nothing else may touch them.
///
/// `post` never waits. `call` waits and is for the calls that need a result
/// before the caller can go on (starting a surface, evaluating a bundle). A GUI
/// handler that reacts to user input must not use `call`, since it would block
/// the GUI thread for as long as JavaScript stays busy.
class QtJsThread final {
 public:
  /// Starts the thread and returns once its event loop is running.
  QtJsThread();
  /// Closes the thread (`close`), then frees it.
  ~QtJsThread();

  QtJsThread(const QtJsThread&) = delete;
  QtJsThread& operator=(const QtJsThread&) = delete;

  bool isCurrent() const noexcept;

  /// Queues `work` and returns. Throws `std::runtime_error` once `close` has
  /// begun.
  void post(std::function<void()> work);

  /// Runs `work` on the JS thread and waits. Runs inline when already on it.
  /// An exception thrown by `work` is rethrown here. Must not be called from
  /// a thread the JS thread is itself waiting on. Throws `std::runtime_error`
  /// without waiting once `close` has begun, and also when the thread stops
  /// before it reached `work` (the queued call was dropped), so a call racing
  /// shutdown fails instead of waiting forever.
  void call(const std::function<void()>& work);

  /// Stops admitting work, quits the loop, joins, and drops work still queued,
  /// which fails any `call` waiting on it. Owner drains and tears down its
  /// runtime with `call` first. Idempotent; never call from the JS thread.
  void close();

  /// True once `close` has begun. Any thread.
  bool isClosed() const;

  /// The receiver for queued calls. Objects that must live on the JS thread
  /// (timers, the task queue's wakeup target) are created inside `call`.
  QObject* context() const noexcept;

 private:
  class Worker;
  std::unique_ptr<QThread> thread_;
  std::unique_ptr<Worker> worker_;
  std::thread::id id_;
  /// Guards `closed_` and admission: a post or call either reaches the queue
  /// before close() starts, or sees `closed_`. Never held while work runs.
  mutable std::mutex admission_;
  bool closed_{false};
};

}  // namespace rnqnx::runtime
