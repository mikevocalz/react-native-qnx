// SPDX-License-Identifier: MIT
#include "react-native-qnx/runtime/QnxAccessibilityManagerModule.h"

#include "react-native-qnx/fabric/QtAccessibilityEvents.h"

#include <QAccessible>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QThread>
#include <QWindow>
#include <atomic>
#include <memory>
#include <string>

namespace rnqnx::runtime {
namespace jsi = facebook::jsi;
namespace react = facebook::react;

namespace {
// The window an announcement belongs to: the focused one, else the first.
QWindow* announcementWindow() {
  if (auto* focused = QGuiApplication::focusWindow()) return focused;
  const auto windows = QGuiApplication::topLevelWindows();
  return windows.isEmpty() ? nullptr : windows.first();
}

void postToGui(std::function<void()> work) {
  auto* application = QCoreApplication::instance();
  if (!application) return;
  if (QThread::currentThread() == application->thread()) {
    work();
    return;
  }
  QMetaObject::invokeMethod(application, std::move(work), Qt::QueuedConnection);
}

bool isFunction(jsi::Runtime& runtime, const jsi::Value& value) {
  return value.isObject() && value.asObject(runtime).isFunction(runtime);
}

void requireCallbacks(jsi::Runtime& runtime, const jsi::Value* args, size_t count) {
  if (count != 2 || !isFunction(runtime, args[0]) || !isFunction(runtime, args[1])) {
    throw jsi::JSError(runtime, "AccessibilityManager: expected success and error callbacks");
  }
}

// Grayscale, invert colors and reduce motion: settings that Linux desktops
// have (GNOME's reduced animations and color filters, for example) but that
// Qt exposes no API for. Answering `false` could be wrong, so the query fails
// with a typed error, as AccessibilityInfo rejects when the module is missing.
constexpr const char* kUnsupportedCode = "E_UNSUPPORTED";
}  // namespace

struct QnxAccessibilityManagerModule::Impl {
  // Lives on the GUI thread: installed, called and removed there.
  struct Observer final : QAccessible::ActivationObserver {
    std::weak_ptr<Impl> owner;
    void accessibilityActiveChanged(bool active) override {
      if (const auto live = owner.lock()) live->changed(active);
    }
  };
  struct GuiSide {
    std::unique_ptr<Observer> observer;
    ~GuiSide() {
      if (observer) QAccessible::removeActivationObserver(observer.get());
    }
  };

  explicit Impl(std::shared_ptr<react::CallInvoker> invoker)
      : jsInvoker(std::move(invoker)), gui(std::make_shared<GuiSide>()) {}

  // GUI thread. Tells JS through the device event emitter, as iOS does.
  void changed(bool active) {
    if (!open.load(std::memory_order_acquire) ||
        screenReader.exchange(active, std::memory_order_acq_rel) == active) {
      return;
    }
    const std::weak_ptr<Impl> weak = self;
    jsInvoker->invokeAsync([weak, active](jsi::Runtime& runtime) {
      const auto live = weak.lock();
      if (!live || !live->open.load(std::memory_order_acquire)) return;
      auto emitter = runtime.global().getProperty(runtime, "__rctDeviceEventEmitter");
      if (!emitter.isObject()) return;
      auto object = emitter.asObject(runtime);
      object.getPropertyAsFunction(runtime, "emit")
          .callWithThis(runtime, object, jsi::String::createFromAscii(runtime, "screenReaderChanged"),
                        jsi::Value(active));
    });
  }

