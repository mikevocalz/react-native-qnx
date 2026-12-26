// SPDX-License-Identifier: MIT
#include "react-native-qnx/runtime/QnxLinkingModule.h"

#include <atomic>
#include <cctype>
#include <cmath>
#include <deque>
#include <utility>

namespace rnqnx::runtime {
namespace jsi = facebook::jsi;
namespace react = facebook::react;

namespace {
constexpr std::size_t kMaxURLBytes = 4096;
constexpr std::size_t kMaxPending = 64;
constexpr const char* kUnsupportedCode = "E_LINKING_UNSUPPORTED";

jsi::Value settled(jsi::Runtime& runtime, const char* how, jsi::Value value) {
  auto promise = runtime.global().getPropertyAsObject(runtime, "Promise");
  return promise.getPropertyAsFunction(runtime, how).callWithThis(runtime, promise, std::move(value));
}

jsi::Value rejected(jsi::Runtime& runtime, const std::string& message) {
  auto error = runtime.global()
                   .getPropertyAsFunction(runtime, "Error")
                   .callAsConstructor(runtime, jsi::String::createFromUtf8(runtime, message))
                   .asObject(runtime);
  error.setProperty(runtime, "code", jsi::String::createFromAscii(runtime, kUnsupportedCode));
  return settled(runtime, "reject", std::move(error));
}

std::string requireURL(jsi::Runtime& runtime, const jsi::Value* args, size_t count, const char* method) {
  if (count < 1 || !args[0].isString()) {
    throw jsi::JSError(runtime, std::string("LinkingManager.") + method + ": expected a URL string");
  }
  return args[0].asString(runtime).utf8(runtime);
}
}  // namespace

bool isAcceptableLinkURL(const std::string& url) {
  if (url.empty() || url.size() > kMaxURLBytes) return false;
  const auto colon = url.find(':');
  if (colon == std::string::npos || colon == 0) return false;
  if (!std::isalpha(static_cast<unsigned char>(url[0]))) return false;
  for (std::size_t i = 1; i < colon; ++i) {
    const auto c = static_cast<unsigned char>(url[i]);
    if (!std::isalnum(c) && c != '+' && c != '-' && c != '.') return false;
  }
  for (const char ch : url) {
    const auto c = static_cast<unsigned char>(ch);
    if (c <= 0x20 || c == 0x7f) return false;
  }
  return true;
}

void QnxLinkingInbox::setInitialURL(std::optional<std::string> url) {
  if (url && !isAcceptableLinkURL(*url)) url.reset();
  const std::lock_guard<std::mutex> lock(mutex_);
  initial_ = std::move(url);
}

std::optional<std::string> QnxLinkingInbox::initialURL() const {
  const std::lock_guard<std::mutex> lock(mutex_);
  return initial_;
}

bool QnxLinkingInbox::deliver(const std::string& url) {
  if (!isAcceptableLinkURL(url)) return false;
  Listener listener;
  {
    const std::lock_guard<std::mutex> lock(mutex_);
    if (!listener_) {
      if (pending_.size() == kMaxPending) pending_.erase(pending_.begin());
      pending_.push_back(url);
      return true;
    }
    listener = listener_;
  }
  listener(url);
  return true;
}

void QnxLinkingInbox::setListener(Listener listener) {
  std::vector<std::string> kept;
  {
    const std::lock_guard<std::mutex> lock(mutex_);
    listener_ = listener;
    if (listener_) kept.swap(pending_);
  }
  for (const auto& url : kept) listener(url);
}

struct QnxLinkingModule::Impl {
  Impl(std::shared_ptr<react::CallInvoker> invoker, std::shared_ptr<QnxLinkingInbox> box)
      : jsInvoker(std::move(invoker)), inbox(std::move(box)) {}

  // JS thread. Emits now when JavaScript listens, else keeps the URL until it does.
  void received(jsi::Runtime& runtime, std::string url) {
    if (!open) return;
    if (listeners == 0) {
      if (waiting.size() == kMaxPending) waiting.pop_front();
      waiting.push_back(std::move(url));
      return;
    }
    emit(runtime, url);
  }

  void emit(jsi::Runtime& runtime, const std::string& url) {
    auto emitter = runtime.global().getProperty(runtime, "__rctDeviceEventEmitter");
    if (!emitter.isObject()) return;
    auto object = emitter.asObject(runtime);
    jsi::Object payload(runtime);
    payload.setProperty(runtime, "url", jsi::String::createFromUtf8(runtime, url));
    object.getPropertyAsFunction(runtime, "emit")
        .callWithThis(runtime, object, jsi::String::createFromAscii(runtime, "url"), std::move(payload));
  }

  void flush(jsi::Runtime& runtime) {
    while (open && listeners > 0 && !waiting.empty()) {
      const std::string url = std::move(waiting.front());
      waiting.pop_front();
      emit(runtime, url);
    }
  }

