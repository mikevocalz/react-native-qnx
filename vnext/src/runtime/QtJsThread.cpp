#include "react-native-qnx/runtime/QtJsThread.h"

#include "react-native-qnx/runtime/QueuedCallTarget.h"

#include <QCoreApplication>
#include <QDebug>
#include <QThread>

#include <condition_variable>
#include <cstdio>
#include <exception>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace rnqnx::runtime {

namespace {
// Hermes recurses on the native stack. Secondary threads default to 512 KiB on
// macOS and QNX, far below the main thread's 8 MiB, so a deep but legal script
// would overflow here and not on the GUI thread. Asking for the main thread's
// size keeps JS-thread mode from changing what a script may do.
constexpr unsigned kJsThreadStackBytes = 8U * 1024U * 1024U;
}  // namespace

/// Lives on the JS thread; gives queued calls a receiver with that affinity.
class QtJsThread::Worker final : public QueuedCallTarget {};

QtJsThread::QtJsThread() : thread_(std::make_unique<QThread>()) {
  thread_->setObjectName(QStringLiteral("rnqnx-js"));
  thread_->setStackSize(kJsThreadStackBytes);
  worker_ = std::make_unique<Worker>();
  worker_->moveToThread(thread_.get());

  std::mutex mutex;
  std::condition_variable ready;
  bool running = false;
  std::thread::id startedOn;
  // Runs first on the new thread, inside exec(), so `running` means the event
  // loop accepts queued calls.
  worker_->postCall([&] {
    std::lock_guard lock(mutex);
    startedOn = std::this_thread::get_id();
    running = true;
    ready.notify_one();
  });
  thread_->start();
  std::unique_lock lock(mutex);
  ready.wait(lock, [&] { return running; });
  id_ = startedOn;
}

QtJsThread::~QtJsThread() {
  close();
  // The worker has thread affinity to a stopped thread. Deleting it from here
  // is allowed once the thread has finished.
  worker_.reset();
}

void QtJsThread::close() {
  if (isCurrent()) {
    // Closing the thread from itself would join itself.
    std::fprintf(stderr, "RNQNX_FATAL QtJsThread closed from its own thread\n");
    std::terminate();
  }
  {
    std::lock_guard lock(admission_);
    if (closed_) return;
    closed_ = true;
  }
  // From here no post or call reaches the queue. Work already queued runs
  // until the loop sees the quit, then the rest is dropped below.
  thread_->quit();
  thread_->wait();
  // Deleting the dropped events destroys their closures, which wakes every
  // call() still waiting on one of them with "stopped before it ran".
  QCoreApplication::removePostedEvents(worker_.get());
}

bool QtJsThread::isClosed() const {
  std::lock_guard lock(admission_);
  return closed_;
}

bool QtJsThread::isCurrent() const noexcept {
  return std::this_thread::get_id() == id_;
}

QObject* QtJsThread::context() const noexcept {
  return worker_.get();
}

void QtJsThread::post(std::function<void()> work) {
  // Posting under admission_ is what makes close() a clean cut: QueuedCallTarget
  // only allocates an event and enqueues it; no work runs under the lock.
  std::lock_guard lock(admission_);
  if (closed_) {
    throw std::runtime_error("The JavaScript thread is not running");
  }
  worker_->postCall([work = std::move(work)]() {
    // An exception leaving a Qt event-loop functor ends the process. Posted
    // work has no caller to receive it, so report it and carry on.
    try {
      work();
    } catch (const std::exception& error) {
      qWarning() << "Uncaught exception in work posted to the JS thread:" << error.what();
    } catch (...) {
      qWarning() << "Uncaught non-standard exception in work posted to the JS thread";
    }
  });
}

namespace {
/// What a waiting call() and its queued closure share. The closure may outlive
/// the caller's wait only by being dropped, never by running late.
struct CallState {
  std::mutex mutex;
  std::condition_variable settled;
  bool done{false};
  bool ran{false};
  std::exception_ptr failure;
};

/// Destroyed with the last copy of the queued closure. If the closure never
/// ran (the thread stopped first), this is what wakes the caller.
struct CallSettler {
  explicit CallSettler(std::shared_ptr<CallState> callState) : state(std::move(callState)) {}
  CallSettler(const CallSettler&) = delete;
  CallSettler& operator=(const CallSettler&) = delete;
  ~CallSettler() {
    std::lock_guard lock(state->mutex);
    if (state->done) return;
    state->done = true;
    state->settled.notify_one();
  }
  std::shared_ptr<CallState> state;
};
}  // namespace

void QtJsThread::call(const std::function<void()>& work) {
  if (isCurrent()) {
    work();
    return;
  }
  // `work` stays alive until this returns, and the closure runs it only
  // before `done` is set, so it may capture it by reference. The mutex and
  // condition variable carry the ordering edge back to the caller; no Qt
  // blocking connection is involved.
  const auto state = std::make_shared<CallState>();
  {
    std::lock_guard lock(admission_);
    if (closed_) {
      throw std::runtime_error("The JavaScript thread is not running");
    }
    auto settler = std::make_shared<CallSettler>(state);
    worker_->postCall([&work, state, settler = std::move(settler)] {
      std::exception_ptr failure;
      try {
        work();
      } catch (...) {
        failure = std::current_exception();
      }
      std::lock_guard stateLock(state->mutex);
      state->failure = std::move(failure);
      state->ran = true;
      state->done = true;
      state->settled.notify_one();
    });
  }
  std::unique_lock lock(state->mutex);
  state->settled.wait(lock, [&] { return state->done; });
  if (!state->ran) {
    throw std::runtime_error("The JavaScript thread stopped before the call ran");
  }
  if (state->failure) {
    std::rethrow_exception(state->failure);
  }
}

}  // namespace rnqnx::runtime
