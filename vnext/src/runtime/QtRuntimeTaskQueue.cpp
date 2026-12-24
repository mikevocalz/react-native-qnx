#include "react-native-qnx/runtime/QtRuntimeTaskQueue.h"

#include <QMetaObject>

#include <exception>
#include <stdexcept>
#include <utility>

namespace rnqnx::runtime {

QtRuntimeTaskQueue::QtRuntimeTaskQueue(
    Execute execute, Task enterJS, Task leaveJS)
    : execute_(std::move(execute)),
      enterJS_(std::move(enterJS)),
      leaveJS_(std::move(leaveJS)) {}

#if RNQNX_ENABLE_FRAME_TRACE
QtRuntimeTaskQueue::QtRuntimeTaskQueue(Execute execute, Task enterJS, Task leaveJS,
                                     std::shared_ptr<RuntimeTrace> trace)
    : QtRuntimeTaskQueue(std::move(execute), std::move(enterJS), std::move(leaveJS)) {
  trace_ = std::move(trace);
}
#endif

QtRuntimeTaskQueue::~QtRuntimeTaskQueue() {
  // The host must close while its runtime is alive, on the owning thread.
  // Once closed, the last native reference may be released on any thread.
  if (context_) {
    if (!isOnOwnerThread()) {
      std::terminate();
    }
    close();
  }
}

bool QtRuntimeTaskQueue::isOnOwnerThread() const noexcept {
  return std::this_thread::get_id() == owner_;
}

void QtRuntimeTaskQueue::requireOwner() const {
  if (!isOnOwnerThread()) {
    throw std::runtime_error("JavaScript entry requires the owning Qt thread");
  }
}

void QtRuntimeTaskQueue::post(Task task) {
  const auto weak = weak_from_this();
  if (weak.expired()) {
    throw std::logic_error("Qt JavaScript task queue requires shared ownership");
  }
#if RNQNX_ENABLE_FRAME_TRACE
  std::uint64_t traceCorrelation = 0;
  if (trace_) {
    traceCorrelation = trace_->nextId();
    task = [trace = trace_, original = std::move(task), traceCorrelation]() mutable {
      trace->record(TraceStage::QueueExecute, TracePhase::Begin, traceCorrelation);
      struct End {
        std::shared_ptr<RuntimeTrace> trace;
        std::uint64_t correlation;
        int exceptions{std::uncaught_exceptions()};
        ~End() { trace->record(TraceStage::QueueExecute, TracePhase::End, correlation,
                               0, 0, std::uncaught_exceptions() > exceptions); }
      } end{trace, traceCorrelation};
      original();
    };
  }
#endif
  std::unique_lock lock(mutex_);
  // A drained completion can resolve a native Promise which then posts its JS
  // settlement. Admit that owner-thread chain, but close worker admission.
  if (!accepting_ && !(isOnOwnerThread() && draining_)) {
    throw std::runtime_error("Qt JavaScript task queue is closed");
  }
  pending_.push_back(std::move(task));
  if (!wakePending_) {
    // Admission protects the receiver against concurrent owner-thread close.
    // QueuedConnection never executes user work while this mutex is held.
    postWakeup();
    wakePending_ = true;
  }
#if RNQNX_ENABLE_FRAME_TRACE
  if (trace_) trace_->record(TraceStage::QueueAdmission, TracePhase::Instant, traceCorrelation);
#endif
}

void QtRuntimeTaskQueue::postWakeup() {
  // Callers hold mutex_ (post) or are the owner with the receiver alive
  // (drain), so context_ is valid here.
  context_->postCall([weak = weak_from_this()]() {
    if (const auto queue = weak.lock()) {
      queue->drain(kDrainBudget);
    }
  });
}

void QtRuntimeTaskQueue::drain(std::optional<std::chrono::steady_clock::duration> budget) {
  requireOwner();
  if (draining_) {
    return;
  }
  draining_ = true;
  struct ResetDraining {
    bool& flag;
    ~ResetDraining() { flag = false; }
  } reset{draining_};
  const auto deadline = budget ? std::chrono::steady_clock::now() + *budget
                               : std::chrono::steady_clock::time_point::max();
  bool ranOne = false;
  while (true) {
    Task task;
    {
      std::lock_guard lock(mutex_);
      if (pending_.empty()) {
        wakePending_ = false;
        break;
      }
      // At least one task per wakeup, so a budget can never stall the queue.
      if (ranOne && std::chrono::steady_clock::now() >= deadline) {
        // wakePending_ stays true: this wakeup is the one posters see.
        postWakeup();
        break;
      }
      task = std::move(pending_.front());
      pending_.pop_front();
    }
    try {
      execute_(std::move(task));
    } catch (...) {
      // QueuedCallTarget logs the exception and keeps the loop running, so
      // the rest of the queue still needs a wakeup. wakePending_ is still
      // true here; without this, later posts would see it and never wake.
      std::lock_guard lock(mutex_);
      if (pending_.empty()) {
        wakePending_ = false;
      } else {
        postWakeup();
      }
      throw;
    }
    ranOne = true;
  }
}

void QtRuntimeTaskQueue::runSync(Task task) {
  requireOwner();
  if (!context_) {
    throw std::runtime_error("Qt JavaScript task queue is closed");
  }
  enterJS();
  try {
    task();
  } catch (...) {
    leaveJS();
    throw;
  }
  leaveJS();
}

void QtRuntimeTaskQueue::enterJS() {
  requireOwner();
  if (!context_) {
    throw std::runtime_error("Qt JavaScript task queue is closed");
  }
  enterJS_();
  ++entryDepth_;
}

void QtRuntimeTaskQueue::leaveJS() noexcept {
  --entryDepth_;
  leaveJS_();
}

void QtRuntimeTaskQueue::close() {
#if RNQNX_ENABLE_FRAME_TRACE
  TraceSpan span(trace_, TraceStage::QueueClose);
#endif
  requireOwner();
  if (draining_ || entryDepth_ != 0) {
    throw std::runtime_error("Cannot close an active JavaScript task queue");
  }
  {
    std::lock_guard lock(mutex_);
    accepting_ = false;
  }
  if (!context_) {
    return;
  }
  // Do not cancel opaque Nitro awaitable closures: dropping them strands the
  // returned native Promise. Drain while Hermes and the RN scheduler are alive,
  // all of it: there is no later wakeup to hand the rest to.
  drain(std::nullopt);
  context_.reset();
  execute_ = {};
  enterJS_ = {};
  leaveJS_ = {};
}

}  // namespace rnqnx::runtime
