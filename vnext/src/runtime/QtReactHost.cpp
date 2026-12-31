#include "react-native-qnx/runtime/QtReactHost.h"

#include <hermes/hermes.h>
#include <hermes/Public/RuntimeConfig.h>

#include <react/renderer/componentregistry/ComponentDescriptorProviderRegistry.h>
#include <react/renderer/componentregistry/componentNameByReactViewName.h>
#include <react/renderer/componentregistry/native/NativeComponentRegistryBinding.h>
#include <react/renderer/components/root/RootComponentDescriptor.h>
#include <react/renderer/components/FBReactNativeSpec/ComponentDescriptors.h>
#include <react/renderer/components/image/ImageComponentDescriptor.h>
#include <react/renderer/components/scrollview/ScrollViewComponentDescriptor.h>
#include <react/renderer/components/iostextinput/TextInputComponentDescriptor.h>
#include <react/renderer/components/switch/iosswitch/react/renderer/components/switch/AppleSwitchComponentDescriptor.h>
#include <react/renderer/components/safeareaview/SafeAreaViewComponentDescriptor.h>
#include <react/renderer/components/modal/ModalHostViewComponentDescriptor.h>
#include <react/renderer/components/text/ParagraphComponentDescriptor.h>
#include <react/renderer/components/text/RawTextComponentDescriptor.h>
#include <react/renderer/components/text/TextComponentDescriptor.h>
#include <react/renderer/components/view/ViewComponentDescriptor.h>
#include "react-native-qnx/fabric/QtExtraComponents.h"
#if RNQNX_ENABLE_QT_SVG
#include <react/renderer/components/RnqnxQtSvg/ComponentDescriptors.h>
#endif
#include <react/renderer/imagemanager/ImageManager.h>
#include <react/renderer/textlayoutmanager/TextLayoutManager.h>
#include <react/renderer/core/ShadowNodeFragment.h>
#include <react/renderer/mounting/MountingCoordinator.h>
#include <react/renderer/mounting/MountingTransaction.h>
#include <react/renderer/mounting/ShadowTree.h>
#include <react/renderer/runtimescheduler/RuntimeSchedulerBinding.h>
#include <react/renderer/runtimescheduler/RuntimeSchedulerCallInvoker.h>
#include <jserrorhandler/ErrorUtils.h>
#include <string_view>
#include <utility>
#include <vector>
#include <ReactCommon/TurboModuleBinding.h>
#include <react/nativemodule/defaults/DefaultTurboModules.h>
#include <react/renderer/scheduler/SchedulerToolbox.h>
#include <react/renderer/uimanager/UIManager.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>
#include <react/renderer/animated/AnimatedModule.h>
#include <react/renderer/animated/NativeAnimatedNodesManagerProvider.h>
#include "react-native-qnx/runtime/CrashReporting.h"
#include "react-native-qnx/runtime/QnxFileReaderModule.h"
#include "react-native-qnx/runtime/QnxLinkingModule.h"
#include "react-native-qnx/runtime/QnxI18nManager.h"
#if RNQNX_ENABLE_ACCESSIBILITY_MANAGER
#include "react-native-qnx/runtime/QnxAccessibilityManagerModule.h"
#endif
#if RNQNX_ENABLE_APP_STATE
#include "react-native-qnx/runtime/QnxAppStateModule.h"
#if RNQNX_ENABLE_APP_STATE
#include "HostWindowState.h"
#include <QCoreApplication>
#include <QGuiApplication>
#endif
#endif
#include "react-native-qnx/runtime/QnxDevSupportModules.h"
#include "react-native-qnx/runtime/QnxImageLoader.h"
#include "react-native-qnx/runtime/QnxSegmentFetcher.h"
#include "react-native-qnx/runtime/QnxWebSocketModule.h"
#include "react-native-qnx/runtime/QtFrameClock.h"
#include "react-native-qnx/runtime/QueuedCallTarget.h"

#include <folly/dynamic.h>
#include <jsi/JSIDynamic.h>

#include <QCoreApplication>
#include <QGuiApplication>
#include <QScreen>
#include <QDebug>
#include <QFileInfo>
#include <QSysInfo>
#include <QTimer>
#include <QUrl>
#include <QMetaObject>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>

#include <algorithm>
#include <map>
#include <stdexcept>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <mutex>
#include <optional>
#include <thread>
#include <type_traits>
#include <exception>
#include <utility>

