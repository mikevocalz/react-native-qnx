/*
 * Host tests for the runtime's robustness contracts: requestAnimationFrame and
 * native Animated paced by display frames, and the failure paths around the
 * host's threads and queues.
 *
 * Every case runs against the real classes: a Hermes runtime inside
 * QtReactHost, Qt's event loop, real threads. Host evidence only (Qt offscreen
 * on Linux or macOS); none of it is QNX VM, Pi 400 or release-board evidence.
 */

#include "react-native-qnx/runtime/CrashReporting.h"
#include "react-native-qnx/fabric/QtQuickMountingLayer.h"
#include "react-native-qnx/fabric/ShadowViewMutationAdapter.h"
#include "react-native-qnx/runtime/QtFrameClock.h"
#include "react-native-qnx/runtime/QtJsThread.h"
#include "react-native-qnx/runtime/QtMappedFileBuffer.h"
#include "react-native-qnx/runtime/QtReactHost.h"
#include "react-native-qnx/runtime/QtRuntimeTaskQueue.h"
#include "react-native-qnx/runtime/QueuedCallTarget.h"
#include "react-native-qnx/views/QtQuickItemFactory.h"
#include "react-native-qnx/worklets/QtUiThread.h"

#include <jsi/jsi.h>

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QDebug>
#include <QGuiApplication>
#include <QMetaObject>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QThread>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <future>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include <sys/wait.h>
#include <unistd.h>

