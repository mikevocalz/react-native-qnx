/*
 * Host tests for the runtime's robustness contracts: requestAnimationFrame and
 * native Animated paced by display frames, and the failure paths around the
 * host's threads and queues.
 *
 * Every case runs against the real classes: a Hermes runtime inside
 * QtReactHost, Qt's event loop, real threads. Host evidence only (Qt offscreen
 * on Linux or macOS); none of it is QNX VM, Pi 400 or release-board evidence.
 */

#include "react-native-qnx/fabric/QtQuickMountingLayer.h"
#include "react-native-qnx/fabric/ShadowViewMutationAdapter.h"
#include "react-native-qnx/runtime/QtFrameClock.h"
#include "react-native-qnx/runtime/QtReactHost.h"
#include "react-native-qnx/views/QtQuickItemFactory.h"

#include <jsi/jsi.h>

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QMetaObject>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>

#include <cstdlib>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using rnqnx::fabric::QtQuickMountingLayer;
using rnqnx::fabric::ShadowViewMutationAdapter;
using rnqnx::runtime::QtFrameClock;
using rnqnx::runtime::QtReactHost;
using rnqnx::views::QtQuickItemFactory;

constexpr facebook::react::SurfaceId kSurfaceId = 11;

class TestFailure final : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

[[noreturn]] void fail(const char* expression, const char* file, int line,
                       const std::string& detail = {}) {
  std::ostringstream message;
  message << file << ':' << line << ": check failed: " << expression;
  if (!detail.empty()) message << " (" << detail << ')';
  throw TestFailure(message.str());
}