namespace rnqnx::runtime {
namespace {

using facebook::react::ComponentDescriptorProviderRegistry;
using facebook::react::ContextContainer;
using facebook::react::RootComponentDescriptor;
using facebook::react::RuntimeScheduler;
using facebook::react::Scheduler;
using facebook::react::SchedulerToolbox;
using facebook::react::ShadowNode;
using facebook::react::SurfaceHandler;
using facebook::react::SurfaceId;
using facebook::react::UnimplementedNativeViewComponentDescriptor;
using facebook::react::ViewComponentDescriptor;

#if RNQNX_ENABLE_FRAME_TRACE
/// Copies React Native's own measurements of one transaction into the session
/// and returns the correlation that groups them (0 without a session). They
/// were taken on the commit thread with TelemetryClock, which is
/// std::chrono::steady_clock (react/utils/Telemetry.h); unset points are
/// kTelemetryUndefinedTimePoint and recordSpan skips them.
std::uint64_t recordTransactionTelemetry(RuntimeTrace* trace,
                                         const facebook::react::MountingTransaction& transaction) {
  if (trace == nullptr) return 0;
  const auto correlation = trace->nextId();
  const auto surface = static_cast<std::int64_t>(transaction.getSurfaceId());
  // MountingTransaction::getTelemetry and the TransactionTelemetry getters:
  // react/renderer/mounting/MountingTransaction.h:67 and
  // react/renderer/telemetry/TransactionTelemetry.h:57-71.
  const auto& telemetry = transaction.getTelemetry();
  trace->recordSpan(TraceStage::FabricCommit, correlation, telemetry.getCommitStartTime(),
                    telemetry.getCommitEndTime(), surface);
  trace->recordSpan(TraceStage::FabricLayout, correlation, telemetry.getLayoutStartTime(),
                    telemetry.getLayoutEndTime(), surface,
                    static_cast<std::uint32_t>(std::max(0, telemetry.getAffectedLayoutNodesCount())));
  trace->recordSpan(TraceStage::FabricDiff, correlation, telemetry.getDiffStartTime(),
                    telemetry.getDiffEndTime(), surface);
  return correlation;
}
#endif

}  // namespace

QtEventBeat::QtEventBeat(
    std::shared_ptr<OwnerBox> ownerBox,
    RuntimeScheduler& runtimeScheduler)
    : facebook::react::EventBeat(std::move(ownerBox), runtimeScheduler) {}

void QtEventBeat::request() const {
  EventBeat::request();

  if (QCoreApplication::instance() == nullptr) {
    // Without an event loop there is nothing to schedule against. Inducing
    // immediately keeps a headless test moving instead of hanging.
    induce();
    return;
  }

  // Ask the Qt event loop for the tick. Queuing means the beat lands after the
  // current event finishes, which is what the Android and Apple beats do with
  // their own frame callbacks.
  //
  // The receiver is this beat's own QObject rather than
  // QCoreApplication::instance(). A queued call outlives the moment it was
  // posted and the application object outlives every host, so posting there
  // left a pending `induce()` on a destroyed beat whenever a host was torn
  // down with a beat in flight — a segfault in whatever pumped the loop next.
  // ~QObject drops that object's posted events, so the stale beat is discarded
  // instead. React Native's OwnerBox does not help: it is checked inside
  // induce(), which is already too late for a dangling `this`
  // (EventBeat.cpp:62-66).
  context_->postCall([this]() { induce(); });
}

QtSchedulerDelegate::QtSchedulerDelegate(
    fabric::ShadowViewMutationAdapter& adapter, std::thread::id ownerThread)
    : adapter_(adapter), owner_(ownerThread) {}

#if RNQNX_ENABLE_FRAME_TRACE
void QtSchedulerDelegate::setTrace(std::shared_ptr<RuntimeTrace> trace) {
  trace_ = std::move(trace);
}
#endif

const std::vector<fabric::MutationFailure>& QtSchedulerDelegate::lastFailures()
    const {
  return lastFailures_;
}

int QtSchedulerDelegate::mountedTransactionCount() const {
  return mountedTransactionCount_;
}

#if RNQNX_ENABLE_QT_RNSVG
void QtSchedulerDelegate::setSvgLayoutNativeEventInterest(std::function<bool(facebook::react::Tag)> interest) {
  adapter_.setSvgLayoutNativeEventInterest(std::move(interest));
}
#endif

void QtSchedulerDelegate::schedulerDidFinishTransaction(
    const std::shared_ptr<const facebook::react::MountingCoordinator>&
    /*mountingCoordinator*/) {
  // Fires synchronously on the commit thread. Mounting happens in
  // schedulerShouldRenderTransactions instead.
}

void QtSchedulerDelegate::setOwnerPoster(OwnerPoster poster) {
  ownerPoster_ = std::move(poster);
}

void QtSchedulerDelegate::setMountReporter(MountReporter reporter) {
  mountReporter_ = std::move(reporter);
}

bool QtSchedulerDelegate::onOwnerOrPost(std::function<void()> work) {
  if (std::this_thread::get_id() == owner_) {
    return true;
  }
  if (!ownerPoster_) {
    // A commit from a foreign thread without a poster would mutate Qt items off
    // the GUI thread. Fail loudly instead.
    std::fprintf(stderr, "RNQNX_FATAL scheduler delegate called off the owner thread without an owner poster\n");
    std::terminate();
  }
  ownerPoster_(std::move(work));
  return false;
}

void QtSchedulerDelegate::schedulerShouldRenderTransactions(
    const std::shared_ptr<const facebook::react::MountingCoordinator>&
        mountingCoordinator) {
  if (mountingCoordinator == nullptr) {
    return;
  }
  if (!onOwnerOrPost([this, mountingCoordinator]() {
        schedulerShouldRenderTransactions(mountingCoordinator);
      })) {
    return;
  }

  // One pull per notification. The coordinator holds at most one pending
  // revision, and every later commit or animation frame notifies again. A
  // `while (pullTransaction())` loop never ends once a MountingOverrideDelegate
  // is installed: Reanimated's layout-animation proxy answers every pull with a
  // transaction, empty or not, so the loop spun at 100% CPU on the first
  // screen that mounted a Reanimated component.
  auto transaction = mountingCoordinator->pullTransaction();
  if (!transaction) {
    return;
  }
#if RNQNX_ENABLE_FRAME_TRACE
  {
    // React Native's commit/layout/diff telemetry and this mount share one
    // correlation; with no session both are no-ops.
    TraceSpan mountSpan(trace_, TraceStage::Mount, transaction->getSurfaceId(), 0,
                        recordTransactionTelemetry(trace_.get(), *transaction));
    mountSpan.setCount(static_cast<std::uint32_t>(transaction->getMutations().size()));
    lastFailures_ = adapter_.apply(transaction->getMutations());
  }
#else
  lastFailures_ = adapter_.apply(transaction->getMutations());
#endif
  ++mountedTransactionCount_;
  // Mount hooks (including Reanimated) resume commits only after the native
  // tree has applied the revision. Never acknowledge a partially failed mount.
  if (lastFailures_.empty() && mountReporter_) {
    mountReporter_(mountingCoordinator->getSurfaceId());
  }
  // A failed mutation leaves a view (and often its subtree) off screen with
  // no other trace, so each one is logged.
  for (const auto& failure : lastFailures_) {
    std::fprintf(stderr, "RNQNX_MOUNT_FAILURE type=%d tag=%d error=%d %s\n",
                 static_cast<int>(failure.type), static_cast<int>(failure.tag),
                 static_cast<int>(failure.error), failure.detail.toUtf8().constData());
  }
}

void QtSchedulerDelegate::schedulerShouldMergeReactRevision(
    facebook::react::SurfaceId /*surfaceId*/) {}

void QtSchedulerDelegate::schedulerDidRequestPreliminaryViewAllocation(
    const facebook::react::ShadowNode& /*shadowNode*/) {
  // An optimisation hook: platforms may pre-create views before mounting. Qt
  // item creation is cheap enough that pre-allocation has nothing to win yet.
}

void QtSchedulerDelegate::schedulerDidDispatchCommand(
    const facebook::react::ShadowView& shadowView,
    const std::string& commandName,
    const folly::dynamic& args) {
  if (!onOwnerOrPost([this, shadowView, commandName, args]() {
        schedulerDidDispatchCommand(shadowView, commandName, args);
      })) {
    return;
  }
  const auto failure = adapter_.dispatchCommand(
      shadowView.tag, commandName, args, &shadowView);
  if (failure.error != rnqnx::fabric::MountError::None) {
    // Keep the same shape as mount failures so tests and logs can read them.
    lastFailures_.push_back(failure);
  }
}

void QtSchedulerDelegate::schedulerDidSendAccessibilityEvent(
    const facebook::react::ShadowView& shadowView,
    const std::string& eventType) {
#if RNQNX_ENABLE_ACCESSIBILITY_BRIDGE
  // AccessibilityInfo.sendAccessibilityEvent. React calls this on the JS
  // thread; Qt items and QAccessible belong to the GUI thread.
  if (!onOwnerOrPost([this, shadowView, eventType]() {
        schedulerDidSendAccessibilityEvent(shadowView, eventType);
      })) {
    return;
  }
  const auto failure = adapter_.sendAccessibilityEvent(shadowView.tag, eventType);
  // "click" and "viewHoverEnter" are Android-only and have no Qt event; like
  // iOS, which drops "click", they are not errors.
  if (failure.error != fabric::MountError::None &&
      failure.error != fabric::MountError::UnsupportedAccessibility) {
    std::fprintf(stderr, "RNQNX_ACCESSIBILITY_EVENT_FAILURE tag=%d error=%d %s\n",
                 static_cast<int>(failure.tag), static_cast<int>(failure.error),
                 failure.detail.toUtf8().constData());
  }
#else
  // Without the bridge no node carries semantics for an event to target.
  static_cast<void>(shadowView);
  static_cast<void>(eventType);
#endif
}

void QtSchedulerDelegate::setTouchDispatcher(
    fabric::QtTouchDispatcher* dispatcher) {
  touchDispatcher_ = dispatcher;
}

void QtSchedulerDelegate::schedulerDidSetIsJSResponder(
    const facebook::react::ShadowView& shadowView,
    bool isJSResponder,
    bool /*blockNativeResponder*/) {
  // blockNativeResponder is ignored: there is no native gesture recogniser to
  // block on this platform yet, so honouring it would change nothing.
  // React calls this from the JS thread in JS-thread mode; the dispatcher
  // belongs to the GUI thread.
  if (!onOwnerOrPost([this, shadowView, isJSResponder]() {
        schedulerDidSetIsJSResponder(shadowView, isJSResponder, false);
      })) {
    return;
  }
  if (touchDispatcher_ != nullptr) {
    touchDispatcher_->setJsResponder(shadowView.tag, isJSResponder);
  }
}

void QtSchedulerDelegate::schedulerShouldSynchronouslyUpdateViewOnUIThread(
    facebook::react::Tag tag,
    const folly::dynamic& props) {
  if (!onOwnerOrPost([this, tag, props]() {
        schedulerShouldSynchronouslyUpdateViewOnUIThread(tag, props);
      })) {
    return;
  }
  // The native-driver animation path: apply the prop delta directly to the
  // mounted Qt Quick item without a full shadow-tree commit.
  adapter_.synchronouslyUpdateViewOnUIThread(tag, props);
}

void QtSchedulerDelegate::schedulerDidUpdateShadowTree(
    const std::unordered_map<facebook::react::Tag, folly::dynamic>&
    /*tagToProps*/) {}

void QtSchedulerDelegate::schedulerDidCaptureViewSnapshot(
    facebook::react::Tag /*tag*/,
    facebook::react::SurfaceId /*surfaceId*/) {
  // View snapshots back shared-element transitions; no snapshot store exists.
}

void QtSchedulerDelegate::schedulerDidSetViewSnapshot(
    facebook::react::Tag /*sourceTag*/,
    facebook::react::Tag /*targetTag*/,
    facebook::react::SurfaceId /*surfaceId*/) {}

void QtSchedulerDelegate::schedulerDidClearPendingSnapshots() {}

namespace {
std::vector<std::pair<std::string, facebook::react::ComponentDescriptorProvider>>&
extraComponentProviders() {
  static std::vector<std::pair<std::string, facebook::react::ComponentDescriptorProvider>> providers;
  return providers;
}
}  // namespace

void QtReactHost::addComponentDescriptorProvider(
    std::string name, facebook::react::ComponentDescriptorProvider provider) {
  auto& providers = extraComponentProviders();
  for (const auto& [existing, unused] : providers) {
    if (existing == name) {
      throw std::invalid_argument("Component descriptor is already registered");
    }
  }
  providers.emplace_back(std::move(name), std::move(provider));
}

std::vector<std::string> registeredBuiltinComponentNames();

std::vector<std::string> registeredComponentNames() {
  // One list, used by both the registry factory and the JavaScript predicate,
  // so the two cannot drift apart.
  std::vector<std::string> names = registeredBuiltinComponentNames();
  for (const auto& [name, provider] : extraComponentProviders()) names.push_back(name);
  return names;
}

std::vector<std::string> registeredBuiltinComponentNames() {
  std::vector<std::string> names = {
      std::string(RootComponentDescriptor::ConcreteShadowNode::Name()),
#if RNQNX_ENABLE_QT_SVG
      std::string(facebook::react::QnxSvgDocumentComponentDescriptor::ConcreteShadowNode::Name()),
#endif
      std::string(ViewComponentDescriptor::ConcreteShadowNode::Name()),
      std::string(facebook::react::ParagraphComponentDescriptor::
                      ConcreteShadowNode::Name()),
      std::string(
          facebook::react::TextComponentDescriptor::ConcreteShadowNode::Name()),
      std::string(facebook::react::RawTextComponentDescriptor::
                      ConcreteShadowNode::Name()),
      std::string(
          facebook::react::ImageComponentDescriptor::ConcreteShadowNode::Name()),
      std::string(facebook::react::ScrollViewComponentDescriptor::
                      ConcreteShadowNode::Name()),
      std::string(facebook::react::TextInputComponentDescriptor::
                      ConcreteShadowNode::Name()),
      std::string(
          facebook::react::ActivityIndicatorViewComponentDescriptor::
              ConcreteShadowNode::Name()),
      std::string(facebook::react::SwitchComponentDescriptor::
                      ConcreteShadowNode::Name()),
      std::string(facebook::react::SafeAreaViewComponentDescriptor::
                      ConcreteShadowNode::Name()),
      std::string(facebook::react::ModalHostViewComponentDescriptor::
                      ConcreteShadowNode::Name()),
  };
  for (auto& name : rnqnx::fabric::extraComponentNames()) names.push_back(std::move(name));
  return names;
}

facebook::react::ComponentRegistryFactory makeComponentRegistryFactory() {
  return [](const facebook::react::EventDispatcher::Weak& eventDispatcher,
            const std::shared_ptr<const ContextContainer>& contextContainer) {
    // The provider registry has to outlive the descriptor registry it builds.
    // React Native's own platforms keep one in a static, but that registry
    // keeps a weak pointer to every descriptor registry it ever built, so a
    // process that creates host after host (an application mounting and
    // unmounting React roots) would grow with each. Each host gets its own,
    // owned by the descriptor registry handed back below.
    auto providerRegistry = std::make_shared<ComponentDescriptorProviderRegistry>();

    providerRegistry->add(
        facebook::react::concreteComponentDescriptorProvider<
            RootComponentDescriptor>());
#if RNQNX_ENABLE_QT_SVG
    providerRegistry->add(facebook::react::concreteComponentDescriptorProvider<
        facebook::react::QnxSvgDocumentComponentDescriptor>());
#endif
    rnqnx::fabric::addExtraComponentDescriptors(*providerRegistry);
    providerRegistry->add(
        facebook::react::concreteComponentDescriptorProvider<
            ViewComponentDescriptor>());
    // Text is three descriptors: Paragraph is the laid-out block, Text is a
    // nested span, and RawText is the string itself.
    providerRegistry->add(
        facebook::react::concreteComponentDescriptorProvider<
            facebook::react::ParagraphComponentDescriptor>());
    providerRegistry->add(
        facebook::react::concreteComponentDescriptorProvider<
            facebook::react::TextComponentDescriptor>());
    providerRegistry->add(
        facebook::react::concreteComponentDescriptorProvider<
            facebook::react::RawTextComponentDescriptor>());
    providerRegistry->add(
        facebook::react::concreteComponentDescriptorProvider<
            facebook::react::ImageComponentDescriptor>());
    providerRegistry->add(
        facebook::react::concreteComponentDescriptorProvider<
            facebook::react::ScrollViewComponentDescriptor>());

    // React Native's textinput descriptor lives under platform/ios, but it is
    // portable C++: TextInputShadowNode and TextInputProps depend only on
    // react/, Yoga and the standard library. The Android one is not an option —
    // it reaches for fbjni and the Java FabricUIManager to read theme padding
    // (AndroidTextInputComponentDescriptor.h:41-47).
    providerRegistry->add(
        facebook::react::concreteComponentDescriptorProvider<
            facebook::react::TextInputComponentDescriptor>());
    // codegen'd FBReactNativeSpec component; ActivityIndicatorView is the
    // Fabric name for RCTActivityIndicatorView (componentNameByReactViewName
    // leaves the non-RCT-prefixed name unchanged).
    providerRegistry->add(
        facebook::react::concreteComponentDescriptorProvider<
            facebook::react::ActivityIndicatorViewComponentDescriptor>());
    // iOS switch descriptor has no Apple dependency in its shadow node and
    // props, but its .mm implementation is not built here. A QNX
    // SwitchShadowNode.cpp provides the component name and a default intrinsic
    // size.
    providerRegistry->add(
        facebook::react::concreteComponentDescriptorProvider<
            facebook::react::SwitchComponentDescriptor>());
    // SafeAreaView has no platform fork; insets are zero on QNX, so it
    // behaves like a View.
    providerRegistry->add(
        facebook::react::concreteComponentDescriptorProvider<
            facebook::react::SafeAreaViewComponentDescriptor>());
    // Modal is portable; on QNX it renders as a full-screen overlay item.
    providerRegistry->add(
        facebook::react::concreteComponentDescriptorProvider<
            facebook::react::ModalHostViewComponentDescriptor>());
    // Descriptors libraries asked for with addComponentDescriptorProvider().
    for (const auto& [name, provider] : extraComponentProviders()) {
      providerRegistry->add(provider);
    }

    auto registry = providerRegistry->createComponentDescriptorRegistry(
        facebook::react::ComponentDescriptorParameters{
            .eventDispatcher = eventDispatcher,
            .contextContainer = contextContainer,
            .flavor = nullptr});

    // Without a fallback, an unregistered component name throws
    // std::invalid_argument out of ComponentDescriptorRegistry::at
    // (ComponentDescriptorRegistry.cpp:104-106). A soft failure is the honest
    // behaviour while the component set is small.
    //
    // The descriptor is UnimplementedNativeView, matching what React Native's
    // own comment names as the default and what Android installs
    // (ComponentDescriptorRegistry.cpp:97-99,
    // DefaultComponentsRegistry.cpp:54-56). UnimplementedView is the wrong
    // class here: its getComponentName dereferences `flavor_` as a std::string
    // (UnimplementedViewComponentDescriptor.cpp:17-19), so registering it with
    // a null flavor segfaults inside setFallbackComponentDescriptor.
    //
    // createComponentDescriptorRegistry hands back a shared_ptr-to-const, so
    // the fallback is installed through a const_cast, again as React Native
    // does it.
    auto& mutableRegistry =
        const_cast<facebook::react::ComponentDescriptorRegistry&>(*registry);
    mutableRegistry.setFallbackComponentDescriptor(
        std::make_shared<const UnimplementedNativeViewComponentDescriptor>(
            facebook::react::ComponentDescriptorParameters{
                .eventDispatcher = eventDispatcher,
                .contextContainer = contextContainer,
                .flavor = nullptr}));

    // One allocation owns both; the descriptor registry is released first
    // (reverse member order), while the providers it reads still exist.
    struct Owner {
      std::shared_ptr<ComponentDescriptorProviderRegistry> providers;
      facebook::react::ComponentDescriptorRegistry::Shared descriptors;
    };
    auto owner = std::make_shared<Owner>(Owner{std::move(providerRegistry), std::move(registry)});
    const auto* descriptors = owner->descriptors.get();
    return facebook::react::ComponentDescriptorRegistry::Shared(std::move(owner), descriptors);
  };
}

namespace {
class QnxFeatureFlags : public facebook::react::ReactNativeFeatureFlagsDefaults {
 public:
  bool cxxNativeAnimatedEnabled() override {
    return true;
  }
  // The shared backend requires a UIManagerAnimationDelegate that this host
  // does not yet set, so keep the per-module C++ Animated implementation.
  bool useSharedAnimatedBackend() override {
    return false;
  }
};
} // namespace

namespace {
/// How threads other than the runtime's owner reach it without touching
/// `Impl`. The owner is the JS thread in JS-thread mode and the GUI thread
/// otherwise. Foreign threads (workers holding a CallInvoker) can call the
/// runtime executor while the host is being destroyed; they must find a closed
/// gate, not a freed object. `close()` waits for any in-flight post, and the
/// owner-thread receiver is only dereferenced while the gate is open.
class JsGate {
 public:
  /// `owner` lives on the runtime's owner thread and outlives the open gate.
  JsGate(QueuedCallTarget* owner, std::thread::id ownerId) : owner_(owner), ownerId_(ownerId) {}