namespace {

using rnqnx::fabric::QtQuickMountingLayer;
using rnqnx::fabric::ShadowViewMutationAdapter;
using rnqnx::runtime::QtFrameClock;
using rnqnx::runtime::QtJsThread;
using rnqnx::runtime::QtMappedFileBuffer;
using rnqnx::runtime::QtReactHost;
using rnqnx::runtime::QtRuntimeTaskQueue;
using rnqnx::runtime::QueuedCallTarget;
using namespace std::chrono_literals;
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

bool pumpEventsUntil(const std::function<bool()>& ready, int timeoutMs = 5000) {
  QElapsedTimer deadline;
  deadline.start();
  while (!ready()) {
    if (deadline.elapsed() > timeoutMs) return false;
    QCoreApplication::processEvents();
  }
  return true;
}

/// Burns wall-clock time on purpose: the case is about how long tasks run.
void busyFor(std::chrono::milliseconds duration) {
  const auto end = std::chrono::steady_clock::now() + duration;
  while (std::chrono::steady_clock::now() < end) {
  }
}

/// One wakeup runs for kDrainBudget at most, then yields: an event posted
/// after the whole list runs before the list finishes, and the list keeps its
/// order. close() is not budgeted and drains the rest at once.
void taskQueueDrainYieldsToTheEventLoop() {
  constexpr int kTasks = 12;
  static constexpr auto kTaskCost = 3ms;
  static_assert(kTasks * kTaskCost > 2 * QtRuntimeTaskQueue::kDrainBudget);
  std::vector<std::string> order;
  auto queue = std::make_shared<QtRuntimeTaskQueue>(
      [](QtRuntimeTaskQueue::Task task) { task(); }, [] {}, [] {});
  for (int i = 0; i < kTasks; ++i) {
    queue->post([&order, i] {
      busyFor(kTaskCost);
      order.push_back("task" + std::to_string(i));
    });
  }
  QObject other;
  QMetaObject::invokeMethod(&other, [&order] { order.push_back("other"); }, Qt::QueuedConnection);
  EXPECT(pumpEventsUntil([&] { return order.size() == static_cast<size_t>(kTasks + 1); }));
  const auto otherAt = std::find(order.begin(), order.end(), "other") - order.begin();
  EXPECT_DETAIL(otherAt > 0 && otherAt < kTasks, "other ran at " + std::to_string(otherAt));
  order.erase(order.begin() + otherAt);
  for (int i = 0; i < kTasks; ++i) EXPECT(order[static_cast<size_t>(i)] == "task" + std::to_string(i));

  order.clear();
  for (int i = 0; i < kTasks; ++i) {
    queue->post([&order, i] {
      busyFor(kTaskCost);
      order.push_back("task" + std::to_string(i));
    });
  }
  queue->close();
  EXPECT(order.size() == static_cast<size_t>(kTasks));
}

/// A task that throws out of the executor is logged by the wakeup's event
/// handler, and the tasks behind it still run. Before, the queue kept its
/// "wakeup pending" mark with no wakeup queued, so it never ran again.
void taskQueueKeepsRunningAfterATaskThrows() {
  bool ranAfter = false;
  auto queue = std::make_shared<QtRuntimeTaskQueue>(
      [](QtRuntimeTaskQueue::Task task) { task(); }, [] {}, [] {});
  queue->post([] { throw std::runtime_error("task-boom"); });
  queue->post([&ranAfter] { ranAfter = true; });
  EXPECT(pumpEventsUntil([&] { return ranAfter; }));
  queue->close();
}

std::string throwingJob(const std::string& tag) {
  return "HermesInternal.enqueueJob(() => { throw new Error('" + tag + "'); });";
}

/// The host keeps the newest kMaxRetainedJavaScriptErrors reports, oldest
/// first, and drops older ones instead of growing without bound.
void javaScriptErrorsKeepOnlyTheNewest() {
  HostFixture fixture;
  auto& host = fixture.host();
  constexpr std::size_t kCap = QtReactHost::kMaxRetainedJavaScriptErrors;
  constexpr std::size_t kTotal = kCap + 25;
  for (std::size_t i = 0; i < kTotal; ++i) {
    EXPECT(!host.evaluate(throwingJob("boom-" + std::to_string(i) + "-end"), "error-cap.js"));
  }
  const auto& errors = host.javaScriptErrors();
  EXPECT_DETAIL(errors.size() == kCap, std::to_string(errors.size()));
  EXPECT_DETAIL(errors.front().message.find("boom-25-end") != std::string::npos,
                errors.front().message);
  EXPECT_DETAIL(errors.back().message.find("boom-" + std::to_string(kTotal - 1) + "-end") !=
                    std::string::npos,
                errors.back().message);
  // The host still recovers after the cap is reached.
  EXPECT(host.evaluate("1 + 1", "error-cap-recovery.js"));
}

/// Once the list is full, a task error that JavaScript's ErrorUtils already
/// reported through ExceptionsManager is not recorded a second time. The host
/// tells the two apart by a running count; the list's size stops changing at
/// the cap and cannot.
void javaScriptErrorsAtTheCapAreNotRecordedTwice() {
  HostFixture fixture;
  auto& host = fixture.host();
  host.installTurboModuleBinding();
  evaluateOrFail(host, R"JS(
    globalThis.ErrorUtils = {
      reportError() {},
      reportFatalError(error) {
        nativeModuleProxy.ExceptionsManager.reportException(
            {message: 'reported:' + error.message, isFatal: true, stack: []});
      },
    };
  )JS", "error-utils.js");
  constexpr std::size_t kCap = QtReactHost::kMaxRetainedJavaScriptErrors;
  for (std::size_t i = 0; i < kCap + 10; ++i) {
    EXPECT(!host.evaluate(throwingJob("hooked-" + std::to_string(i)), "error-hooked.js"));
  }
  const auto& errors = host.javaScriptErrors();
  EXPECT(errors.size() == kCap);
  for (const auto& error : errors) {
    EXPECT_DETAIL(error.message.rfind("reported:", 0) == 0, error.message);
  }
}

/// Collects Qt warnings while alive, then restores the previous handler.
class WarningCapture {
 public:
  WarningCapture() : previous_(qInstallMessageHandler(&WarningCapture::handle)) { active_ = this; }
  ~WarningCapture() {
    qInstallMessageHandler(previous_);
    active_ = nullptr;
  }
  WarningCapture(const WarningCapture&) = delete;
  WarningCapture& operator=(const WarningCapture&) = delete;

  bool contains(const std::string& text) const {
    return std::any_of(messages_.begin(), messages_.end(),
                       [&](const std::string& message) { return message.find(text) != std::string::npos; });
  }

 private:
  static void handle(QtMsgType type, const QMessageLogContext& context, const QString& message) {
    if (active_ != nullptr && type == QtWarningMsg) active_->messages_.push_back(message.toStdString());
    if (active_ != nullptr && active_->previous_ != nullptr) active_->previous_(type, context, message);
  }

