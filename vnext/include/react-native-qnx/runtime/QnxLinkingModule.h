// SPDX-License-Identifier: MIT
#pragma once

#include <ReactCommon/TurboModule.h>

#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace rnqnx::runtime {

/// True for a URL the host accepts as deep-link input: an RFC 3986 scheme
/// (`photos:`, `https:`), at most 4096 bytes, and no control characters or
/// spaces. Applies to launch URLs, runtime deliveries and the one-instance
/// socket alike, so nothing else reaches JavaScript.
bool isAcceptableLinkURL(const std::string& url);

/// URLs the host has been asked to open, shared by QtReactHost (producer, any
/// thread) and the LinkingManager module (consumer, JS thread). URLs that
/// arrive while no module listens are kept, in order, up to 64, and handed to
/// the next listener; older ones are dropped first.
class QnxLinkingInbox {
 public:
  using Listener = std::function<void(const std::string& url)>;

  void setInitialURL(std::optional<std::string> url);
  std::optional<std::string> initialURL() const;

  /// Delivers a URL. Returns false (and drops it) when it is not acceptable.
  bool deliver(const std::string& url);

  /// Installs the single consumer. Kept URLs are passed to it before this
  /// returns. Pass nullptr to remove it.
  void setListener(Listener listener);

 private:
  mutable std::mutex mutex_;
  std::optional<std::string> initial_;
  std::vector<std::string> pending_;
  Listener listener_;
};

/// React Native's LinkingManager (NativeLinkingManager spec,
/// react-native/src/private/specs_DEPRECATED/modules/NativeLinkingManager.js),
/// the module Linking uses on every platform but Android.
///
/// - getInitialURL resolves the launch URL the host was given, or null.
/// - URLs delivered while the app runs are emitted as `url` events
///   (`{url}`) through the device event emitter once JavaScript listens.
/// - canOpenURL resolves false and openURL / openSettings reject with code
///   "E_LINKING_UNSUPPORTED": the host has no way to start another app.
///
/// Construct, call and invalidate on the runtime's thread.
class QnxLinkingModule final : public facebook::react::TurboModule {
 public:
  static constexpr const char* kModuleName = "LinkingManager";
  QnxLinkingModule(std::shared_ptr<facebook::react::CallInvoker> jsInvoker,
                   std::shared_ptr<QnxLinkingInbox> inbox);
  ~QnxLinkingModule() override;

  /// Stop receiving URLs and drop pending events before Hermes is destroyed.
  void invalidate() noexcept;

 private:
  struct Impl;
  std::shared_ptr<Impl> impl_;

  static facebook::jsi::Value getInitialURL(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                            const facebook::jsi::Value*, size_t);
  static facebook::jsi::Value canOpenURL(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                         const facebook::jsi::Value*, size_t);
  static facebook::jsi::Value openURL(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                      const facebook::jsi::Value*, size_t);
  static facebook::jsi::Value addListener(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                          const facebook::jsi::Value*, size_t);
  static facebook::jsi::Value removeListeners(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                              const facebook::jsi::Value*, size_t);
};

}  // namespace rnqnx::runtime
