// SPDX-License-Identifier: MIT
#pragma once

#include <ReactCommon/TurboModule.h>
#include <memory>

namespace rnqnx::runtime {

/// React Native's AccessibilityManager (NativeAccessibilityManager spec), the
/// module AccessibilityInfo uses on every platform but Android. Announcements
/// become QAccessibleAnnouncementEvent on the GUI thread; the screen-reader
/// state is QAccessible::isActive(), which is true while an assistive
/// technology client (AT-SPI on Linux, VoiceOver on macOS) is attached. QNX
/// has no such client, so there it reports false and announcements go nowhere.
/// Bold text, grayscale, invert colors, reduce motion and reduce transparency
/// have no Qt or QNX source and report false. Construct, call and invalidate
/// on the runtime's thread; Qt work is posted to the GUI thread.
class QnxAccessibilityManagerModule final : public facebook::react::TurboModule {
 public:
  static constexpr const char* kModuleName = "AccessibilityManager";
  explicit QnxAccessibilityManagerModule(std::shared_ptr<facebook::react::CallInvoker> jsInvoker);
  ~QnxAccessibilityManagerModule() override;

  /// Stop observing Qt and drop pending events before Hermes is destroyed.
  void invalidate() noexcept;

 private:
  struct Impl;
  std::shared_ptr<Impl> impl_;

  static facebook::jsi::Value currentFalse(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                           const facebook::jsi::Value*, size_t);
  static facebook::jsi::Value currentScreenReader(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                                  const facebook::jsi::Value*, size_t);
  static facebook::jsi::Value ignore(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                     const facebook::jsi::Value*, size_t);
  static facebook::jsi::Value announce(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                       const facebook::jsi::Value*, size_t);
};

}  // namespace rnqnx::runtime