  static inline WarningCapture* active_{nullptr};
  QtMessageHandler previous_;
  std::vector<std::string> messages_;
};

/// Work that throws inside a queued call is reported and does not end the
/// process or stop the work queued behind it.
void queuedWorkThatThrowsIsReported() {
  WarningCapture warnings;
  QueuedCallTarget target;
  bool ranAfter = false;
  target.postCall([] { throw std::runtime_error("queued-boom"); });
  target.postCall([] { throw 42; });
  target.postCall([&ranAfter] { ranAfter = true; });
  EXPECT(pumpEventsUntil([&] { return ranAfter; }));
  EXPECT(warnings.contains("queued-boom"));
  EXPECT(warnings.contains("non-standard exception"));
}

/// A call queued behind running work when close() begins must return (its
/// queued closure is dropped and wakes it), and calls and posts made after
/// close() fail at once. Before the closed state, such a call waited forever
/// on a closure that the stopped thread would never run (ADR-0021).
void jsThreadCallsDuringShutdownFailInsteadOfWaiting() {
  QtJsThread thread;
  bool ran = false;
  thread.call([&ran] { ran = true; });
  EXPECT(ran);

  std::promise<void> blockerEntered;
  thread.post([&] {
    blockerEntered.set_value();
    // Hold the loop until close() has begun, then end it here, so the loop
    // exits before it reaches anything queued behind this job.
    while (!thread.isClosed()) std::this_thread::yield();
    QThread::currentThread()->quit();
  });
  EXPECT(blockerEntered.get_future().wait_for(5s) == std::future_status::ready);

  std::promise<void> racerStarted;
  auto racer = std::async(std::launch::async, [&]() -> std::string {
    racerStarted.set_value();
    try {
      thread.call([] {});
      return "ran";
    } catch (const std::runtime_error& error) {
      return error.what();
    }
  });
  racerStarted.get_future().wait();
  // Gives the racer time to queue its call behind the blocker. Either order
  // is a valid outcome below; only waiting forever is not.
  std::this_thread::sleep_for(50ms);
  thread.close();
  if (racer.wait_for(5s) != std::future_status::ready) {
    std::cerr << "[FAIL] jsThreadCallsDuringShutdownFailInsteadOfWaiting: a call racing "
                 "close() never returned\n";
    std::_Exit(EXIT_FAILURE);  // The hung thread cannot be joined.
  }
  const auto outcome = racer.get();
  std::cout << "  racing call: " << outcome << std::endl;
  EXPECT_DETAIL(outcome == "The JavaScript thread stopped before the call ran" ||
                    outcome == "The JavaScript thread is not running",
                outcome);

  bool threwCall = false;
  try {
    thread.call([] {});
  } catch (const std::runtime_error&) {
    threwCall = true;
  }
  EXPECT(threwCall);
  bool threwPost = false;
  try {
    thread.post([] {});
  } catch (const std::runtime_error&) {
    threwPost = true;
  }
  EXPECT(threwPost);
  thread.close();  // Idempotent.
}

void writeFile(const QString& path, const QByteArray& contents) {
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly) || file.write(contents) != contents.size()) {
    throw TestFailure("could not write " + path.toStdString());
  }
}