  std::shared_ptr<react::CallInvoker> jsInvoker;
  std::weak_ptr<Impl> self;
  std::shared_ptr<GuiSide> gui;
  std::atomic<bool> screenReader{false};
  std::atomic<bool> open{true};
};

QnxAccessibilityManagerModule::QnxAccessibilityManagerModule(std::shared_ptr<react::CallInvoker> jsInvoker)
    : react::TurboModule(kModuleName, jsInvoker), impl_(std::make_shared<Impl>(jsInvoker)) {
  impl_->self = impl_;
  const std::weak_ptr<Impl> weak = impl_;
  const auto gui = impl_->gui;
  // Install on the GUI thread, then read: a change in between is not lost.
  postToGui([weak, gui] {
    const auto live = weak.lock();
    if (!live || !live->open.load(std::memory_order_acquire) || gui->observer) return;
    gui->observer = std::make_unique<Impl::Observer>();
    gui->observer->owner = weak;
    QAccessible::installActivationObserver(gui->observer.get());
    // Through changed(), not a plain store: a query answered before this ran
    // said false, so an active reader must also reach JS as a change event.
    live->changed(QAccessible::isActive());
  });
  // iOS-only settings with no counterpart on QNX or Linux desktops. React
  // Native's own AccessibilityInfo answers `false` for these on Android, the
  // other platform without them, and this module does the same.
  for (const char* name : {"getCurrentBoldTextState", "getCurrentDarkerSystemColorsState",
                           "getCurrentPrefersCrossFadeTransitionsState", "getCurrentReduceTransparencyState"}) {
    methodMap_[name] = MethodMetadata{2, currentFalse};
  }
  for (const char* name : {"getCurrentGrayscaleState", "getCurrentInvertColorsState", "getCurrentReduceMotionState"}) {
    methodMap_[name] = MethodMetadata{2, unsupported};
  }
  methodMap_["getCurrentVoiceOverState"] = MethodMetadata{2, currentScreenReader};
  // Documented no-ops. Content size multipliers scale iOS Dynamic Type, which
  // has no QNX or Qt source. setAccessibilityFocus is the legacy (deprecated)
  // AccessibilityInfo.setAccessibilityFocus path; on Fabric the supported path
  // is sendAccessibilityEvent(ref, 'focus'), which QtSchedulerDelegate handles.
  methodMap_["setAccessibilityContentSizeMultipliers"] = MethodMetadata{1, ignore};
  methodMap_["setAccessibilityFocus"] = MethodMetadata{1, ignore};
  methodMap_["announceForAccessibility"] = MethodMetadata{1, announce};
  methodMap_["announceForAccessibilityWithOptions"] = MethodMetadata{2, announce};
}

QnxAccessibilityManagerModule::~QnxAccessibilityManagerModule() {
  invalidate();
}

void QnxAccessibilityManagerModule::invalidate() noexcept {
  if (!impl_) return;
  impl_->open.store(false, std::memory_order_release);
  // The observer is removed by ~GuiSide on the GUI thread: here when this is
  // the GUI thread, otherwise when the posted task releases the last owner.
  auto gui = std::move(impl_->gui);
  if (gui) postToGui([gui = std::move(gui)]() mutable { gui.reset(); });
}

jsi::Value QnxAccessibilityManagerModule::currentFalse(jsi::Runtime& runtime, react::TurboModule&,
                                                       const jsi::Value* args, size_t count) {
  requireCallbacks(runtime, args, count);
  args[0].asObject(runtime).asFunction(runtime).call(runtime, false);
  return jsi::Value::undefined();
}

jsi::Value QnxAccessibilityManagerModule::unsupported(jsi::Runtime& runtime, react::TurboModule&,
                                                      const jsi::Value* args, size_t count) {
  requireCallbacks(runtime, args, count);
  auto error = runtime.global()
                   .getPropertyAsFunction(runtime, "Error")
                   .callAsConstructor(runtime, jsi::String::createFromAscii(
                                                   runtime, "AccessibilityManager: this setting is not "
                                                            "available on this platform (Qt has no source for it)"))
                   .asObject(runtime);
  error.setProperty(runtime, "code", jsi::String::createFromAscii(runtime, kUnsupportedCode));
  args[1].asObject(runtime).asFunction(runtime).call(runtime, std::move(error));
  return jsi::Value::undefined();
}

jsi::Value QnxAccessibilityManagerModule::currentScreenReader(jsi::Runtime& runtime, react::TurboModule& module,
                                                              const jsi::Value* args, size_t count) {
  requireCallbacks(runtime, args, count);
  const bool active = static_cast<QnxAccessibilityManagerModule&>(module).impl_->screenReader.load(
      std::memory_order_acquire);
  args[0].asObject(runtime).asFunction(runtime).call(runtime, active);
  return jsi::Value::undefined();
}

jsi::Value QnxAccessibilityManagerModule::ignore(jsi::Runtime&, react::TurboModule&, const jsi::Value*, size_t) {
  return jsi::Value::undefined();
}

jsi::Value QnxAccessibilityManagerModule::announce(jsi::Runtime& runtime, react::TurboModule& module,
                                                   const jsi::Value* args, size_t count) {
  if (count < 1 || !args[0].isString()) {
    throw jsi::JSError(runtime, "AccessibilityManager: announcement must be a string");
  }
  const auto message = QString::fromStdString(args[0].asString(runtime).utf8(runtime));
  // options.priority "high" interrupts (assertive); "low", "default" and
  // `queue` map to polite, the only other politeness Qt has.
  bool assertive = false;
  if (count > 1 && args[1].isObject()) {
    const auto priority = args[1].asObject(runtime).getProperty(runtime, "priority");
    assertive = priority.isString() && priority.asString(runtime).utf8(runtime) == "high";
  }
  if (!static_cast<QnxAccessibilityManagerModule&>(module).impl_->open.load(std::memory_order_acquire)) {
    return jsi::Value::undefined();
  }
  postToGui([message, assertive] {
    if (auto* window = announcementWindow()) fabric::announceForAccessibility(*window, message, assertive);
  });
  return jsi::Value::undefined();
}

}  // namespace rnqnx::runtime
