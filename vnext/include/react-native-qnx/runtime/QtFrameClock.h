#pragma once

#include <chrono>
#include <functional>
#include <memory>

class QQuickWindow;
class QTimer;

namespace rnqnx::runtime {

/// Paces `requestAnimationFrame` and the native Animated loop with the display.
///
/// With an exposed window attached, a request marks the window dirty and the
/// tick is that window's next `QQuickWindow::afterAnimating` signal: emitted on
/// the GUI thread after Qt Quick animations advance and before the scene graph
/// syncs, the phase `worklets::QtFrameBridge` uses for worklet frames. Without
/// a window, or while it is not exposed (headless tests, a hidden window), a
/// single-shot timer of `kFallbackInterval` stands in. While a window is in
/// use a slower watchdog timer is armed as well, so a frame that never renders
/// (the window was hidden after the request) delays a tick, never loses it.
///
/// Requests coalesce: any number of requests before a tick produce one tick.
/// Every tick carries a DOMHighResTimeStamp in the `performance.now()` time base
/// (`facebook::react::HighResTimeStamp`), sampled when the frame began: at the
/// signal on the GUI thread, or when the fallback timer fired.
///
/// Threads. The clock is created, requested, closed and destroyed on the
/// runtime's owner thread (the JS thread in ADR-0021's mode, the GUI thread
/// otherwise), and `tick` runs there. `attachWindow` runs on the GUI thread
/// and must not race `close` or destruction. A display tick reaches the owner
/// through `postToOwner`, which the host routes through its runtime executor's
/// owner-thread gate, so a tick queued during teardown is dropped.
class QtFrameClock final {
 public:
  using Tick = std::function<void(double timestampMs)>;
  using Post = std::function<void(std::function<void()>)>;

  /// About one 60 Hz frame. Used when no exposed window paces the clock.
  static constexpr std::chrono::milliseconds kFallbackInterval{16};
  /// The longest a request waits for a display frame before the timer ticks.
  static constexpr std::chrono::milliseconds kWatchdogInterval{100};

  /// `postToGui` queues work on the GUI thread; leave it empty when the owner
  /// thread is the GUI thread, and it runs inline.
  QtFrameClock(Tick tick, Post postToOwner, Post postToGui);
  ~QtFrameClock();

  QtFrameClock(const QtFrameClock&) = delete;
  QtFrameClock& operator=(const QtFrameClock&) = delete;

  /// Owner thread. Asks for one tick at the next frame.
  void request();

  /// Owner thread. Stops ticking; later requests do nothing. Idempotent.
  void close();

  /// GUI thread. Paces the clock with `window`'s frames; nullptr detaches.
  /// Destroying the window detaches it as well.
  void attachWindow(QQuickWindow* window);

  /// The current time in the `performance.now()` time base, in milliseconds.
  static double now() noexcept;

 private:
  struct Shared;
  void startTimer(std::chrono::milliseconds interval);
  void onTimer();

  std::shared_ptr<Shared> shared_;
  std::unique_ptr<QTimer> timer_;
};

}  // namespace rnqnx::runtime