/// A bundle file reaches Hermes through a mapped buffer, with no host-side
/// string copy, in both threading modes; the source URL still feeds
/// SourceCode. An empty file maps to an empty buffer, a missing one to null
/// with an error, and a null buffer is refused.
void bundlesEvaluateFromAMappedFile() {
  QTemporaryDir dir;
  EXPECT(dir.isValid());
  const QString path = dir.filePath(QStringLiteral("bundle.js"));
  writeFile(path, "globalThis.mappedAnswer = 6 * 7;\n");

  QString error;
  const auto bundle = QtMappedFileBuffer::open(path, &error);
  EXPECT_DETAIL(bundle != nullptr, error.toStdString());
  EXPECT(bundle->isMapped());
  EXPECT(bundle->size() == static_cast<std::size_t>(QFile(path).size()));

  for (const bool jsThread : {false, true}) {
    HostFixture fixture(QtReactHost::Options{.jsThread = jsThread});
    auto& host = fixture.host();
    host.installTurboModuleBinding();
    EXPECT_DETAIL(host.evaluate(bundle, path.toStdString()), host.lastError().toStdString());
    EXPECT(number(host, "globalThis.mappedAnswer") == 42);
    EXPECT(number(host, "nativeModuleProxy.SourceCode.getConstants().scriptURL.startsWith('file://') ? 1 : 0") == 1);
    EXPECT(!host.evaluate(std::shared_ptr<const facebook::jsi::Buffer>{}, "null.js"));
    EXPECT(host.lastError().contains(QStringLiteral("No script")));
  }

  const QString emptyPath = dir.filePath(QStringLiteral("empty.js"));
  writeFile(emptyPath, QByteArray());
  const auto empty = QtMappedFileBuffer::open(emptyPath);
  EXPECT(empty != nullptr && empty->size() == 0);
  error.clear();
  EXPECT(QtMappedFileBuffer::open(dir.filePath(QStringLiteral("missing.js")), &error) == nullptr);
  EXPECT(!error.isEmpty());
}

/// The UI-worklet thread's constructor returns with the thread's id published
/// and its loop accepting posts. It now sleeps on a condition variable until
/// the thread starts instead of spinning on yield(); the contract is the same.
void uiThreadStartsWithItsIdPublished() {
  for (int i = 0; i < 50; ++i) {
    rnqnx::worklets::QtUiThread ui(QStringLiteral("robustness-ui"));
    EXPECT(ui.id() != std::thread::id{});
    EXPECT(ui.id() != std::this_thread::get_id());
    EXPECT(!ui.isCurrent());
    std::promise<std::thread::id> ranOn;
    EXPECT(ui.post([&ranOn] { ranOn.set_value(std::this_thread::get_id()); }));
    auto future = ranOn.get_future();
    EXPECT(future.wait_for(5s) == std::future_status::ready);
    EXPECT(future.get() == ui.id());
  }
}

struct ChildResult {
  std::string stderrText;
  int signal{0};
  int exitCode{-1};
};

/// Runs `body` in a forked child with stderr captured. Only called before the
/// test creates any thread, so the child may allocate and run C++ freely.
ChildResult runChild(void (*body)()) {
  int fds[2];
  if (::pipe(fds) != 0) throw TestFailure("pipe failed");
  const pid_t pid = ::fork();
  if (pid < 0) throw TestFailure("fork failed");
  if (pid == 0) {
    ::close(fds[0]);
    ::dup2(fds[1], STDERR_FILENO);
    ::close(fds[1]);
    body();
    ::_exit(0);
  }
  ::close(fds[1]);
  ChildResult result;
  char buffer[512];
  ssize_t count = 0;
  while ((count = ::read(fds[0], buffer, sizeof(buffer))) > 0) {
    result.stderrText.append(buffer, static_cast<std::size_t>(count));
  }
  ::close(fds[0]);
  int status = 0;
  ::waitpid(pid, &status, 0);
  if (WIFSIGNALED(status)) result.signal = WTERMSIG(status);
  if (WIFEXITED(status)) result.exitCode = WEXITSTATUS(status);
  return result;
}

void terminateWithActiveException() {
  rnqnx::runtime::installCrashReporting();
  rnqnx::runtime::noteJavaScriptError("js-boom\nat second line");
  try {
    throw std::runtime_error("native-boom");
  } catch (...) {
    std::terminate();
  }
}

void raiseSegmentationFault() {
  rnqnx::runtime::installCrashReporting();
  std::raise(SIGSEGV);
}

bool exitedAfterSegmentationFault(const ChildResult& child) {
  // macOS AddressSanitizer can report SIGSEGV and end the child with
  // SIGABRT rather than its normal nonzero exit code.
  const bool sanitizerReportedSegv =
      child.stderrText.find("ERROR: AddressSanitizer: SEGV ") != std::string::npos;
  return child.signal == SIGSEGV || child.exitCode > 0 ||
      (child.signal == SIGABRT && sanitizerReportedSegv);
}