  bool onOwnerThread() const noexcept { return std::this_thread::get_id() == ownerId_; }
  bool open() const noexcept { return open_.load(); }

  /// Queues `work` on the owner thread unless the gate is closed. Returns
  /// whether it was queued.
  bool post(std::function<void()> work) {
    std::lock_guard lock(mutex_);
    if (!open_.load()) return false;
    owner_->postCall(std::move(work));
    return true;
  }

  void close() {
    std::lock_guard lock(mutex_);
    open_ = false;
  }

 private:
  std::mutex mutex_;
  QueuedCallTarget* owner_;
  const std::thread::id ownerId_;
  std::atomic<bool> open_{true};
};
}  // namespace

class QtReactHost::Impl {
 public:
  /// The host whose JavaScript the calling thread is running, innermost when
  /// one host's native call entered another's runtime. A native constructor
  /// is not told which runtime called it; QtReactHost::isRunningJavaScript()
  /// answers that from here.
  static thread_local const Impl* tRunningHost;

  /// `guiThread` is the thread that owns Qt items; `jsThread` is null when
  /// JavaScript shares that thread. This constructor runs on the thread that
  /// owns the runtime: the JS thread in JS-thread mode, the GUI thread
  /// otherwise. The task queue, the event beat, every timer it creates and the
  /// executor's receiver have that thread's affinity.
  Impl(fabric::ShadowViewMutationAdapter& adapter, std::thread::id guiThread,
       QtJsThread* jsThreadOwner
#if RNQNX_ENABLE_FRAME_TRACE
       , std::shared_ptr<RuntimeTrace> traceSession = nullptr
#endif
       )
      : jsThread(jsThreadOwner),
        ownerContext(std::make_unique<QueuedCallTarget>()),
        gate(std::make_shared<JsGate>(ownerContext.get(), std::this_thread::get_id())),
        delegate(adapter, guiThread) {
#if RNQNX_ENABLE_FRAME_TRACE
    trace = std::move(traceSession);
    delegate.setTrace(trace);
#endif
    // TouchableOpacity and Button are driven by the native Animated driver.
    // Enabling the per-module C++ backend exposes AnimatedModule without
    // requiring a platform-specific implementation.
    static std::once_flag featureFlagOverride;
    std::call_once(featureFlagOverride, []() {
      facebook::react::ReactNativeFeatureFlags::override(
          std::make_unique<QnxFeatureFlags>());
    });

    // Microtasks are off by default in Hermes. React Native's scheduler and
    // React itself queue them, and NativeMicrotasks forwards straight to
    // Runtime::queueMicrotask, which throws when the queue is disabled.
    runtime = facebook::hermes::makeHermesRuntime(
        ::hermes::vm::RuntimeConfig::Builder()
            .withMicrotaskQueue(true)
            .build());

    // On the owner thread the executor calls straight through, which keeps
    // evaluate() synchronous. From any other thread (a worker completing a
    // native call, a CallInvoker, the GUI thread scheduling an AppRegistry
    // start in JS-thread mode) it queues the callback to the owner thread, in
    // both modes. The executor never runs a callback on a thread that does not
    // own the runtime.
    facebook::react::RuntimeExecutor runtimeExecutor =
        [this, gate = gate](std::function<void(facebook::jsi::Runtime&)>&& callback) {
          if (gate->onOwnerThread()) {
            runCallback(callback);
            return;
          }
          // The posted callback checks the gate again on the owner thread: a
          // callback queued before close() but run after it must not touch an
          // Impl that is being destroyed.
          const bool queued = gate->post([this, gate, callback = std::move(callback)]() {
            if (!gate->open()) return;
            // An exception leaving a Qt event handler ends the process, and
            // posted work has no caller to receive it. Report it and go on.
            try {
              runCallback(callback);
            } catch (const std::exception& error) {
              qWarning() << "Uncaught exception in a posted JavaScript callback:" << error.what();
            } catch (...) {
              qWarning() << "Uncaught non-standard exception in a posted JavaScript callback";
            }
          });
          if (!queued) {
            // Closed: the host is tearing down. Dropping the callback is the
            // only choice, as for a closed task queue.
            qWarning() << "JavaScript callback dropped: the host is shutting down";
          }
        };

    // RN's default error handler calls JS ErrorUtils and may throw if a
    // bootstrap bundle has not installed it. scheduleWork is noexcept, so
    // checkpoint/timer errors need a host-owned reporting boundary instead.
    runtimeScheduler = std::make_shared<RuntimeScheduler>(
        runtimeExecutor,
        facebook::react::HighResTimeStamp::now,
        [this](facebook::jsi::Runtime& runtime, facebook::jsi::JSError& error) {
          ++taskErrorSequence;
          // A count, not the list's size: the list is capped, so once full
          // its size no longer changes when ErrorUtils reports.
          const auto previousReports = javaScriptErrorCount;
          // Preserve an installed JS error hook, but never let a missing or
          // broken ErrorUtils handler escape through scheduleWork's noexcept.
          try {
            const auto utils = runtime.global().getProperty(runtime, "ErrorUtils");
            if (utils.isObject()) {
              const auto object = utils.asObject(runtime);
              if (object.hasProperty(runtime, "reportFatalError") &&
                  object.hasProperty(runtime, "reportError")) {
                facebook::react::handleJSError(runtime, error, true);
              }
            }
          } catch (...) {
            qWarning() << "ErrorUtils reporting failed; retaining the host error";
          }
          if (javaScriptErrorCount == previousReports) {
            recordJavaScriptError({error.getMessage(), error.getStack(), true});
          }
          lastError = QString::fromStdString(error.getMessage());
          qWarning().noquote() << "[js task error]" << lastError;
        });
    facebook::react::RuntimeSchedulerBinding::createAndInstallIfNeeded(
        *runtime, runtimeScheduler);

    taskQueue = std::make_shared<QtRuntimeTaskQueue>(
        [scheduler = std::weak_ptr<RuntimeScheduler>(runtimeScheduler)](
            QtRuntimeTaskQueue::Task task) {
          if (auto owner = scheduler.lock()) {
            owner->scheduleWork(
                [task = std::move(task)](facebook::jsi::Runtime&) { task(); });
          }
        },
        [this]() {
          ++runtimeExecutionDepth;
          enteredFrom.push_back(std::exchange(tRunningHost, this));
        },
        [this]() {
          tRunningHost = enteredFrom.back();
          enteredFrom.pop_back();
          --runtimeExecutionDepth;
          if (runtimeExecutionDepth == 0) {
            runtimeScheduler->scheduleWork([](facebook::jsi::Runtime&) {});
          }
        }
#if RNQNX_ENABLE_FRAME_TRACE
        , trace
#endif
        );

    auto container = std::make_shared<ContextContainer>();
    // Scheduler.cpp:73-80 asserts on this key, and dereferences it, so a missing
    // entry is a crash rather than a degraded mode.
    container->insert(
        facebook::react::RuntimeSchedulerKey,
        std::weak_ptr<RuntimeScheduler>(runtimeScheduler));

    // BaseParagraphComponentDescriptor.h:23 pulls the TextLayoutManager out of
    // the context container by name; without it, constructing a Paragraph
    // descriptor throws.
    container->insert(
        "TextLayoutManager",
        std::make_shared<const facebook::react::TextLayoutManager>(nullptr));

    // ImageComponentDescriptor pulls this out by name the same way. React
    // Native's generic C++ ImageManager is a documented stub — it does not
    // fetch or decode — which is correct here: Qt Quick's Image item loads from
    // the URI itself, so the manager has nothing to do on this platform.
    container->insert(
        "ImageManager",
        std::make_shared<facebook::react::ImageManager>(nullptr));
    contextContainer = container;

    SchedulerToolbox toolbox{};
    toolbox.contextContainer = contextContainer;
    toolbox.componentRegistryFactory = makeComponentRegistryFactory();
    // UIManager uses this executor for AppRegistry start/update/stop. Those
    // calls must also enter scheduler tasks; invoking React directly can leave
    // its initial callbackNode stale before a later useState update.
    toolbox.runtimeExecutor =
        [scheduler = std::weak_ptr<RuntimeScheduler>(runtimeScheduler)](
            std::function<void(facebook::jsi::Runtime&)>&& callback) {
          if (auto runtimeScheduler = scheduler.lock()) {
            runtimeScheduler->scheduleWork(std::move(callback));
          }
        };
    toolbox.bridgelessBindingsExecutor = std::nullopt;
    toolbox.eventBeatFactory =
        [scheduler = runtimeScheduler](
            std::shared_ptr<facebook::react::EventBeat::OwnerBox> ownerBox)
        -> std::unique_ptr<facebook::react::EventBeat> {
      return std::make_unique<QtEventBeat>(std::move(ownerBox), *scheduler);
    };

    scheduler = std::make_shared<Scheduler>(
        toolbox, /*animationDelegate=*/nullptr, &delegate);
    delegate.setMountReporter(
        [weak = std::weak_ptr<facebook::react::UIManager>(scheduler->getUIManager())](
            facebook::react::SurfaceId surfaceId) {
          if (auto manager = weak.lock()) {
            manager->reportMount(surfaceId);
          }
        });

    // React Native's JavaScript branches on this global to decide whether the
    // legacy bridge exists. Without it, loading a bundle throws
    // "__fbBatchedBridgeConfig is not set" from setUpBatchedBridge.js:16, and
    // NativeComponentRegistry.js:57 would look for legacy view configs. This
    // platform is Fabric-only, so the answer is a flat true and it must be set
    // before any bundle is evaluated.
    runtime->global().setProperty(*runtime, "RN$Bridgeless", true);
#if RNQNX_ENABLE_TEXT_INPUT_CONTRACT
    runtime->global().setProperty(*runtime, "__RNQNX_TEXT_INPUT_CONTRACT__", true);
#endif

    // NativeModules.js:185-192 throws unless one of `global.nativeModuleProxy`
    // or `global.__fbBatchedBridgeConfig` exists, and the bridgeless flag does
    // not gate that check. An empty remote module config is the truthful
    // answer for this platform: there are no legacy bridge modules. It is not a
    // stub standing in for work — TurboModules are the mechanism here, and none
    // are registered yet.
    auto bridgeConfig = facebook::jsi::Object(*runtime);
    bridgeConfig.setProperty(
        *runtime, "remoteModuleConfig", facebook::jsi::Array(*runtime, 0));
    runtime->global().setProperty(
        *runtime, "__fbBatchedBridgeConfig", bridgeConfig);

    // In bridgeless mode React Native's JavaScript registers callable modules
    // through this global instead of the batched bridge
    // (Libraries/Core/registerCallableModule.js:20). ReactInstance installs it
    // (ReactInstance.cpp:586-606) and this host does not use ReactInstance, so
    // it installs its own. Registrations are kept rather than discarded; what
    // is missing is a native caller, which arrives with the first native module
    // that calls into JavaScript.
    runtime->global().setProperty(
        *runtime,
        "RN$registerCallableModule",
        facebook::jsi::Function::createFromHostFunction(
            *runtime,
            facebook::jsi::PropNameID::forAscii(
                *runtime, "registerCallableModule"),
            2,
            [this](
                facebook::jsi::Runtime& jsRuntime,
                const facebook::jsi::Value& /*thisValue*/,
                const facebook::jsi::Value* args,
                size_t count) -> facebook::jsi::Value {
              if (count != 2 || !args[0].isString()) {
                throw facebook::jsi::JSError(
                    jsRuntime,
                    "registerCallableModule requires a name and a factory");
              }
              callableModules.emplace(
                  args[0].asString(jsRuntime).utf8(jsRuntime),
                  facebook::jsi::Value(jsRuntime, args[1]));
              return facebook::jsi::Value::undefined();
            }));
  }

