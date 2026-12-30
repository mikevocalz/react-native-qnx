#pragma once

#include "react-native-qnx/fabric/ShadowViewMutationAdapter.h"
#include "react-native-qnx/runtime/QnxExceptionsManager.h"
#include "react-native-qnx/runtime/QtJsThread.h"
#include "react-native-qnx/runtime/QtRuntimeTaskQueue.h"

#include <react/renderer/core/EventBeat.h>
#include <react/renderer/scheduler/Scheduler.h>
#include <react/renderer/scheduler/SchedulerDelegate.h>
#include <react/renderer/scheduler/SurfaceHandler.h>
#include <react/renderer/runtimescheduler/RuntimeScheduler.h>
#include <react/utils/ContextContainer.h>
#include <react/renderer/componentregistry/ComponentDescriptorProvider.h>

#include <ReactCommon/CallInvoker.h>
#include <ReactCommon/TurboModule.h>
#include <folly/dynamic.h>
#include <jsi/jsi.h>

#include <QObject>
#include <QString>

class QQuickWindow;

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace rnqnx::runtime {

/// Drives React Native's event beat from the Qt event loop.
///
/// React Native ships no generic implementation: the only two are Android's
/// Choreographer beat and Apple's CFRunLoop observer. The contract
/// (react/renderer/core/EventBeat.h:88-113) is that `request()` asks the host
/// platform for a tick and the platform later calls `induce()`, which forwards
/// the beat callback to the JavaScript thread through the RuntimeScheduler.
class QtEventBeat final : public facebook::react::EventBeat {
 public:
  QtEventBeat(
      std::shared_ptr<OwnerBox> ownerBox,
      facebook::react::RuntimeScheduler& runtimeScheduler);

  void request() const override;

 private:
  /// The receiver for queued beats. Owning it here is what bounds a posted
  /// `induce()` to this beat's lifetime; see request().
  std::unique_ptr<QueuedCallTarget> context_{std::make_unique<QueuedCallTarget>()};
};

/// Applies mount transactions to Qt Quick items.
///
/// Mounting happens in `schedulerShouldRenderTransactions`, not in
/// `schedulerDidFinishTransaction`. The latter fires synchronously on the commit
/// thread for every transaction (Scheduler.cpp:311) and Apple treats it as a
/// no-op; the former is dispatched through the RuntimeScheduler's rendering
/// update (Scheduler.cpp:322-332), which is where a platform is meant to mount.
///
/// The hooks this platform does not implement yet are explicit no-ops with a
/// recorded reason rather than silent stubs. None of them can be omitted:
/// SchedulerDelegate declares thirteen pure virtuals.
class QtSchedulerDelegate final : public facebook::react::SchedulerDelegate {
 public:
  /// `ownerThread` is the thread that may touch Qt items: the GUI thread. It
  /// defaults to the constructing thread, which is the GUI thread unless the
  /// host runs JavaScript on its own thread (ADR-0021), where the delegate is
  /// constructed on the JS thread and must be told which thread is the GUI one.
  explicit QtSchedulerDelegate(
      fabric::ShadowViewMutationAdapter& adapter,
      std::thread::id ownerThread = std::this_thread::get_id());

  /// Borrowed, with the same lifetime rule as the adapter's: it must outlive
  /// every transaction, including the empty-tree commit that stopping a surface
  /// produces during teardown.
  void setTouchDispatcher(fabric::QtTouchDispatcher* dispatcher);
#if RNQNX_ENABLE_QT_RNSVG
  /// Forwards this host's optional, runtime-free native SVG event interest.
  void setSvgLayoutNativeEventInterest(std::function<bool(facebook::react::Tag)> interest);
#endif

  /// Hands work to the owner thread. Library code that commits to the shadow
  /// tree from another thread (the UI-worklet thread) triggers mounting and
  /// synchronous prop updates there; Qt items may only change on the owner
  /// thread, so those callbacks are re-posted through this function. Unset
  /// (the default), a callback from a foreign thread is a programming error.
  using OwnerPoster = std::function<void(std::function<void()>)>;
  void setOwnerPoster(OwnerPoster poster);

  using MountReporter = std::function<void(facebook::react::SurfaceId)>;
  void setMountReporter(MountReporter reporter);
#if RNQNX_ENABLE_FRAME_TRACE
  /// Records Fabric commit/layout/diff (React Native's telemetry) and mount
  /// spans per transaction. Set once, before the first transaction.
  void setTrace(std::shared_ptr<RuntimeTrace> trace);
#endif

  /// Failures from the most recent mount, empty when everything applied.
  const std::vector<fabric::MutationFailure>& lastFailures() const;

  /// How many transactions have been mounted, for tests that need to know a
  /// transaction actually arrived rather than that the tree happens to match.
  int mountedTransactionCount() const;

  void schedulerDidFinishTransaction(
      const std::shared_ptr<const facebook::react::MountingCoordinator>&
          mountingCoordinator) override;
  void schedulerShouldRenderTransactions(
      const std::shared_ptr<const facebook::react::MountingCoordinator>&
          mountingCoordinator) override;
  void schedulerShouldMergeReactRevision(
      facebook::react::SurfaceId surfaceId) override;
  void schedulerDidRequestPreliminaryViewAllocation(
      const facebook::react::ShadowNode& shadowNode) override;
  void schedulerDidDispatchCommand(
      const facebook::react::ShadowView& shadowView,
      const std::string& commandName,
      const folly::dynamic& args) override;
  void schedulerDidSendAccessibilityEvent(
      const facebook::react::ShadowView& shadowView,
      const std::string& eventType) override;
  void schedulerDidSetIsJSResponder(
      const facebook::react::ShadowView& shadowView,
      bool isJSResponder,
      bool blockNativeResponder) override;
  void schedulerShouldSynchronouslyUpdateViewOnUIThread(
      facebook::react::Tag tag,
      const folly::dynamic& props) override;
  void schedulerDidUpdateShadowTree(
      const std::unordered_map<facebook::react::Tag, folly::dynamic>& tagToProps)
      override;
  void schedulerDidCaptureViewSnapshot(
      facebook::react::Tag tag,
      facebook::react::SurfaceId surfaceId) override;
  void schedulerDidSetViewSnapshot(
      facebook::react::Tag sourceTag,
      facebook::react::Tag targetTag,
      facebook::react::SurfaceId surfaceId) override;
  void schedulerDidClearPendingSnapshots() override;

 private:
  fabric::ShadowViewMutationAdapter& adapter_;
  /// True when called on the owner thread. Otherwise `work` has been posted to
  /// the owner and the caller must return.
  bool onOwnerOrPost(std::function<void()> work);

  const std::thread::id owner_;
  OwnerPoster ownerPoster_;
  MountReporter mountReporter_;
  fabric::QtTouchDispatcher* touchDispatcher_{nullptr};
  std::vector<fabric::MutationFailure> lastFailures_;
  int mountedTransactionCount_{0};
#if RNQNX_ENABLE_FRAME_TRACE
  std::shared_ptr<RuntimeTrace> trace_;
#endif
};

/// Registers the component descriptors this platform can mount.
///
/// React Native declares `getDefaultComponentRegistryFactory()`
/// (componentregistry/ComponentDescriptorFactory.h:29) and never defines it
/// anywhere in the package, so every platform supplies its own. Unknown
/// components resolve to the unimplemented-native-view descriptor rather than throwing
/// `std::invalid_argument` out of ComponentDescriptorRegistry::at.
/// The component names this platform registers. One list, shared by the
/// registry factory and the JavaScript component predicate so they cannot
/// drift apart.
std::vector<std::string> registeredComponentNames();

facebook::react::ComponentRegistryFactory makeComponentRegistryFactory();

/// Owns a Hermes runtime and the React Native scheduler wired to Qt Quick.
///
/// This is the layer React Native has no generic implementation of: the package
/// ships `react/runtime/platform/ios` and nothing else, so the host wiring is
/// ours. By default JavaScript runs on the thread that constructs this object.
/// With `Options::jsThread` it runs on a thread this object owns, and the
/// constructing thread stays the GUI thread (ADR-0021).
///
/// In JS-thread mode the public calls fall into three groups.
/// - Awaited: they run on the JS thread and the caller waits, then mounts they
///   caused are applied before the call returns. Those are `evaluate`,
///   `startSurface`, `stopSurface`, `commit`, the `install*` calls,
///   `registerTurboModule`, `addTeardownHook`, `setTurboModuleProvider`,
///   `lastError`, `javaScriptErrors` and `hasFabricUIManager`.
///   They block the GUI thread for as long as JavaScript is busy, so start-up
///   and teardown code may use them and input handlers must not.
/// - Posted: `resizeSurface`, `setWindowSize` and `callFunctionOnModule` queue
///   the work and return.
/// - Thread-bound: `runtime()` returns a reference only the JS thread may use;
///   it terminates the process when called from another thread. Use
///   `runOnJsThread`. `scheduler()` and `delegate()` hand out references to
///   objects the JS thread uses; call only their GUI-owned members from the
///   GUI thread (`delegate().setTouchDispatcher`, `lastFailures`,
///   `mountedTransactionCount`).
/// - Rejected: `setOwnerPoster` throws, because the host installs the poster
///   that moves mounts to the GUI thread.
///
/// A module that needs the GUI thread (AppState) refuses to load in this mode,
/// and `registerTurboModule` factories and teardown hooks run on the JS thread
/// and must not wait on the GUI thread: the destructor holds it.
class QtReactHost {
 public:
  struct Options {
    /// Run Hermes, the RuntimeScheduler and JS timers on a thread the host
    /// owns. Default off: ADR-0021 keeps it opt-in until a device receipt.
    bool jsThread{false};
  };

  QtReactHost(fabric::ShadowViewMutationAdapter& adapter);
  QtReactHost(fabric::ShadowViewMutationAdapter& adapter, Options options);
#if RNQNX_ENABLE_FRAME_TRACE
  /// Native diagnostics only. Caller retains the session through host teardown,
  /// then freezes/exports it outside runtime callbacks.
  QtReactHost(fabric::ShadowViewMutationAdapter& adapter,
              std::shared_ptr<RuntimeTrace> trace);
  QtReactHost(fabric::ShadowViewMutationAdapter& adapter,
              std::shared_ptr<RuntimeTrace> trace, Options options);
#endif
  /// Must run on the thread that constructed the host.
  ~QtReactHost();

  QtReactHost(const QtReactHost&) = delete;
  QtReactHost& operator=(const QtReactHost&) = delete;
  QtReactHost(QtReactHost&&) = delete;
  QtReactHost& operator=(QtReactHost&&) = delete;

  /// True when JavaScript runs on the host's own thread.
  bool jsThreadEnabled() const noexcept;
  /// True on the thread that owns the runtime: the JS thread in JS-thread
  /// mode, otherwise the constructing thread.
  bool onJsThread() const noexcept;
  /// True when the calling thread is inside this host's JavaScript: a bundle
  /// being evaluated, a task, a timer, an event handler, or a native callback
  /// that entered the runtime through taskQueue(). With several hosts on one
  /// thread it is true for the innermost one only. Native code that JavaScript
  /// constructs without being handed a runtime (a Nitro HybridObject) uses it
  /// to find the host that is calling.
  bool isRunningJavaScript() const noexcept;
  /// Runs the promise continuations that are queued, as this host's
  /// JavaScript: isRunningJavaScript() is true while they run, which a direct
  /// `runtime().drainMicrotasks()` does not give them.
  void drainMicrotasks();
  /// Runs `work` on the thread that owns the runtime and waits. Inline when
  /// already there or when JavaScript shares the GUI thread. Mounts the work
  /// caused are applied before this returns.
  void runOnJsThread(const std::function<void()>& work);
  /// Queues `work` on the JS thread and returns. Inline in the single-thread
  /// mode, where there is nothing to queue to.
  void postToJsThread(std::function<void()> work);

  /// The Hermes runtime. In JS-thread mode only the JS thread may use it.
  facebook::jsi::Runtime& runtime();
  /// Shared native completion route; closes before the host's Hermes teardown.
  std::shared_ptr<QtRuntimeTaskQueue> taskQueue() const;
  facebook::react::Scheduler& scheduler();
  QtSchedulerDelegate& delegate();

  /// Evaluates JavaScript on the runtime. Returns false and fills
  /// `lastError()` when the script throws. Must be called on the owning
  /// thread at an idle JS boundary; reentrant evaluation returns false.
  /// Copies `source` once into a buffer; for a bundle on disk use the buffer
  /// overload with `QtMappedFileBuffer`.
  bool evaluate(const std::string& source, const std::string& sourceUrl);

  /// Evaluates a script held in `script`, JavaScript source or Hermes
  /// bytecode, without copying it first (Hermes still copies source that is
  /// not zero-terminated before compiling). Same contract as the string
  /// overload; a null `script` returns false. The runtime may keep `script`
  /// (Hermes runs bytecode in place), so it must stay valid for as long as
  /// the runtime holds it, which a shared buffer guarantees.
  bool evaluate(std::shared_ptr<const facebook::jsi::Buffer> script, std::string sourceUrl);

  /// True when `global.nativeFabricUIManager` is installed, which is what
  /// proves the UIManagerBinding reached the runtime.
  bool hasFabricUIManager();

  /// Installs the predicate JavaScript view configs use to ask whether a native
  /// component exists
  /// (componentregistry/native/NativeComponentRegistryBinding.h:26). React
  /// Native ships this only for Android and Apple. Names are normalised through
  /// `componentNameByReactViewName` first, because JavaScript asks for `RCTView`
  /// where the registry holds `View`.
  void installComponentProvider();

  /// Installs the TurboModule binding React Native's own JavaScript needs.
  ///
  /// This is the "minimal internal adapter" ADR-0004 sanctions, not a move to
  /// TurboModules: application-facing APIs are Nitro HybridObjects. React
  /// Native's core JavaScript calls `TurboModuleRegistry.getEnforcing` for its
  /// own modules, and nothing else can answer that registry.
  ///
  /// The provider delegates to `DefaultTurboModules::getTurboModule`, which
  /// returns React Native's own generic C++ modules — real implementations
  /// backed by the platform runtime, not stubs. Anything it does not cover
  /// returns nullptr so `getEnforcing` fails with the module's name, which
  /// ADR-0004 requires over empty TurboModules that silence the error.
  void installTurboModuleBinding();

  /// Factory for a TurboModule that a platform library (not React Native core)
  /// needs under a fixed name, such as react-native-worklets' `WorkletsModule`.
  /// The argument is the host's CallInvoker for the module's JS-side calls.
  using TurboModuleFactory =
      std::function<std::shared_ptr<facebook::react::TurboModule>(
          std::shared_ptr<facebook::react::CallInvoker>)>;

  /// Adds a Fabric component descriptor (and the component's name) to the set
  /// every host creates. Process-wide, because React Native keeps its provider
  /// registry in a function-local static; call before the first QtReactHost is
  /// constructed. Duplicate names throw. Mapping the component to a Qt Quick
  /// type is separate (`ShadowViewMutationAdapter::mapComponent`).
  static void addComponentDescriptorProvider(
      std::string name, facebook::react::ComponentDescriptorProvider provider);

  /// Registers `factory` for `name`. Must be called before
  /// `installTurboModuleBinding()`. Registered names win over the built-in
  /// table, so a library cannot be shadowed by a stub; a duplicate name throws.
  void registerTurboModule(std::string name, TurboModuleFactory factory);

  /// Deep-link input for Linking (the built-in LinkingManager module).
  /// `setInitialURL` sets what Linking.getInitialURL() resolves: the URL the
  /// app was launched with. Call it before JavaScript reads it.
  /// `deliverURL` hands a URL to the running app as a Linking `url` event; it
  /// may be called from any thread, and URLs that arrive before JavaScript
  /// listens are kept until it does. Both ignore a URL that
  /// `isAcceptableLinkURL` (QnxLinkingModule.h) rejects; `deliverURL` then
  /// returns false.
  void setInitialURL(std::optional<std::string> url);
  bool deliverURL(const std::string& url);

  /// Runs `hook` once, on the owner thread, while Hermes and the scheduler are
  /// still alive: after every surface has stopped and before the JavaScript
  /// task queue closes. Hooks run in reverse registration order. Libraries that
  /// own threads or runtimes use this to stop them before the host's runtime
  /// is destroyed.
  void addTeardownHook(std::function<void()> hook);

  /// See `QtSchedulerDelegate::setOwnerPoster`.
  void setOwnerPoster(QtSchedulerDelegate::OwnerPoster poster);
  /// Supplies extra TurboModules, asked before the platform's own. Returning
  /// nullptr falls through to the built-in modules. Set it before
  /// installTurboModuleBinding(); the development client uses it for
  /// DevSettings, DevLoadingView and LogBox.
  using TurboModuleProvider =
      std::function<std::shared_ptr<facebook::react::TurboModule>(
          const std::string& name,
          const std::shared_ptr<facebook::react::CallInvoker>& jsInvoker)>;
  void setTurboModuleProvider(TurboModuleProvider provider);

  /// Calls `method` on a module JavaScript registered with
  /// registerCallableModule (HMRClient, RCTDeviceEventEmitter, ...), the
  /// native-to-JavaScript direction ReactInstance::callFunctionOnModule covers
  /// on Android and iOS. Runs as a RuntimeScheduler task; an unknown module or
  /// method is reported like any other task error, unless `ifRegistered` is
  /// set: then a module nobody registered means nobody listens, and the call
  /// does nothing.
  void callFunctionOnModule(
      const std::string& moduleName,
      const std::string& methodName,
      folly::dynamic args,
      bool ifRegistered = false);

  /// Installs `globalThis.globalEvalWithSourceUrl(source, url)`. Metro's HMR
  /// client evaluates each hot update through it so stack traces name the
  /// edited file. Needs a Hermes build that can compile source (not the lean
  /// VM); development builds only.
  void installGlobalEvalWithSourceUrl();

  /// How many reports `javaScriptErrors` keeps. Older ones are dropped.
  static constexpr std::size_t kMaxRetainedJavaScriptErrors = 100;

  /// Errors JavaScript has reported through ExceptionsManager or that escaped
  /// a scheduler task, oldest first: the newest `kMaxRetainedJavaScriptErrors`
  /// of them. Every report is also logged when it arrives (`[js fatal]`,
  /// `[js error]`, `[js task error]`). In JS-thread mode this is a snapshot
  /// taken at the call; the reference stays valid until the next call, and two
  /// threads must not call it at once.
  const std::vector<JavaScriptError>& javaScriptErrors() const;

  /// Installs `globalThis.__RNQNX_PLATFORM_CONSTANTS`, which the platform
  /// package's `Platform.js` reads. Values are real: the OS name and version
  /// come from the running system, not from a placeholder, and the platform
  /// module throws rather than inventing them if this was never called.
  void installPlatformConstants();

  /// Installs the timer functions JavaScript expects from its host. Hermes is a
  /// JavaScript engine, not a runtime: `setTimeout` and friends are the host's
  /// job, and React needs them. These are backed by `QTimer`, so they fire on
  /// the Qt event loop — which means they only fire when that loop is running.
  ///
  /// `requestAnimationFrame` is not a timer: its callbacks run at the next
  /// display frame with that frame's DOMHighResTimeStamp (the
  /// `performance.now()` time base), the same frames that step native Animated.
  /// See `attachFrameWindow`.
  void installTimers();

  /// GUI thread. Paces `requestAnimationFrame` and native Animated with
  /// `window`'s frames (`QQuickWindow::afterAnimating`). The constructor
  /// attaches the window that holds the adapter's root item, if it has one;
  /// call this when the root item moves to another window. With no window, or
  /// while the window is not exposed, frames come from a 16 ms timer instead
  /// (see `QtFrameClock`). nullptr detaches.
  void attachFrameWindow(QQuickWindow* window);

  /// Runs pending Qt events, so timers scheduled by JavaScript can fire in a
  /// context with no running event loop, such as a test.
  void pumpEvents();

  /// Whether a component name resolves after normalisation. Exposed so a test
  /// can assert the predicate directly rather than only through JavaScript.
  bool hasComponent(const std::string& componentName) const;

  /// Starts a surface with no JavaScript module attached. React Native calls
  /// this an empty surface (SurfaceHandler.cpp:72); it exists so a platform can
  /// prove its mounting path before a bundle is involved.
  ///
  /// Stopping any surface still calls into JavaScript:
  /// `UIManager::stopSurface` runs `AppRegistryBinding::stopSurface`
  /// unconditionally (UIManager.cpp:292-294), which throws unless
  /// `global.RN$stopSurface` exists (AppRegistryBinding.cpp). An empty surface
  /// has no React app to tear down, so this installs a no-op for it. A real
  /// bundle overwrites the global with React's own implementation
  /// (Libraries/Renderer/shims/ReactFabric.js:27), and this shim goes away with
  /// the first real bundle.
  void startEmptySurface(
      facebook::react::SurfaceId surfaceId,
      float width,
      float height);

  /// Starts a surface backed by a registered JavaScript component. This is the
  /// path a real app takes: `UIManager::startSurface` hops the runtime executor
  /// and calls `AppRegistryBinding::startSurface`, which invokes
  /// `global.RN$AppRegistry.runApplication` (AppRegistryBinding.cpp:14-40). The
  /// bundle must already be evaluated.
  void startSurface(
      facebook::react::SurfaceId surfaceId,
      const std::string& moduleName,
      float width,
      float height);
  /// Same, with `initialProps` as the root component's props (an object;
  /// `runApplication` passes them to the component registered as
  /// `moduleName`).
  void startSurface(
      facebook::react::SurfaceId surfaceId,
      const std::string& moduleName,
      float width,
      float height,
      folly::dynamic initialProps);
  void stopSurface(facebook::react::SurfaceId surfaceId);
  /// Lays a running surface out at a new size, for a window that was resized,
  /// maximized or restored. React sees it as a new layout of the root view
  /// (onLayout fires); nothing remounts. Unknown surfaces are ignored.
  void resizeSurface(facebook::react::SurfaceId surfaceId, float width, float height);

  /// Tells JavaScript the size of the app's window, the way React Native's own
  /// hosts do: `Dimensions` and `useWindowDimensions` read it, and react-navigation
  /// sizes headers and drawers from it. DeviceInfo's constants hold only the
  /// screen, so without this call a window that is smaller than the screen, or
  /// resized later, reports the screen's size forever. Call it once the
  /// surface exists and again on every resize; a repeated size is not re-sent.
  void setWindowSize(float width, float height, float scale);

  /// Commits `children` as the surface root's children through the UIManager's
  /// shadow tree, which is the same path a React commit takes.
  bool commit(
      facebook::react::SurfaceId surfaceId,
      const std::vector<std::shared_ptr<const facebook::react::ShadowNode>>&
          children);

  const std::shared_ptr<const facebook::react::ContextContainer>&
  contextContainer() const;

  QString lastError() const;

 private:
  class Impl;
  template <class F>
  auto onJs(F&& work) -> decltype(work());
  void dispatchToJs(std::function<void()> work);
  void flushMounts();
  void setGuiOwnerPoster();
  std::function<void(std::function<void()>)> guiPoster() const;
  void applyWindowSize(float width, float height, float scale, double screenWidth,
                       double screenHeight);

  // Declaration order is destruction order in reverse: the GUI context must
  // outlive the thread and the runtime, because mounts queued by the runtime
  // are dropped with it.
  std::thread::id guiThread_;
  std::unique_ptr<QueuedCallTarget> guiContext_;
  std::unique_ptr<QtJsThread> jsThread_;
  std::unique_ptr<Impl> impl_;
  mutable std::vector<JavaScriptError> errorSnapshot_;
};

}  // namespace rnqnx::runtime