void raiseWithHandlerDisabled() {
  ::setenv(rnqnx::runtime::kDisableCrashHandlerVariable, "1", 1);
  if (rnqnx::runtime::installCrashReporting()) ::_exit(70);
  std::raise(SIGSEGV);
}

/// The terminate handler names the exception and the last JavaScript error on
/// one RNQNX_FATAL line and the process still aborts. The signal handler
/// writes its marker and the signal still ends the process (under a sanitizer,
/// the sanitizer's own handler, which was put back, reports it instead).
/// RNQNX_DISABLE_CRASH_HANDLER=1 installs nothing.
void crashReportingWritesMarkersAndKeepsTheSignal() {
  const auto terminated = runChild(terminateWithActiveException);
  EXPECT_DETAIL(terminated.signal == SIGABRT, terminated.stderrText);
  EXPECT_DETAIL(terminated.stderrText.find(
                    "RNQNX_FATAL terminate: uncaught exception: native-boom; last JavaScript "
                    "error: js-boom at second line\n") != std::string::npos,
                terminated.stderrText);
  EXPECT_DETAIL(terminated.stderrText.find("RNQNX_FATAL signal 6 (SIGABRT)") != std::string::npos,
                terminated.stderrText);

  const auto faulted = runChild(raiseSegmentationFault);
  EXPECT_DETAIL(faulted.stderrText.find("RNQNX_FATAL signal " + std::to_string(SIGSEGV) +
                                        " (SIGSEGV) pid ") != std::string::npos,
                faulted.stderrText);
  EXPECT_DETAIL(exitedAfterSegmentationFault(faulted), faulted.stderrText);

  const auto disabled = runChild(raiseWithHandlerDisabled);
  EXPECT_DETAIL(disabled.exitCode != 70, "installCrashReporting ignored the variable");
  EXPECT_DETAIL(disabled.stderrText.find("RNQNX_FATAL") == std::string::npos, disabled.stderrText);
  EXPECT_DETAIL(exitedAfterSegmentationFault(disabled), disabled.stderrText);

  EXPECT(rnqnx::runtime::terminateReport(nullptr).rfind("RNQNX_FATAL terminate: no active exception", 0) == 0);
}

struct TestCase {
  const char* name;
  void (*run)();
};

}  // namespace

int main(int argc, char** argv) {
  int failed = 0;
  // Forks, so it runs before Qt starts any thread.
  try {
    crashReportingWritesMarkersAndKeepsTheSignal();
    std::cout << "[PASS] crashReportingWritesMarkersAndKeepsTheSignal" << std::endl;
  } catch (const std::exception& error) {
    ++failed;
    std::cerr << "[FAIL] crashReportingWritesMarkersAndKeepsTheSignal: " << error.what() << std::endl;
  }

  QGuiApplication app(argc, argv);

  const std::vector<TestCase> tests{
      {"animationFramesFallBackToTimerWithTimestamps",
       animationFramesFallBackToTimerWithTimestamps},
      {"animationFramesFollowTheWindowsFrames", animationFramesFollowTheWindowsFrames},
      {"animationFramesReachTheJavaScriptThread", animationFramesReachTheJavaScriptThread},
      {"taskQueueDrainYieldsToTheEventLoop", taskQueueDrainYieldsToTheEventLoop},
      {"taskQueueKeepsRunningAfterATaskThrows", taskQueueKeepsRunningAfterATaskThrows},
      {"javaScriptErrorsKeepOnlyTheNewest", javaScriptErrorsKeepOnlyTheNewest},
      {"javaScriptErrorsAtTheCapAreNotRecordedTwice", javaScriptErrorsAtTheCapAreNotRecordedTwice},
      {"queuedWorkThatThrowsIsReported", queuedWorkThatThrowsIsReported},
      {"jsThreadCallsDuringShutdownFailInsteadOfWaiting",
       jsThreadCallsDuringShutdownFailInsteadOfWaiting},
      {"uiThreadStartsWithItsIdPublished", uiThreadStartsWithItsIdPublished},
      {"bundlesEvaluateFromAMappedFile", bundlesEvaluateFromAMappedFile},
  };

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
  std::cout << "RNQNX_RUNTIME_ROBUSTNESS_OK " << tests.size() + 1 << " cases\n";
  return EXIT_SUCCESS;
}