  /// One evaluate() script and what running it left. Shared with the
  /// scheduler task, which may outlive the call that queued it. Only the
  /// owner thread reads or writes it: the task runs there, inline or from an
  /// event posted there, so no field needs to be atomic.
  struct ScriptTask {
    std::shared_ptr<const facebook::jsi::Buffer> script;
    std::string sourceUrl;
    bool ran{false};
    bool abandoned{false};
    std::exception_ptr error;
  };

  /// How long evaluate() waits for a worker thread that has claimed the
  /// event loop to post it. The worker posts right after it claims it, so
  /// running out means the loop is not coming, not that JavaScript is slow.
  static constexpr std::chrono::seconds kPendingLoopWait{2};

  /// Owner thread, outside JavaScript. Runs `script` as a scheduler task and
  /// returns once it has run, or with `ran` false if the event loop never
  /// started (the task is then dropped, so it never runs after the call).
  ///
  /// scheduleWork runs the event loop inline only when no loop is pending.
  /// When a worker thread scheduled work first (a CallInvoker completion, an
  /// image load), the loop is claimed and posted to this thread, and
  /// scheduleWork only queues the task. Delivering that post here runs the
  /// loop, and with it the task, before this returns, in the order the
  /// scheduler chooses. Calling executeNowOnTheSameThread instead would run
  /// the task outside the queue, and with this host's inline executor any
  /// task it scheduled would start a second loop nested inside it.
  std::shared_ptr<ScriptTask> runScriptTask(
      std::shared_ptr<const facebook::jsi::Buffer> script, std::string sourceUrl) {
    auto task = std::make_shared<ScriptTask>();
    task->script = std::move(script);
    task->sourceUrl = std::move(sourceUrl);
    runtimeScheduler->scheduleWork([task](facebook::jsi::Runtime& runtime) {
      if (task->abandoned) return;
      task->ran = true;
      try {
        runtime.evaluateJavaScript(task->script, task->sourceUrl);
      } catch (...) {
        task->error = std::current_exception();
      }
    });
    const auto deadline = std::chrono::steady_clock::now() + kPendingLoopWait;
    while (!task->ran) {
      QCoreApplication::sendPostedEvents(ownerContext.get(), 0);
      if (task->ran || std::chrono::steady_clock::now() >= deadline) break;
      // The worker has claimed the loop and not posted it yet.
      std::this_thread::yield();
    }
    if (!task->ran) task->abandoned = true;
    return task;
  }

  void runCallback(const std::function<void(facebook::jsi::Runtime&)>& callback) {
    ++runtimeExecutionDepth;
    struct Leave {
      int& depth;
      const Impl* previous;
      ~Leave() {
        --depth;
        tRunningHost = previous;
      }
    } leave{runtimeExecutionDepth, std::exchange(tRunningHost, this)};
    callback(*runtime);
  }

#if RNQNX_ENABLE_FRAME_TRACE
  /// GUI thread; the connection is made and cut there. QQuickWindow::
  /// frameSwapped is emitted on the scene-graph render thread under the
  /// threaded render loop (https://doc.qt.io/qt-6/qquickwindow.html#frameSwapped),
  /// so the direct connection records where Qt emits it: the recorder takes
  /// any thread, and the slot owns its own reference to the session.
  void traceFrameSwaps(QQuickWindow* window) {
    if (!trace || !window) return;
    frameSwapTrace = QObject::connect(
        window, &QQuickWindow::frameSwapped, window,
        [session = trace] { session->record(TraceStage::FrameSwap, TracePhase::Instant, session->nextId()); },
        Qt::DirectConnection);
  }
  QMetaObject::Connection frameSwapTrace;
#endif

  /// Creates the clock that paces requestAnimationFrame and native Animated.
  /// Owner thread. Display ticks come back through the executor's gate, the
  /// same way as any foreign-thread runtime call, and are dropped once it
  /// closes. `postToGui` is empty when the owner is the GUI thread.
  void createFrameClock(QtFrameClock::Post postToGui) {
    frameClock = std::make_unique<QtFrameClock>(
        [this](double timestamp) { onFrame(timestamp); },
        [gate = gate](std::function<void()> job) {
          gate->post([gate, job = std::move(job)]() {
            if (gate->open()) job();
          });
        },
        std::move(postToGui));
  }

  void requestFrame() {
    if (frameClock) frameClock->request();
  }

  /// Keeps the newest kMaxRetainedJavaScriptErrors reports. A script that
  /// throws in a loop (a failing timer, a render error on every frame) must
  /// not grow the host's memory without bound; every report is still logged
  /// as it arrives, so dropping the oldest loses no diagnostics.
  void recordJavaScriptError(JavaScriptError error) {
    ++javaScriptErrorCount;
    noteJavaScriptError(error.message);
    if (javaScriptErrors.size() >= QtReactHost::kMaxRetainedJavaScriptErrors) {
      const auto excess =
          javaScriptErrors.size() - QtReactHost::kMaxRetainedJavaScriptErrors + 1;
      javaScriptErrors.erase(javaScriptErrors.begin(),
                             javaScriptErrors.begin() + static_cast<std::ptrdiff_t>(excess));
    }
    javaScriptErrors.push_back(std::move(error));
  }

  /// Owner thread, once per frame that was asked for. Native Animated steps
  /// first, so the views it moves directly and the JavaScript frame callbacks
  /// see the same frame. Every requestAnimationFrame callback registered before
  /// this frame gets the frame's timestamp, each in its own scheduler task (so
  /// each gets React Native's microtask checkpoint, and one that throws is
  /// reported without stopping the rest). Callbacks registered while these run
  /// belong to the next frame; one cancelled while these run does not run.
  void onFrame(double timestamp) {
    if (animatedRender->onRender) {
      // onRender can stop the render callback, which clears it. Call a copy so
      // the closure being run is not destroyed under it.
      const auto onRender = animatedRender->onRender;
      onRender();
    }
    // Entries whose task already ran hold no function any more. Entries that
    // still hold one belong to an earlier frame whose tasks are queued behind
    // a running task; they stay cancellable until they run.
    std::erase_if(dueFrameCallbacks,
                  [](const auto& entry) { return !entry.second->callback; });
    std::vector<std::shared_ptr<DueFrameCallback>> frame;
    frame.reserve(frameCallbacks.size());
    for (auto& [handle, callback] : frameCallbacks) {
      auto due = std::make_shared<DueFrameCallback>(DueFrameCallback{std::move(callback)});
      dueFrameCallbacks.emplace(handle, due);
      frame.push_back(std::move(due));
    }
    frameCallbacks.clear();
    // On the owner thread outside a task, scheduleWork runs each task before
    // it returns; inside a task it only queues it. Either way the task reads
    // the function when it runs, so cancelAnimationFrame from an earlier
    // callback, or from any JavaScript in between, still stops it.
    for (auto& due : frame) {
      runtimeScheduler->scheduleWork(
          [due = std::move(due), timestamp](facebook::jsi::Runtime& runtime) {
            if (const auto callback = std::exchange(due->callback, nullptr)) {
              callback->call(runtime, timestamp);
            }
          });
    }
    if (animatedRender->onRender || !frameCallbacks.empty()) {
      requestFrame();
    }
  }

  ~Impl() {
    shutdown();
    // Foreign threads that still hold the executor now find it closed. Then
    // drop the callbacks they queued earlier, while Hermes is still alive.
    gate->close();
    ownerContext.reset();
  }