#define EXPECT(expression)                                 \
  do {                                                     \
    if (!(expression)) fail(#expression, __FILE__, __LINE__); \
  } while (false)

#define EXPECT_DETAIL(expression, detail)                            \
  do {                                                               \
    if (!(expression)) fail(#expression, __FILE__, __LINE__, detail); \
  } while (false)

/// A host on a window that is never shown, so it is never exposed: the
/// frame clock follows the window's signals but falls back to its timer.
class HostFixture {
 public:
  explicit HostFixture(QtReactHost::Options options = {})
      : factory_(engine_),
        layer_(factory_, *window_.contentItem(), kSurfaceId),
        adapter_(layer_),
        host_(adapter_, options) {}

  QtReactHost& host() { return host_; }
  QQuickWindow& window() { return window_; }

 private:
  QQmlEngine engine_;
  QQuickWindow window_;
  QtQuickItemFactory factory_;
  QtQuickMountingLayer layer_;
  ShadowViewMutationAdapter adapter_;
  QtReactHost host_;
};

void evaluateOrFail(QtReactHost& host, const std::string& source, const char* url) {
  if (!host.evaluate(source, url)) {
    fail("evaluate", __FILE__, __LINE__, std::string(url) + ": " + host.lastError().toStdString());
  }
}

/// Reads a numeric expression on the thread that owns the runtime.
double number(QtReactHost& host, const std::string& expression) {
  double value = 0;
  host.runOnJsThread([&] {
    auto& runtime = host.runtime();
    const auto result = runtime.evaluateJavaScript(
        std::make_shared<facebook::jsi::StringBuffer>("(" + expression + ")"), "probe.js");
    if (!result.isNumber()) throw TestFailure(expression + " is not a number");
    value = result.getNumber();
  });
  return value;
}

bool pumpUntil(QtReactHost& host, const std::function<bool()>& ready, int timeoutMs = 3000) {
  QElapsedTimer deadline;
  deadline.start();
  while (!ready()) {
    if (deadline.elapsed() > timeoutMs) return false;
    host.pumpEvents();
  }
  return true;
}

void pumpFor(QtReactHost& host, int milliseconds) {
  QElapsedTimer elapsed;
  elapsed.start();
  while (elapsed.elapsed() < milliseconds) host.pumpEvents();
}

constexpr const char* kFrameProbe = R"JS(
  globalThis.frames = [];
  globalThis.record = (name) => (t) => frames.push({name, t, kind: typeof t});
  requestAnimationFrame(record('a'));
  requestAnimationFrame((t) => {
    record('b')(t);
    requestAnimationFrame(record('next'));
  });
  const cancelled = requestAnimationFrame(record('cancelled'));
  cancelAnimationFrame(cancelled);
  requestAnimationFrame(() => cancelAnimationFrame(globalThis.lateHandle));
  globalThis.lateHandle = requestAnimationFrame(record('late-cancelled'));
)JS";

constexpr const char* kFramesHaveNames =
    "frames.map(f => f.name).join() === 'a,b,next' ? 1 : 0";

/// Without an exposed window the clock ticks from its timer. Callbacks still
/// get one shared DOMHighResTimeStamp per frame, nested requests wait for the
/// next frame, and cancellation holds, also for a callback cancelled by an
/// earlier one in the same frame.
void animationFramesFallBackToTimerWithTimestamps() {
  HostFixture fixture;
  auto& host = fixture.host();
  host.installTimers();
  const double before = QtFrameClock::now();
  evaluateOrFail(host, kFrameProbe, "raf-fallback.js");
  EXPECT(pumpUntil(host, [&] { return number(host, "frames.length") >= 3; }));
  const double after = QtFrameClock::now();
  pumpFor(host, 3 * static_cast<int>(QtFrameClock::kFallbackInterval.count()));

  EXPECT(number(host, kFramesHaveNames) == 1);
  EXPECT(number(host, "frames.every(f => f.kind === 'number') ? 1 : 0") == 1);
  const double a = number(host, "frames[0].t");
  const double b = number(host, "frames[1].t");
  const double next = number(host, "frames[2].t");
  EXPECT(a == b);
  EXPECT_DETAIL(before <= a && next <= after, std::to_string(before) + " <= " +
                    std::to_string(a) + ", " + std::to_string(next) + " <= " +
                    std::to_string(after));
  // The nested request was made after frame `a` was sampled and waited a full
  // fallback interval. Qt's precise timers do not fire early; the slack covers
  // millisecond rounding only.
  EXPECT_DETAIL(next - a >= QtFrameClock::kFallbackInterval.count() - 2.0,
                std::to_string(next - a));
}

/// With a window attached, a frame request is answered by the window's
/// afterAnimating signal, with the time sampled at that signal. The signal is
/// emitted by hand so the case measures the route, not display timing; the
/// timer cannot be the source, because the timestamp is taken before any event
/// is pumped and the timer would fire at least 16 ms later.
void animationFramesFollowTheWindowsFrames() {
  HostFixture fixture;
  auto& host = fixture.host();
  host.installTimers();
  evaluateOrFail(host, "globalThis.frames = []; requestAnimationFrame(t => frames.push(t));",
                 "raf-display.js");
  const double before = QtFrameClock::now();
  EXPECT(QMetaObject::invokeMethod(&fixture.window(), "afterAnimating", Qt::DirectConnection));
  const double after = QtFrameClock::now();
  EXPECT(pumpUntil(host, [&] { return number(host, "frames.length") >= 1; }));
  const double timestamp = number(host, "frames[0]");
  EXPECT_DETAIL(before <= timestamp && timestamp <= after,
                std::to_string(before) + " <= " + std::to_string(timestamp) + " <= " +
                    std::to_string(after));
  // The tick is owed once: neither another signal nor the timer adds a call.
  EXPECT(QMetaObject::invokeMethod(&fixture.window(), "afterAnimating", Qt::DirectConnection));
  pumpFor(host, 3 * static_cast<int>(QtFrameClock::kFallbackInterval.count()));
  EXPECT(number(host, "frames.length") == 1);

  // Detached, the window's frames no longer pace the clock.
  host.attachFrameWindow(nullptr);
  evaluateOrFail(host, "requestAnimationFrame(t => frames.push(t));", "raf-detached.js");
  const double detachedSignal = QtFrameClock::now();
  EXPECT(QMetaObject::invokeMethod(&fixture.window(), "afterAnimating", Qt::DirectConnection));
  EXPECT(pumpUntil(host, [&] { return number(host, "frames.length") >= 2; }));
  EXPECT(number(host, "frames[1]") > detachedSignal);
}

/// ADR-0021: the signal is emitted on the GUI thread and the callback runs on
/// the JS thread, reached through the runtime executor's gate.
void animationFramesReachTheJavaScriptThread() {
  HostFixture fixture(QtReactHost::Options{.jsThread = true});
  auto& host = fixture.host();
  host.installTimers();
  evaluateOrFail(host, R"JS(
    globalThis.frames = [];
    requestAnimationFrame(t => frames.push(t));
  )JS", "raf-js-thread.js");
  const double before = QtFrameClock::now();
  EXPECT(QMetaObject::invokeMethod(&fixture.window(), "afterAnimating", Qt::DirectConnection));
  const double after = QtFrameClock::now();
  EXPECT(pumpUntil(host, [&] { return number(host, "frames.length") >= 1; }));
  const double timestamp = number(host, "frames[0]");
  EXPECT(before <= timestamp && timestamp <= after);
}

struct TestCase {
  const char* name;
  void (*run)();
};

}  // namespace

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);

  const std::vector<TestCase> tests{
      {"animationFramesFallBackToTimerWithTimestamps",
       animationFramesFallBackToTimerWithTimestamps},
      {"animationFramesFollowTheWindowsFrames", animationFramesFollowTheWindowsFrames},
      {"animationFramesReachTheJavaScriptThread", animationFramesReachTheJavaScriptThread},
  };

  int failed = 0;
  for (const auto& test : tests) {
    try {
      test.run();
      std::cout << "[PASS] " << test.name << std::endl;
    } catch (const std::exception& error) {
      ++failed;
      std::cerr << "[FAIL] " << test.name << ": " << error.what() << std::endl;
    } catch (...) {
      ++failed;
      std::cerr << "[FAIL] " << test.name << ": unknown exception" << std::endl;
    }
  }
  if (failed != 0) {
    std::cerr << failed << " runtime robustness test(s) failed.\n";
    return EXIT_FAILURE;
  }
  std::cout << "RNQNX_RUNTIME_ROBUSTNESS_OK " << tests.size() << " cases\n";
  return EXIT_SUCCESS;
}