  std::shared_ptr<react::CallInvoker> jsInvoker;
  std::shared_ptr<QnxLinkingInbox> inbox;
  // JS thread only.
  bool open{true};
  double listeners{0};
  std::deque<std::string> waiting;
  // Read from the producer thread before posting.
  std::atomic<bool> accepting{true};
};

QnxLinkingModule::QnxLinkingModule(std::shared_ptr<react::CallInvoker> jsInvoker,
                                   std::shared_ptr<QnxLinkingInbox> inbox)
    : react::TurboModule(kModuleName, jsInvoker), impl_(std::make_shared<Impl>(jsInvoker, std::move(inbox))) {
  const std::weak_ptr<Impl> weak = impl_;
  impl_->inbox->setListener([weak](const std::string& url) {
    const auto live = weak.lock();
    if (!live || !live->accepting.load(std::memory_order_acquire)) return;
    live->jsInvoker->invokeAsync([weak, url](jsi::Runtime& runtime) {
      if (const auto target = weak.lock()) target->received(runtime, url);
    });
  });
  methodMap_["getInitialURL"] = MethodMetadata{0, getInitialURL};
  methodMap_["canOpenURL"] = MethodMetadata{1, canOpenURL};
  methodMap_["openURL"] = MethodMetadata{1, openURL};
  methodMap_["openSettings"] = MethodMetadata{0, openURL};
  methodMap_["addListener"] = MethodMetadata{1, addListener};
  methodMap_["removeListeners"] = MethodMetadata{1, removeListeners};
}

QnxLinkingModule::~QnxLinkingModule() { invalidate(); }

void QnxLinkingModule::invalidate() noexcept {
  if (!impl_ || !impl_->open) return;
  impl_->open = false;
  impl_->accepting.store(false, std::memory_order_release);
  impl_->waiting.clear();
  impl_->inbox->setListener(nullptr);
}

jsi::Value QnxLinkingModule::getInitialURL(jsi::Runtime& runtime, react::TurboModule& module, const jsi::Value*,
                                           size_t) {
  const auto url = static_cast<QnxLinkingModule&>(module).impl_->inbox->initialURL();
  return settled(runtime, "resolve",
                 url ? jsi::Value(jsi::String::createFromUtf8(runtime, *url)) : jsi::Value::null());
}

jsi::Value QnxLinkingModule::canOpenURL(jsi::Runtime& runtime, react::TurboModule&, const jsi::Value* args,
                                        size_t count) {
  requireURL(runtime, args, count, "canOpenURL");
  return settled(runtime, "resolve", jsi::Value(false));
}

jsi::Value QnxLinkingModule::openURL(jsi::Runtime& runtime, react::TurboModule&, const jsi::Value* args,
                                     size_t count) {
  if (count == 0) return rejected(runtime, "Linking.openSettings is not available on this platform.");
  const auto url = requireURL(runtime, args, count, "openURL");
  return rejected(runtime, "Linking.openURL cannot start another app on this platform (" + url + ").");
}

jsi::Value QnxLinkingModule::addListener(jsi::Runtime& runtime, react::TurboModule& module, const jsi::Value* args,
                                         size_t count) {
  if (count < 1 || !args[0].isString() || args[0].asString(runtime).utf8(runtime) != "url") {
    throw jsi::JSError(runtime, "LinkingManager.addListener: the only event is 'url'");
  }
  auto& impl = *static_cast<QnxLinkingModule&>(module).impl_;
  impl.listeners += 1;
  // NativeEventEmitter calls this before it subscribes to the device event
  // emitter, so kept URLs go out on a later turn, not from inside this call.
  if (!impl.waiting.empty()) {
    const std::weak_ptr<Impl> weak = static_cast<QnxLinkingModule&>(module).impl_;
    impl.jsInvoker->invokeAsync([weak](jsi::Runtime& rt) {
      if (const auto live = weak.lock()) live->flush(rt);
    });
  }
  (void)runtime;
  return jsi::Value::undefined();
}

jsi::Value QnxLinkingModule::removeListeners(jsi::Runtime& runtime, react::TurboModule& module,
                                             const jsi::Value* args, size_t count) {
  if (count < 1 || !args[0].isNumber()) {
    throw jsi::JSError(runtime, "LinkingManager.removeListeners: expected a count");
  }
  const double removed = args[0].asNumber();
  if (!std::isfinite(removed) || removed < 0 || std::floor(removed) != removed) {
    throw jsi::JSError(runtime, "LinkingManager.removeListeners: expected a non-negative integer");
  }
  auto& impl = *static_cast<QnxLinkingModule&>(module).impl_;
  impl.listeners = removed >= impl.listeners ? 0 : impl.listeners - removed;
  return jsi::Value::undefined();
}

}  // namespace rnqnx::runtime