  /// Stops surfaces, runs teardown hooks and closes the task queue, while
  /// Hermes is alive. Idempotent. In JS-thread mode the host calls it before
  /// the destructor so the mounts it causes can be applied while this object
  /// still exists.
  void shutdown() {
    if (shutDown) return;
    shutDown = true;
    if (runtimeExecutionDepth != 0) {
      std::terminate();
    }
    // No frame may enter JavaScript from here on, including ticks already
    // queued behind this call.
    if (frameClock) frameClock->close();
    animatedRender->hostAlive = false;
    frameCallbacks.clear();
    // Queued frame tasks share these entries; empty them so none of those
    // tasks calls into JavaScript after shutdown.
    for (auto& entry : dueFrameCallbacks) entry.second->callback.reset();
    dueFrameCallbacks.clear();
    // Run the executor callbacks other threads queued before teardown, in
    // arrival order, while Hermes is alive. Left queued, a pending event loop
    // would also hold back the surface stops below, and closing the gate would
    // then drop them. In JS-thread mode the shutdown call was queued behind
    // these, so this usually finds nothing.
    QCoreApplication::sendPostedEvents(ownerContext.get(), 0);
    views::ImageLoadedNotifier::shared().unsubscribe(imageLoadedSubscription);
    for (auto& [surfaceId, handler] : surfaces) {
#if RNQNX_ENABLE_FRAME_TRACE
      const auto generation = surfaceGenerations.find(surfaceId);
      TraceSpan stopTrace(trace, TraceStage::SurfaceStop, surfaceId,
          generation == surfaceGenerations.end() ? 0 : generation->second);
#endif
      if (handler->getStatus() == SurfaceHandler::Status::Running) {
        handler->stop();
      }
      scheduler->unregisterSurface(*handler);
    }
    surfaces.clear();
    // Library teardown (worklet runtimes, their threads) needs Hermes alive.
    for (auto it = teardownHooks.rbegin(); it != teardownHooks.rend(); ++it) {
      (*it)();
    }
    teardownHooks.clear();
    // React unmount cleanup may still invoke native callbacks or stop producers.
    // Close admission only after those entries, while Hermes/scheduler live.
#if RNQNX_ENABLE_APP_STATE
    // Stop the producer and invalidate pending AppState deliveries while the
    // runtime is still alive. RuntimeScheduler work can then drain safely.
    if (appStateModule) appStateModule->invalidate();
#endif
#if RNQNX_ENABLE_ACCESSIBILITY_MANAGER
    if (accessibilityManagerModule) accessibilityManagerModule->invalidate();
#endif
    if (linkingModule) linkingModule->invalidate();
    taskQueue->close();
  }

#if RNQNX_ENABLE_FRAME_TRACE
  std::shared_ptr<RuntimeTrace> trace;
  std::unordered_map<SurfaceId, std::uint64_t> surfaceGenerations;
#endif
  QtJsThread* jsThread{nullptr};
  /// Receives runtime-executor callbacks posted from foreign threads. Lives on
  /// the owner thread; destroying it drops callbacks not yet run.
  std::unique_ptr<QueuedCallTarget> ownerContext;
  /// The executor's way in from foreign threads. Closed before ownerContext is
  /// destroyed, so it never posts to a freed receiver.
  std::shared_ptr<JsGate> gate;
  /// Screen size read on the GUI thread, so JS never reads a QScreen.
  std::optional<QnxDeviceInfo::ScreenMetrics> guiScreen;
  /// How DeviceInfo learns the host window size (see readHostWindow).
  QnxDeviceInfo::WindowReader windowReader;
  /// Locale direction and saved I18nManager choices, read once on the GUI
  /// thread at construction: the next-start semantics React Native documents.
  I18nState i18n;
  bool shutDown{false};
  int runtimeExecutionDepth{0};
  /// What tRunningHost held at each task-queue entry still open, innermost last.
  std::vector<const Impl*> enteredFrom;
  std::size_t taskErrorSequence{0};
  std::unique_ptr<facebook::jsi::Runtime> runtime;
  std::shared_ptr<RuntimeScheduler> runtimeScheduler;
  std::shared_ptr<QtRuntimeTaskQueue> taskQueue;
#if RNQNX_ENABLE_APP_STATE
  std::shared_ptr<QnxAppStateModule> appStateModule;
#endif
#if RNQNX_ENABLE_ACCESSIBILITY_MANAGER
  std::shared_ptr<QnxAccessibilityManagerModule> accessibilityManagerModule;
#endif
  /// Deep-link URLs from the host; outlives the module that consumes them.
  std::shared_ptr<QnxLinkingInbox> linkingInbox{std::make_shared<QnxLinkingInbox>()};
  std::shared_ptr<QnxLinkingModule> linkingModule;
  std::shared_ptr<const ContextContainer> contextContainer;
  QtSchedulerDelegate delegate;
  std::shared_ptr<Scheduler> scheduler;
  std::unordered_map<SurfaceId, std::unique_ptr<SurfaceHandler>> surfaces;
  /// Modules JavaScript has registered as callable from native. Nothing calls
  /// them yet; keeping them is what makes that possible later.
  std::unordered_map<std::string, facebook::jsi::Value> callableModules;
  std::unordered_map<std::string, QtReactHost::TurboModuleFactory> extraTurboModules;
  std::vector<std::function<void()>> teardownHooks;
  /// Module objects from callableModules factories, resolved on first call.
  std::unordered_map<std::string, facebook::jsi::Object> resolvedCallableModules;
  // The window size last sent to JavaScript (setWindowSize).
  float windowWidth{0};
  float windowHeight{0};
  float windowScale{0};
  /// Extra TurboModules supplied by the embedding application.
  QtReactHost::TurboModuleProvider turboModuleProvider;
  // Native modules own asynchronous operations beyond a temporary JS lookup.
  // Cache one instance per host, as the platform TurboModuleManager does.
  std::unordered_map<std::string, std::shared_ptr<facebook::react::TurboModule>> turboModules;
  bool turboModuleBindingInstalled{false};
  views::ImageLoadedNotifier::Token imageLoadedSubscription{0};
  std::unordered_map<int, std::unique_ptr<QTimer>> timers;
  /// NativeAnimated's render callback. While set, every frame steps it and
  /// asks for the next one. Shared with the module's start/stop callbacks,
  /// because the module can outlive this object: the runtime holds it and is
  /// destroyed after these members, and its destructor stops the callback.
  struct AnimatedRender {
    std::function<void()> onRender;
    bool hostAlive{true};
  };
  std::shared_ptr<AnimatedRender> animatedRender{std::make_shared<AnimatedRender>()};
  /// requestAnimationFrame callbacks for the next frame, in request order
  /// (handles only grow).
  std::map<int, std::shared_ptr<facebook::jsi::Function>> frameCallbacks;
  /// One callback of a frame being run. Its scheduler task and
  /// dueFrameCallbacks share it; cancelAnimationFrame empties it, and the task
  /// calls only a function that is still there.
  struct DueFrameCallback {
    std::shared_ptr<facebook::jsi::Function> callback;
  };
  /// The callbacks of frames being run whose tasks have not run yet.
  std::map<int, std::shared_ptr<DueFrameCallback>> dueFrameCallbacks;
  /// The newest reports, oldest first; see recordJavaScriptError.
  std::vector<JavaScriptError> javaScriptErrors;
  /// Every report ever recorded, including those the cap dropped.
  std::size_t javaScriptErrorCount{0};
  /// The source URL of the most recently evaluated script, reported by the
  /// SourceCode module.
  std::string scriptUrl;
  int nextTimerHandle{0};
  QString lastError;
  /// Paces frameCallbacks and animatedRender. Declared last, so it is
  /// destroyed before anything its tick touches.
  std::unique_ptr<QtFrameClock> frameClock;
};

namespace {
// GUI thread. The size React renders into: the root item once it is laid
// out, else its window. A host sizes its window before starting the bundle,
// so Dimensions.get('window') at first render is the window, not the screen.
std::optional<QnxDeviceInfo::ScreenMetrics> readHostWindow(const QQuickItem& root) {
  const QQuickWindow* window = root.window();
  QnxDeviceInfo::ScreenMetrics metrics;
  metrics.scale = window != nullptr ? window->devicePixelRatio() : 1.0;
  if (root.width() > 0 && root.height() > 0) {
    metrics.width = root.width();
    metrics.height = root.height();
  } else if (window != nullptr && window->width() > 0 && window->height() > 0) {
    metrics.width = window->width();
    metrics.height = window->height();
  } else {
    return std::nullopt;
  }
  return metrics;
}

// Same-thread hosts read at call time, so a window sized after the host was
// built is still reported.
QnxDeviceInfo::WindowReader liveWindowReader(QQuickItem& root) {
  return [item = QPointer<QQuickItem>(&root)]() -> std::optional<QnxDeviceInfo::ScreenMetrics> {
    if (item.isNull()) return std::nullopt;
    return readHostWindow(*item);
  };
}
}  // namespace

#if RNQNX_ENABLE_APP_STATE
namespace {
// GUI thread: mirror the Qt application state in atomics so a module built on
// the JavaScript thread can read its first value without touching Qt.
void attachHostWindowState() {
  if (auto* app = qobject_cast<QGuiApplication*>(QCoreApplication::instance())) {
    rnqnx::runtime::HostWindowState::instance().attach(*app);
  }
}
}  // namespace
#endif

QtReactHost::QtReactHost(fabric::ShadowViewMutationAdapter& adapter)
    : QtReactHost(adapter, Options{}) {}

QtReactHost::QtReactHost(fabric::ShadowViewMutationAdapter& adapter, Options options)
    : guiThread_(std::this_thread::get_id()) {
  // Once per process; RNQNX_DISABLE_CRASH_HANDLER=1 skips it.
  installCrashReporting();
  if (!options.jsThread) {
    impl_ = std::make_unique<Impl>(adapter, guiThread_, nullptr);
    impl_->windowReader = liveWindowReader(adapter.rootItem());
    impl_->i18n = I18nState::read();
    impl_->createFrameClock({});
    attachFrameWindow(adapter.rootItem().window());
    return;
  }
#if RNQNX_ENABLE_APP_STATE
  attachHostWindowState();
#endif
  guiContext_ = std::make_unique<QueuedCallTarget>();
  const auto screen = QnxDeviceInfo::readPrimaryScreen();
  // JavaScript runs on its own thread and must not touch Qt items, so the
  // window size is taken here, before the bundle runs.
  const auto window = readHostWindow(adapter.rootItem());
  const auto i18n = I18nState::read();
  jsThread_ = std::make_unique<QtJsThread>();
  jsThread_->call([&] {
    impl_ = std::make_unique<Impl>(adapter, guiThread_, jsThread_.get());
    setGuiOwnerPoster();
    impl_->createFrameClock(guiPoster());
    impl_->guiScreen = screen;
    impl_->windowReader = [window] { return window; };
    impl_->i18n = i18n;
  });
  attachFrameWindow(adapter.rootItem().window());
}

#if RNQNX_ENABLE_FRAME_TRACE
QtReactHost::QtReactHost(fabric::ShadowViewMutationAdapter& adapter,
                         std::shared_ptr<RuntimeTrace> trace)
    : QtReactHost(adapter, std::move(trace), Options{}) {}

QtReactHost::QtReactHost(fabric::ShadowViewMutationAdapter& adapter,
                         std::shared_ptr<RuntimeTrace> trace, Options options)
    : guiThread_(std::this_thread::get_id()) {
  // Once per process; RNQNX_DISABLE_CRASH_HANDLER=1 skips it.
  installCrashReporting();
  if (!options.jsThread) {
    impl_ = std::make_unique<Impl>(adapter, guiThread_, nullptr, std::move(trace));
    impl_->windowReader = liveWindowReader(adapter.rootItem());
    impl_->i18n = I18nState::read();
    impl_->createFrameClock({});
    attachFrameWindow(adapter.rootItem().window());
    impl_->traceFrameSwaps(adapter.rootItem().window());
    return;
  }
#if RNQNX_ENABLE_APP_STATE
  attachHostWindowState();
#endif
  guiContext_ = std::make_unique<QueuedCallTarget>();
  const auto screen = QnxDeviceInfo::readPrimaryScreen();
  // JavaScript runs on its own thread and must not touch Qt items, so the
  // window size is taken here, before the bundle runs.
  const auto window = readHostWindow(adapter.rootItem());
  const auto i18n = I18nState::read();
  jsThread_ = std::make_unique<QtJsThread>();
  jsThread_->call([&] {
    impl_ = std::make_unique<Impl>(adapter, guiThread_, jsThread_.get(), std::move(trace));
    setGuiOwnerPoster();
    impl_->createFrameClock(guiPoster());
    impl_->guiScreen = screen;
    impl_->windowReader = [window] { return window; };
    impl_->i18n = i18n;
  });
  attachFrameWindow(adapter.rootItem().window());
  impl_->traceFrameSwaps(adapter.rootItem().window());
}
#endif

thread_local const QtReactHost::Impl* QtReactHost::Impl::tRunningHost = nullptr;

bool QtReactHost::isRunningJavaScript() const noexcept {
  return Impl::tRunningHost == impl_.get();
}

void QtReactHost::drainMicrotasks() {
  onJs([this] {
    impl_->runCallback([](facebook::jsi::Runtime& runtime) { runtime.drainMicrotasks(); });
  });
}

QtReactHost::~QtReactHost() {
#if RNQNX_ENABLE_FRAME_TRACE
  // The window can outlive the host; stop recording its swaps first.
  if (impl_) QObject::disconnect(impl_->frameSwapTrace);
#endif
  if (!jsThread_) {
    return;  // impl_ goes away on this thread, the owner of the runtime.
  }
  // Same order as the single-thread destructor, split in two so the mounts that
  // stopping surfaces produces are applied while the delegate still exists.
  jsThread_->call([this] {
    impl_->shutdown();
    // Foreign threads that still hold the executor now find it closed.
    impl_->gate->close();
  });
  flushMounts();
  jsThread_->call([this] { impl_.reset(); });
  jsThread_.reset();
  guiContext_.reset();
}

void QtReactHost::setGuiOwnerPoster() {
  impl_->delegate.setOwnerPoster(guiPoster());
}

std::function<void(std::function<void()>)> QtReactHost::guiPoster() const {
  // guiContext_ outlives impl_ and the JS thread (member order), so every
  // holder of this poster is gone before the receiver is.
  QueuedCallTarget* gui = guiContext_.get();
  return [gui](std::function<void()> work) { gui->postCall(std::move(work)); };
}

void QtReactHost::attachFrameWindow(QQuickWindow* window) {
  if (std::this_thread::get_id() != guiThread_) {
    // The clock reads the window's exposure and connects to its signals,
    // which only the window's own (GUI) thread may do.
    throw std::logic_error("QtReactHost::attachFrameWindow must run on the GUI thread");
  }
  impl_->frameClock->attachWindow(window);
}

bool QtReactHost::jsThreadEnabled() const noexcept {
  return jsThread_ != nullptr;
}

bool QtReactHost::onJsThread() const noexcept {
  return jsThread_ ? jsThread_->isCurrent()
                   : std::this_thread::get_id() == guiThread_;
}

void QtReactHost::runOnJsThread(const std::function<void()>& work) {
  onJs([&] { work(); });
}

void QtReactHost::postToJsThread(std::function<void()> work) {
  dispatchToJs(std::move(work));
}

template <class F>
auto QtReactHost::onJs(F&& work) -> decltype(work()) {
  using Result = decltype(work());
  if (!jsThread_ || jsThread_->isCurrent()) {
    return work();
  }
  if constexpr (std::is_void_v<Result>) {
    jsThread_->call([&] { work(); });
    flushMounts();
  } else {
    std::optional<Result> result;
    jsThread_->call([&] { result.emplace(work()); });
    flushMounts();
    return std::move(*result);
  }
}

void QtReactHost::dispatchToJs(std::function<void()> work) {
  if (!jsThread_ || jsThread_->isCurrent()) {
    work();
    return;
  }
  jsThread_->post(std::move(work));
}

void QtReactHost::flushMounts() {
  // Only the GUI thread may apply a mount. A call from another thread leaves
  // them to the GUI event loop.
  if (guiContext_ && std::this_thread::get_id() == guiThread_) {
    QCoreApplication::sendPostedEvents(guiContext_.get(), 0);
  }
}

facebook::jsi::Runtime& QtReactHost::runtime() {
  if (jsThread_ && !jsThread_->isCurrent()) {
    // The runtime is not thread-safe. Handing a reference to the wrong thread
    // would be a data race that shows up as heap corruption later.
    std::fprintf(stderr,
                 "RNQNX_FATAL QtReactHost::runtime() called off the JavaScript "
                 "thread; use runOnJsThread\n");
    std::terminate();
  }
  return *impl_->runtime;
}

std::shared_ptr<QtRuntimeTaskQueue> QtReactHost::taskQueue() const {
  return impl_->taskQueue;
}

Scheduler& QtReactHost::scheduler() {
  return *impl_->scheduler;
}

QtSchedulerDelegate& QtReactHost::delegate() {
  return impl_->delegate;
}

QString QtReactHost::lastError() const {
  if (jsThread_ && !jsThread_->isCurrent()) {
    return const_cast<QtReactHost*>(this)->onJs([this] { return impl_->lastError; });
  }
  return impl_->lastError;
}

const std::shared_ptr<const ContextContainer>& QtReactHost::contextContainer()
    const {
  return impl_->contextContainer;
}

bool QtReactHost::evaluate(
    const std::string& source,
    const std::string& sourceUrl) {
  return evaluate(std::make_shared<const facebook::jsi::StringBuffer>(source), sourceUrl);
}

bool QtReactHost::evaluate(
    std::shared_ptr<const facebook::jsi::Buffer> script,
    std::string sourceUrl) {
  if (jsThread_ && !jsThread_->isCurrent()) {
    return onJs([&] { return evaluate(script, sourceUrl); });
  }
  if (!script) {
    impl_->lastError = QStringLiteral("No script to evaluate");
    return false;
  }
#if RNQNX_ENABLE_FRAME_TRACE
  TraceSpan trace(impl_->trace, TraceStage::Evaluate);
#endif
  // completeRoot schedules rendering for the end of an RN event-loop tick.
  // Evaluating directly in JSI bypasses that tick and can also re-enter React's
  // task scheduling while it is still assigning a callback node, so the script
  // runs as an RN task, which gets the microtask checkpoint and rendering.
  // scheduleWork runs that task before it returns only when the queue is
  // empty and no event loop is pending; see runScriptTask for the other case.
  if (impl_->runtimeExecutionDepth != 0) {
    impl_->lastError = QStringLiteral("Cannot re-enter an active JavaScript task");
    return false;
  }
  // RN reads and caches SourceCode.scriptURL during bundle initialization, so
  // it must be set before evaluation. A local path becomes an absolute file
  // URL; without one, a bundled asset resolves to file://assets/... and never
  // loads. Ported from 083c4bd (v1 integration).
  {
    const auto sourceLocation = QString::fromStdString(sourceUrl);
    impl_->scriptUrl = sourceLocation.isEmpty() || !QUrl(sourceLocation).scheme().isEmpty()
        ? sourceUrl
        : QUrl::fromLocalFile(QFileInfo(sourceLocation).absoluteFilePath())
              .toString(QUrl::FullyEncoded)
              .toStdString();
    if (const auto found = impl_->turboModules.find(std::string(QnxSourceCode::kModuleName));
        found != impl_->turboModules.end()) {
      if (auto source = std::dynamic_pointer_cast<QnxSourceCode>(found->second))
        source->setScriptUrl(impl_->scriptUrl);
    }
  }
  try {
    const auto previousTaskError = impl_->taskErrorSequence;
    const auto task = impl_->runScriptTask(std::move(script), std::move(sourceUrl));
    if (!task->ran) {
      impl_->lastError = QStringLiteral("The script did not run: the JavaScript event loop did not start");
      return false;
    }
    if (task->error) {
      std::rethrow_exception(task->error);
    }
    if (impl_->taskErrorSequence != previousTaskError) {
      // The script itself may succeed while its microtask checkpoint fails.
      // Keep the host error from that checkpoint rather than clearing it.
      return false;
    }
    impl_->lastError.clear();
    return true;
  } catch (const facebook::jsi::JSError& error) {
    impl_->lastError = QString::fromStdString(error.getMessage() + "\n" + error.getStack());
    return false;
  } catch (const std::exception& error) {
    impl_->lastError = QString::fromUtf8(error.what());
    return false;
  }
}

bool QtReactHost::hasComponent(const std::string& componentName) const {
  // JavaScript asks for the React view name; the registry holds the component
  // name. componentNameByReactViewName is React Native's own mapping, which
  // strips an RCT prefix and rewrites Text/VirtualText/ImageView
  // (componentregistry/componentNameByReactViewName.cpp).
  const auto unified =
      facebook::react::componentNameByReactViewName(componentName);

  // ComponentDescriptorRegistry offers no name-based existence check, and with
  // a fallback installed `at()` never throws, so it cannot answer this. The
  // answer therefore comes from the same list the registry factory registers —
  // see registeredComponentNames(), which both use.
  const auto names = registeredComponentNames();
  return std::find(names.begin(), names.end(), unified) != names.end();
}

const std::vector<JavaScriptError>& QtReactHost::javaScriptErrors() const {
  if (jsThread_ && !jsThread_->isCurrent()) {
    errorSnapshot_ = const_cast<QtReactHost*>(this)->onJs(
        [this] { return impl_->javaScriptErrors; });
    return errorSnapshot_;
  }
  return impl_->javaScriptErrors;
}

void QtReactHost::registerTurboModule(std::string name, TurboModuleFactory factory) {
  if (jsThread_ && !jsThread_->isCurrent()) {
    onJs([&] { registerTurboModule(std::move(name), std::move(factory)); });
    return;
  }
  if (!factory) {
    throw std::invalid_argument("TurboModule factory must be callable");
  }
  if (!impl_->extraTurboModules.emplace(std::move(name), std::move(factory)).second) {
    throw std::invalid_argument("TurboModule is already registered");
  }
}

void QtReactHost::setInitialURL(std::optional<std::string> url) {
  // The inbox is thread-safe; no hop to the JS thread is needed.
  impl_->linkingInbox->setInitialURL(std::move(url));
}

bool QtReactHost::deliverURL(const std::string& url) {
  return impl_->linkingInbox->deliver(url);
}

void QtReactHost::setOwnerPoster(QtSchedulerDelegate::OwnerPoster poster) {
  if (jsThread_) {
    // The host's own poster is what moves mounts to the GUI thread. Replacing
    // it would send them somewhere else.
    throw std::logic_error(
        "QtReactHost JS-thread mode installs its own owner poster (ADR-0021)");
  }
  impl_->delegate.setOwnerPoster(std::move(poster));
}

void QtReactHost::addTeardownHook(std::function<void()> hook) {
  if (jsThread_ && !jsThread_->isCurrent()) {
    onJs([&] { addTeardownHook(std::move(hook)); });
    return;
  }
  impl_->teardownHooks.push_back(std::move(hook));
}

void QtReactHost::setTurboModuleProvider(TurboModuleProvider provider) {
  if (jsThread_ && !jsThread_->isCurrent()) {
    onJs([&] { setTurboModuleProvider(std::move(provider)); });
    return;
  }
  impl_->turboModuleProvider = std::move(provider);
}

void QtReactHost::callFunctionOnModule(
    const std::string& moduleName,
    const std::string& methodName,
    folly::dynamic args,
    bool ifRegistered) {
  if (jsThread_ && !jsThread_->isCurrent()) {
    // Posted, not awaited. The module table is read on the JS thread.
    dispatchToJs([this, moduleName, methodName, args = std::move(args), ifRegistered]() mutable {
      callFunctionOnModule(moduleName, methodName, std::move(args), ifRegistered);
    });
    return;
  }
  auto* impl = impl_.get();
  impl_->runtimeScheduler->scheduleWork(
      [impl, moduleName, methodName, ifRegistered, args = std::move(args)](
          facebook::jsi::Runtime& runtime) {
        auto resolved = impl->resolvedCallableModules.find(moduleName);
        if (resolved == impl->resolvedCallableModules.end()) {
          const auto registered = impl->callableModules.find(moduleName);
          if (registered == impl->callableModules.end()) {
            if (ifRegistered) return;
            throw facebook::jsi::JSError(
                runtime, "Callable module " + moduleName + " is not registered");
          }
          // registerCallableModule always stores a factory: either React
          // Native's lazy `() => require(...)` or a wrapper returning the
          // object it was given (registerCallableModule.js:20-29).
          auto module = registered->second.asObject(runtime)
                            .asFunction(runtime)
                            .call(runtime)
                            .asObject(runtime);
          resolved = impl->resolvedCallableModules
                         .emplace(moduleName, std::move(module))
                         .first;
        }
        auto method = resolved->second.getProperty(runtime, methodName.c_str());
        if (!method.isObject() || !method.asObject(runtime).isFunction(runtime)) {
          throw facebook::jsi::JSError(
              runtime, moduleName + "." + methodName + " is not a function");
        }
        std::vector<facebook::jsi::Value> values;
        values.reserve(args.size());
        for (const auto& arg : args) {
          values.push_back(facebook::jsi::valueFromDynamic(runtime, arg));
        }
        method.asObject(runtime).asFunction(runtime).callWithThis(
            runtime,
            resolved->second,
            static_cast<const facebook::jsi::Value*>(values.data()),
            values.size());
      });
}

void QtReactHost::installGlobalEvalWithSourceUrl() {
  if (jsThread_ && !jsThread_->isCurrent()) {
    onJs([&] { installGlobalEvalWithSourceUrl(); });
    return;
  }
  auto& runtime = *impl_->runtime;
  runtime.global().setProperty(
      runtime,
      "globalEvalWithSourceUrl",
      facebook::jsi::Function::createFromHostFunction(
          runtime,
          facebook::jsi::PropNameID::forAscii(runtime, "globalEvalWithSourceUrl"),
          2,
          [](facebook::jsi::Runtime& jsRuntime,
             const facebook::jsi::Value& /*thisValue*/,
             const facebook::jsi::Value* args,
             size_t count) -> facebook::jsi::Value {
            if (count < 1 || !args[0].isString()) {
              throw facebook::jsi::JSError(
                  jsRuntime, "globalEvalWithSourceUrl requires a source string");
            }
            const std::string url = count > 1 && args[1].isString()
                ? args[1].asString(jsRuntime).utf8(jsRuntime)
                : std::string();
            return jsRuntime.evaluateJavaScript(
                std::make_shared<facebook::jsi::StringBuffer>(
                    args[0].asString(jsRuntime).utf8(jsRuntime)),
                url);
          }));
}

void QtReactHost::installTurboModuleBinding() {
  if (jsThread_ && !jsThread_->isCurrent()) {
    onJs([&] { installTurboModuleBinding(); });
    return;
  }
  // RN defines nativeModuleProxy as a read-only global for this runtime.
  // Keep the binding, module cache, and image observer across repeated requests.
  if (impl_->turboModuleBindingInstalled) return;

  // RN 0.88 deprecates this invoker in favor of ReactInstance's buffered
  // executor. This standalone synchronous host does not own a ReactInstance
  // or its callable-module queue. Keep RN's compatibility path, just as
  // ReactInstance::createJSCallInvoker() does with buffering disabled. Scope
  // the diagnostic to this exact use; migrating the host to a buffered JS
  // queue is a separate runtime change, not a reason to disable -Werror.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
  auto callInvoker =
      std::make_shared<facebook::react::RuntimeSchedulerCallInvoker>(
          impl_->runtimeScheduler);
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
  auto* impl = impl_.get();

  // View events must be forwarded even when JavaScript never looks up
  // ImageLoader. One host-owned subscription also avoids duplicate forwarding
  // when installation is requested again or the loader is created later.
  views::ImageLoadedNotifier::shared().unsubscribe(impl->imageLoadedSubscription);
  impl->imageLoadedSubscription = views::ImageLoadedNotifier::shared().subscribe(
      [callInvoker](const views::ImageLoadedEvent& event) {
        callInvoker->invokeAsync([event](facebook::jsi::Runtime& rt) { emitImageLoaded(rt, event); });
      });

  auto createModule = [callInvoker, impl](
          facebook::jsi::Runtime& /*jsRuntime*/,
          const std::string& name)
          -> std::shared_ptr<facebook::react::TurboModule> {
        if (const auto extra = impl->extraTurboModules.find(name);
            extra != impl->extraTurboModules.end()) {
          return extra->second(callInvoker);
        }
        if (impl->turboModuleProvider) {
          if (auto module = impl->turboModuleProvider(name, callInvoker)) {
            return module;
          }
        }

        // DevSettings.js imports NativeDevSettings, which calls
        // getEnforcing('DevSettings') at module load in release bundles too
        // (React Native's own RCTDevSettings exists in iOS release builds).
        // Without a development client the module accepts every call and
        // does nothing, which is what DevSettings promises in release.
        if (name == "DevSettings") {
          return makeDevSupportModule(name, callInvoker, {});
        }

        // Without this, every JavaScript error aborts the process: React
        // reaches for ExceptionsManager while reporting, getEnforcing throws,
        // and the throw escapes.
        if (name == QnxDeviceInfo::kModuleName) {
          // Dimensions reads this, and ScrollView reads Dimensions.
          return std::make_shared<QnxDeviceInfo>(callInvoker, impl->guiScreen, impl->windowReader);
        }

        if (name == QnxI18nManager::kModuleName) {
          // I18nManager.isRTL; Legend List and the drawer read it.
          return std::make_shared<QnxI18nManager>(callInvoker, impl->i18n);
        }

        if (name == QnxSourceCode::kModuleName) {
          // getDevServer and resolveAssetSource read scriptURL from this, so
          // <Image> cannot render without it. The value is the bundle the host
          // actually evaluated.
          return std::make_shared<QnxSourceCode>(callInvoker, impl->scriptUrl);
        }

        if (name == QnxExceptionsManager::kModuleName) {
          return std::make_shared<QnxExceptionsManager>(
              callInvoker, [impl](const JavaScriptError& error) {
                qWarning().noquote()
                    << (error.isFatal ? "[js fatal]" : "[js error]")
                    << QString::fromStdString(error.message) << '\n'
                    << QString::fromStdString(error.stack);
                impl->recordJavaScriptError(error);
              });
        }

        if (name == facebook::react::AnimatedModule::kModuleName) {
          // The render callback steps once per display frame (QtFrameClock),
          // the role Android's Choreographer plays. Both callbacks run on the
          // runtime's owner thread, where the module's methods are called.
          auto startOnRender =
              [impl, render = impl->animatedRender](
                  std::function<void()>&& onRender, bool /*isAsync*/) {
                render->onRender = std::move(onRender);
                if (render->hostAlive) impl->requestFrame();
              };
          auto stopOnRender = [render = impl->animatedRender](bool /*isAsync*/) {
            render->onRender = nullptr;
          };
          return std::make_shared<facebook::react::AnimatedModule>(
              callInvoker,
              std::make_shared<facebook::react::NativeAnimatedNodesManagerProvider>(
                  std::move(startOnRender), std::move(stopOnRender)));
        }

        if (name == rnqnx::runtime::QnxImageLoader::kModuleName) {
          return std::make_shared<rnqnx::runtime::QnxImageLoader>(callInvoker);
        }

        // No-op modules for platform APIs that are referenced by React Native
        // bundles but not wired to a QNX-native backend. Installing them
        // prevents getEnforcing from throwing during TurboModule resolution;
        // each method reports its unsupported status honestly.
        if (name == rnqnx::runtime::QnxWebSocketModule::kModuleName) {
          return std::make_shared<rnqnx::runtime::QnxWebSocketModule>(
              callInvoker);
        }
        if (name == rnqnx::runtime::QnxFileReaderModule::kModuleName) {
          return std::make_shared<rnqnx::runtime::QnxFileReaderModule>(
              callInvoker);
        }
        if (name == rnqnx::runtime::QnxSegmentFetcher::kModuleName) {
          return std::make_shared<rnqnx::runtime::QnxSegmentFetcher>(callInvoker);
        }

#if RNQNX_ENABLE_APP_STATE
        if (name == QnxAppStateModule::kModuleName) {
          // With a JS thread the module is made here, on that thread. Its Qt
          // observer is made on the GUI thread by a task posted from the
          // constructor, and JS reads an atomic cache (ADR-0021, ADR-0024).
          if (!impl->appStateModule) {
            impl->appStateModule = std::make_shared<QnxAppStateModule>(callInvoker);
          }
          return impl->appStateModule;
        }
#endif
#if RNQNX_ENABLE_ACCESSIBILITY_MANAGER
        if (name == QnxAccessibilityManagerModule::kModuleName) {
          // AccessibilityInfo.announceForAccessibility and the screen-reader
          // state. Qt work is posted to the GUI thread from the module.
          if (!impl->accessibilityManagerModule) {
            impl->accessibilityManagerModule = std::make_shared<QnxAccessibilityManagerModule>(callInvoker);
          }
          return impl->accessibilityManagerModule;
        }
#endif
        if (name == QnxLinkingModule::kModuleName) {
          // Linking: the launch URL and URLs delivered while running.
          if (!impl->linkingModule) {
            impl->linkingModule = std::make_shared<QnxLinkingModule>(callInvoker, impl->linkingInbox);
          }
          return impl->linkingModule;
        }

        // React Native's own generic C++ modules. Two of the modules this
        // platform needs come from here already implemented — microtasks and
        // idle callbacks, both backed by the RuntimeScheduler.
        return facebook::react::DefaultTurboModules::getTurboModule(
            name, callInvoker);
      };
  facebook::react::TurboModuleBinding::install(
      *impl_->runtime,
      [impl, createModule = std::move(createModule)](
          facebook::jsi::Runtime& runtime, const std::string& name) {
        if (const auto found = impl->turboModules.find(name); found != impl->turboModules.end())
          return found->second;
        auto module = createModule(runtime, name);
        if (module) impl->turboModules.emplace(name, module);
        return module;
      });
  impl_->turboModuleBindingInstalled = true;
}

void QtReactHost::installPlatformConstants() {
  if (jsThread_ && !jsThread_->isCurrent()) {
    onJs([&] { installPlatformConstants(); });
    return;
  }
  auto& runtime = *impl_->runtime;
  auto constants = facebook::jsi::Object(runtime);

  // Real values from the running system. On the development host that means
  // macOS; on the target it will mean QNX. Reporting the host truthfully is
  // better than reporting a QNX version this process cannot observe.
  const auto productVersion = QSysInfo::productVersion().toStdString();
  constants.setProperty(
      runtime,
      "osVersion",
      facebook::jsi::String::createFromUtf8(runtime, productVersion));
  constants.setProperty(
      runtime,
      "systemName",
      facebook::jsi::String::createFromUtf8(
          runtime, QSysInfo::productType().toStdString()));
  constants.setProperty(runtime, "isTesting", false);

  // The React Native version this platform is built against. CMake reads it
  // from the root package.json pin (cmake/RnqnxReactQt.cmake), so it cannot
  // drift from the installed package. A stable release reports a null
  // prerelease, matching React Native's own Platform.constants.
  auto version = facebook::jsi::Object(runtime);
  version.setProperty(runtime, "major", RNQNX_REACT_NATIVE_VERSION_MAJOR);
  version.setProperty(runtime, "minor", RNQNX_REACT_NATIVE_VERSION_MINOR);
  version.setProperty(runtime, "patch", RNQNX_REACT_NATIVE_VERSION_PATCH);
  constexpr std::string_view prerelease = RNQNX_REACT_NATIVE_VERSION_PRERELEASE;
  if (prerelease.empty()) {
    version.setProperty(runtime, "prerelease", facebook::jsi::Value::null());
  } else {
    version.setProperty(
        runtime,
        "prerelease",
        facebook::jsi::String::createFromUtf8(
            runtime, std::string(prerelease)));
  }
  constants.setProperty(runtime, "reactNativeVersion", version);

  runtime.global().setProperty(
      runtime, "__RNQNX_PLATFORM_CONSTANTS", constants);
}

void QtReactHost::installTimers() {
  if (jsThread_ && !jsThread_->isCurrent()) {
    onJs([&] { installTimers(); });
    return;
  }
  auto& runtime = *impl_->runtime;
  auto* impl = impl_.get();

  const auto makeSetTimer = [&runtime, impl](bool repeating) {
    return facebook::jsi::Function::createFromHostFunction(
        runtime,
        facebook::jsi::PropNameID::forAscii(
            runtime, repeating ? "setInterval" : "setTimeout"),
        2,
        [impl, repeating](
            facebook::jsi::Runtime& jsRuntime,
            const facebook::jsi::Value& /*thisValue*/,
            const facebook::jsi::Value* args,
            size_t count) -> facebook::jsi::Value {
          if (count < 1 || !args[0].isObject() ||
              !args[0].asObject(jsRuntime).isFunction(jsRuntime)) {
            throw facebook::jsi::JSError(
                jsRuntime, "setTimeout requires a function");
          }

          auto callback = std::make_shared<facebook::jsi::Function>(
              args[0].asObject(jsRuntime).asFunction(jsRuntime));
          const int delayMs = count > 1 && args[1].isNumber()
              ? static_cast<int>(args[1].getNumber())
              : 0;

          const int handle = ++impl->nextTimerHandle;
          auto timer = std::make_unique<QTimer>();
          timer->setSingleShot(!repeating);
          timer->setInterval(delayMs);
          QObject::connect(
              timer.get(), &QTimer::timeout, [impl, handle, callback, repeating]() {
                // The callback runs on the thread the timer fires on, which is
                // the thread that owns the event loop — the same thread that
                // owns this runtime.
                // Timer callbacks are JS tasks too. A direct JSI call skips
                // RN's microtask/rendering checkpoint and can strand updates.
                impl->runtimeScheduler->scheduleWork(
                    [callback](facebook::jsi::Runtime& runtime) {
                      callback->call(runtime);
                    });
                if (!repeating) {
                  impl->timers.erase(handle);
                }
              });
          timer->start();
          impl->timers.emplace(handle, std::move(timer));
          return facebook::jsi::Value(handle);
        });
  };

  const auto makeClearTimer = [&runtime, impl](const char* name) {
    return facebook::jsi::Function::createFromHostFunction(
        runtime,
        facebook::jsi::PropNameID::forAscii(runtime, name),
        1,
        [impl](
            facebook::jsi::Runtime& /*jsRuntime*/,
            const facebook::jsi::Value& /*thisValue*/,
            const facebook::jsi::Value* args,
            size_t count) -> facebook::jsi::Value {
          if (count >= 1 && args[0].isNumber()) {
            impl->timers.erase(static_cast<int>(args[0].getNumber()));
          }
          return facebook::jsi::Value::undefined();
        });
  };

  auto global = runtime.global();
  global.setProperty(runtime, "setTimeout", makeSetTimer(false));
  global.setProperty(runtime, "setInterval", makeSetTimer(true));
  global.setProperty(runtime, "clearTimeout", makeClearTimer("clearTimeout"));
  global.setProperty(runtime, "clearInterval", makeClearTimer("clearInterval"));
  // React Native's JavaScript treats these as interchangeable with timeouts.
  global.setProperty(runtime, "setImmediate", makeSetTimer(false));
  global.setProperty(
      runtime, "clearImmediate", makeClearTimer("clearImmediate"));
  // React Native's bridgeless setUpTimers.js leaves these to the host
  // (Libraries/Core/setUpTimers.js, `RN$Bridgeless`). Its own C++ host makes
  // requestAnimationFrame a zero-delay timer (ReactCommon/react/runtime/
  // TimerManager.cpp); this one waits for the next display frame (QtFrameClock)
  // and passes the frame's DOMHighResTimeStamp, as the web does.
  global.setProperty(
      runtime,
      "requestAnimationFrame",
      facebook::jsi::Function::createFromHostFunction(
          runtime,
          facebook::jsi::PropNameID::forAscii(runtime, "requestAnimationFrame"),
          1,
          [impl](facebook::jsi::Runtime& jsRuntime,
                 const facebook::jsi::Value& /*thisValue*/,
                 const facebook::jsi::Value* args,
                 size_t count) -> facebook::jsi::Value {
            if (count < 1 || !args[0].isObject() ||
                !args[0].asObject(jsRuntime).isFunction(jsRuntime)) {
              throw facebook::jsi::JSError(
                  jsRuntime, "requestAnimationFrame requires a function");
            }
            const int handle = ++impl->nextTimerHandle;
            impl->frameCallbacks.emplace(
                handle,
                std::make_shared<facebook::jsi::Function>(
                    args[0].asObject(jsRuntime).asFunction(jsRuntime)));
            impl->requestFrame();
            return facebook::jsi::Value(handle);
          }));
  global.setProperty(
      runtime,
      "cancelAnimationFrame",
      facebook::jsi::Function::createFromHostFunction(
          runtime,
          facebook::jsi::PropNameID::forAscii(runtime, "cancelAnimationFrame"),
          1,
          [impl](facebook::jsi::Runtime& /*jsRuntime*/,
                 const facebook::jsi::Value& /*thisValue*/,
                 const facebook::jsi::Value* args,
                 size_t count) -> facebook::jsi::Value {
            if (count >= 1 && args[0].isNumber()) {
              const int handle = static_cast<int>(args[0].getNumber());
              impl->frameCallbacks.erase(handle);
              if (const auto due = impl->dueFrameCallbacks.find(handle);
                  due != impl->dueFrameCallbacks.end()) {
                due->second->callback.reset();
                impl->dueFrameCallbacks.erase(due);
              }
            }
            return facebook::jsi::Value::undefined();
          }));
}

void QtReactHost::pumpEvents() {
  if (jsThread_ && !jsThread_->isCurrent()) {
    // JS timers fire on the JS thread's own loop. Run one pass of it, which
    // also waits for work queued before this call, then one on this thread.
    jsThread_->call([] {
      if (auto* application = QCoreApplication::instance()) {
        application->processEvents();
      }
    });
  }
  if (auto* application = QCoreApplication::instance()) {
    application->processEvents();
  }
}

void QtReactHost::installComponentProvider() {
  if (jsThread_ && !jsThread_->isCurrent()) {
    onJs([&] { installComponentProvider(); });
    return;
  }
  facebook::react::bindHasComponentProvider(
      *impl_->runtime, [this](const std::string& name) {
        return hasComponent(name);
      });
}

bool QtReactHost::hasFabricUIManager() {
  if (jsThread_ && !jsThread_->isCurrent()) {
    return onJs([&] { return hasFabricUIManager(); });
  }
  auto& runtime = *impl_->runtime;
  const auto value = runtime.global().getProperty(runtime, "nativeFabricUIManager");
  return !value.isUndefined() && !value.isNull();
}

namespace {

facebook::react::LayoutConstraints makeLayoutConstraints(
    float width,
    float height,
    const I18nState& i18n) {
  facebook::react::LayoutConstraints constraints;
  // A surface's viewport is fixed by its host window. A zero minimum allows
  // Yoga to shrink-wrap the root, leaving flex and percentage children with
  // an intrinsic-width viewport instead of the supplied surface dimensions.
  constraints.minimumSize = {.width = width, .height = height};
  constraints.maximumSize = {.width = width, .height = height};
  // SurfaceHandler.cpp:43 asserts the direction is set, and it defaults to
  // Undefined, so this must happen before start().
  // Right to left when I18nManager.isRTL is, as on Android and iOS.
  constraints.layoutDirection = i18n.isRTL()
      ? facebook::react::LayoutDirection::RightToLeft
      : facebook::react::LayoutDirection::LeftToRight;
  return constraints;
}

facebook::react::LayoutContext makeLayoutContext(const I18nState& i18n) {
  facebook::react::LayoutContext context;
  context.swapLeftAndRightInRTL = i18n.swapLeftAndRightInRTL;
  return context;
}

}  // namespace

void QtReactHost::startSurface(
    SurfaceId surfaceId,
    const std::string& moduleName,
    float width,
    float height) {
  startSurface(surfaceId, moduleName, width, height, folly::dynamic::object());
}

void QtReactHost::startSurface(
    SurfaceId surfaceId,
    const std::string& moduleName,
    float width,
    float height,
    folly::dynamic initialProps) {
  if (jsThread_ && !jsThread_->isCurrent()) {
    onJs([&] { startSurface(surfaceId, moduleName, width, height, std::move(initialProps)); });
    return;
  }
#if RNQNX_ENABLE_FRAME_TRACE
  const auto generation = impl_->trace ? impl_->trace->nextId() : 0;
  TraceSpan trace(impl_->trace, TraceStage::SurfaceStart, surfaceId, generation);
#endif
  auto handler = std::make_unique<SurfaceHandler>(moduleName, surfaceId);
  impl_->scheduler->registerSurface(*handler);
  handler->setProps(initialProps);
  handler->constraintLayout(
      makeLayoutConstraints(width, height, impl_->i18n), makeLayoutContext(impl_->i18n));
  handler->start();
  impl_->surfaces.emplace(surfaceId, std::move(handler));
#if RNQNX_ENABLE_FRAME_TRACE
  if (impl_->trace) impl_->surfaceGenerations[surfaceId] = generation;
#endif
}

void QtReactHost::startEmptySurface(
    SurfaceId surfaceId,
    float width,
    float height) {
  if (jsThread_ && !jsThread_->isCurrent()) {
    onJs([&] { startEmptySurface(surfaceId, width, height); });
    return;
  }
  // See the header: stopping the surface calls RN$stopSurface even when no
  // React app was ever started. Defining it only if absent means a real bundle's
  // implementation always wins.
  evaluate(
      "if (typeof globalThis.RN$stopSurface !== 'function') {"
      "  globalThis.RN$stopSurface = function () {};"
      "}",
      "rnqnx-empty-surface-shim.js");

#if RNQNX_ENABLE_FRAME_TRACE
  const auto generation = impl_->trace ? impl_->trace->nextId() : 0;
  TraceSpan trace(impl_->trace, TraceStage::SurfaceStart, surfaceId, generation);
#endif
  auto handler = std::make_unique<SurfaceHandler>("", surfaceId);
  impl_->scheduler->registerSurface(*handler);

  handler->constraintLayout(
      makeLayoutConstraints(width, height, impl_->i18n), makeLayoutContext(impl_->i18n));
  handler->start();

  impl_->surfaces.emplace(surfaceId, std::move(handler));
#if RNQNX_ENABLE_FRAME_TRACE
  if (impl_->trace) impl_->surfaceGenerations[surfaceId] = generation;
#endif
}

void QtReactHost::resizeSurface(SurfaceId surfaceId, float width, float height) {
  if (jsThread_ && !jsThread_->isCurrent()) {
    // Driven by window resize: queue it. Waiting here would freeze the GUI for
    // as long as JavaScript is busy.
    dispatchToJs([this, surfaceId, width, height] { resizeSurface(surfaceId, width, height); });
    return;
  }
  const auto found = impl_->surfaces.find(surfaceId);
  if (found == impl_->surfaces.end() || width <= 0 || height <= 0) {
    return;
  }
  found->second->constraintLayout(
      makeLayoutConstraints(width, height, impl_->i18n), makeLayoutContext(impl_->i18n));
}

void QtReactHost::setWindowSize(float width, float height, float scale) {
  if (width <= 0 || height <= 0) return;
  // QScreen belongs to the GUI thread, so read it on the caller, then hand the
  // numbers to the thread that owns the runtime. A resize handler must not
  // wait for JavaScript, so this is posted.
  double screenWidth = width;
  double screenHeight = height;
  if (const auto* screen = QGuiApplication::primaryScreen()) {
    screenWidth = screen->geometry().width();
    screenHeight = screen->geometry().height();
  }
  if (jsThread_ && !jsThread_->isCurrent()) {
    dispatchToJs([this, width, height, scale, screenWidth, screenHeight] {
      applyWindowSize(width, height, scale, screenWidth, screenHeight);
    });
    return;
  }
  applyWindowSize(width, height, scale, screenWidth, screenHeight);
}

void QtReactHost::applyWindowSize(
    float width, float height, float scale, double screenWidth, double screenHeight) {
  if (impl_->windowWidth == width && impl_->windowHeight == height && impl_->windowScale == scale) {
    return;
  }
  impl_->windowWidth = width;
  impl_->windowHeight = height;
  impl_->windowScale = scale;
  // The shape Dimensions.set reads: { window, screen }, each with width,
  // height, scale and fontScale. The screen keeps the device's size.
  const auto metrics = [scale](double w, double h) {
    return folly::dynamic::object("width", w)("height", h)("scale", scale)("fontScale", 1.0);
  };
  callFunctionOnModule(
      "RCTDeviceEventEmitter", "emit",
      folly::dynamic::array(
          "didUpdateDimensions",
          folly::dynamic::object("window", metrics(width, height))(
              "screen", metrics(screenWidth, screenHeight))),
      /*ifRegistered=*/true);
}

void QtReactHost::stopSurface(SurfaceId surfaceId) {
  if (jsThread_ && !jsThread_->isCurrent()) {
    onJs([&] { stopSurface(surfaceId); });
    return;
  }
#if RNQNX_ENABLE_FRAME_TRACE
  const auto generation = impl_->surfaceGenerations.find(surfaceId);
  TraceSpan trace(impl_->trace, TraceStage::SurfaceStop, surfaceId,
                  generation == impl_->surfaceGenerations.end() ? 0 : generation->second);
#endif
  const auto found = impl_->surfaces.find(surfaceId);
  if (found == impl_->surfaces.end()) {
    return;
  }

  if (found->second->getStatus() == SurfaceHandler::Status::Running) {
    found->second->stop();
  }
  impl_->scheduler->unregisterSurface(*found->second);
  impl_->surfaces.erase(found);
#if RNQNX_ENABLE_FRAME_TRACE
  impl_->surfaceGenerations.erase(surfaceId);
#endif
}

bool QtReactHost::commit(
    SurfaceId surfaceId,
    const std::vector<std::shared_ptr<const ShadowNode>>& children) {
  if (jsThread_ && !jsThread_->isCurrent()) {
    return onJs([&] { return commit(surfaceId, children); });
  }
  bool committed = false;

  impl_->scheduler->getUIManager()->getShadowTreeRegistry().visit(
      surfaceId, [&](const facebook::react::ShadowTree& shadowTree) {
        shadowTree.commit(
            [&](const facebook::react::RootShadowNode& oldRootShadowNode) {
              return std::static_pointer_cast<facebook::react::RootShadowNode>(
                  oldRootShadowNode.ShadowNode::clone(
                      facebook::react::ShadowNodeFragment{
                          .props = facebook::react::ShadowNodeFragment::
                              propsPlaceholder(),
                          .children = std::make_shared<
                              const std::vector<std::shared_ptr<const ShadowNode>>>(
                              children),
                      }));
            },
            {});
        committed = true;
      });

  if (!committed) {
    impl_->lastError =
        QStringLiteral("No shadow tree is registered for surface %1")
            .arg(surfaceId);
  }
  return committed;
}

}  // namespace rnqnx::runtime
