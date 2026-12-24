#include "react-native-qnx/runtime/QtFrameClock.h"

#include <react/timing/primitives.h>

#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QTimer>

#include <atomic>
#include <utility>

namespace rnqnx::runtime {

/// State reachable from the GUI thread's signal handlers and from posted work.
/// GUI-side callers hold it weakly, so a frame signalled after the clock is
/// gone finds nothing instead of a freed clock.
struct QtFrameClock::Shared {
  Tick tick;
  Post postToOwner;
  Post postToGui;

  std::atomic<bool> alive{true};
  /// A tick is owed. Cleared by whichever path delivers it, so a request
  /// produces exactly one tick however many frames or timeouts follow.
  std::atomic<bool> wanted{false};
  std::atomic<bool> hasWindow{false};
  /// The window was exposed when the GUI thread last looked. A hint for the
  /// owner's choice of timer, never a correctness condition.
  std::atomic<bool> windowExposed{false};

  /// Owner thread only. Cleared before the clock is destroyed, on that thread,
  /// so owner-posted work can test it without a lock.
  QtFrameClock* clock{nullptr};

  /// GUI thread only.
  QPointer<QQuickWindow> window;
  QMetaObject::Connection frameConnection;
  QMetaObject::Connection destroyedConnection;

  void runOnGui(std::function<void()> job) const {
    if (postToGui) {
      postToGui(std::move(job));
    } else {
      job();
    }
  }

  /// Owner thread, from posted work: restarts the owner's timer on the short
  /// interval because the display will not produce the owed frame.
  static void fallBackToTimer(const std::weak_ptr<Shared>& weak) {
    const auto shared = weak.lock();
    if (!shared) return;
    shared->postToOwner([weak]() {
      const auto owner = weak.lock();
      if (owner && owner->alive.load() && owner->wanted.load() && owner->clock != nullptr) {
        owner->clock->startTimer(kFallbackInterval);
      }
    });
  }
};

QtFrameClock::QtFrameClock(Tick tick, Post postToOwner, Post postToGui)
    : shared_(std::make_shared<Shared>()), timer_(std::make_unique<QTimer>()) {
  shared_->tick = std::move(tick);
  shared_->postToOwner = std::move(postToOwner);
  shared_->postToGui = std::move(postToGui);
  shared_->clock = this;
  timer_->setSingleShot(true);
  timer_->setTimerType(Qt::PreciseTimer);
  QObject::connect(timer_.get(), &QTimer::timeout, timer_.get(), [this]() { onTimer(); });
}

QtFrameClock::~QtFrameClock() {
  close();
  shared_->clock = nullptr;
}

double QtFrameClock::now() noexcept {
  // NativePerformance::now() returns HighResTimeStamp::now() too, so a frame
  // timestamp compares directly with performance.now() in JavaScript.
  return facebook::react::HighResTimeStamp::now().toDOMHighResTimeStamp();
}

void QtFrameClock::startTimer(std::chrono::milliseconds interval) {
  timer_->start(interval);
}

void QtFrameClock::request() {
  Shared& shared = *shared_;
  if (!shared.alive.load() || shared.wanted.exchange(true)) {
    return;
  }
  const bool display = shared.hasWindow.load() && shared.windowExposed.load();
  startTimer(display ? kWatchdogInterval : kFallbackInterval);
  if (!shared.hasWindow.load()) {
    return;
  }
  // One dirty-mark per owed tick. A hidden window renders nothing, so the
  // GUI thread checks exposure where it can, and switches the owner to the
  // short timer if it chose the watchdog on a stale hint.
  shared.runOnGui([weak = std::weak_ptr<Shared>(shared_)]() {
    const auto gui = weak.lock();
    if (!gui || !gui->alive.load() || !gui->wanted.load()) return;
    QQuickWindow* window = gui->window.data();
    const bool exposed = window != nullptr && window->isExposed();
    const bool wasExposed = gui->windowExposed.exchange(exposed);
    if (exposed) {
      window->update();
    } else if (wasExposed) {
      Shared::fallBackToTimer(weak);
    }
  });
}

void QtFrameClock::onTimer() {
  if (!shared_->alive.load() || !shared_->wanted.exchange(false)) {
    return;
  }
  const double timestamp = now();
  shared_->tick(timestamp);
}

void QtFrameClock::close() {
  if (!shared_->alive.exchange(false)) {
    return;
  }
  timer_->stop();
  // The signal connections are GUI-thread state. Holding the state strongly
  // keeps it valid until that thread has dropped them.
  shared_->runOnGui([shared = shared_]() {
    QObject::disconnect(shared->frameConnection);
    QObject::disconnect(shared->destroyedConnection);
    shared->window.clear();
    shared->hasWindow.store(false);
  });
}

void QtFrameClock::attachWindow(QQuickWindow* window) {
  Shared& shared = *shared_;
  QObject::disconnect(shared.frameConnection);
  QObject::disconnect(shared.destroyedConnection);
  shared.window = window;
  shared.windowExposed.store(false);
  shared.hasWindow.store(window != nullptr && shared.alive.load());
  if (window == nullptr || !shared.alive.load()) {
    return;
  }
  const std::weak_ptr<Shared> weak = shared_;
  // Direct: afterAnimating is emitted on the GUI thread, between advancing
  // animations and syncing the scene graph. Only the timestamp is taken here;
  // JavaScript runs later on the owner thread, never inside Qt's frame.
  shared.frameConnection = QObject::connect(
      window, &QQuickWindow::afterAnimating, window,
      [weak]() {
        const auto gui = weak.lock();
        if (!gui || !gui->alive.load() || !gui->wanted.exchange(false)) return;
        const double timestamp = now();
        gui->postToOwner([weak, timestamp]() {
          const auto owner = weak.lock();
          if (!owner || !owner->alive.load() || owner->clock == nullptr) return;
          QtFrameClock& clock = *owner->clock;
          // A request made after this frame was taken is still owed; keep its
          // timer running as the watchdog for the next frame.
          if (!owner->wanted.load()) clock.timer_->stop();
          owner->tick(timestamp);
        });
      },
      Qt::DirectConnection);
  shared.destroyedConnection = QObject::connect(window, &QObject::destroyed, [weak]() {
    const auto gui = weak.lock();
    if (!gui) return;
    gui->hasWindow.store(false);
    if (gui->windowExposed.exchange(false) && gui->wanted.load()) {
      Shared::fallBackToTimer(weak);
    }
  });
}

}  // namespace rnqnx::runtime
