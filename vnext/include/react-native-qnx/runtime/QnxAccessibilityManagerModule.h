// SPDX-License-Identifier: MIT
#pragma once

#include <ReactCommon/TurboModule.h>
#include <memory>

namespace rnqnx::runtime {

/// React Native's AccessibilityManager (NativeAccessibilityManager spec,
/// react-native/src/private/specs_DEPRECATED/modules/NativeAccessibilityManager.js),
/// the module AccessibilityInfo uses on every platform but Android.
///
/// - getCurrentVoiceOverState (isScreenReaderEnabled) is QAccessible::isActive(),
///   true while an assistive technology client (AT-SPI on Linux, VoiceOver on
///   macOS) is attached; changes are emitted as `screenReaderChanged`. QNX has
///   no such client, so there it is always false.
/// - announceForAccessibility[WithOptions] posts a QAccessibleAnnouncementEvent
///   on the GUI thread, and is a no-op while no client is attached.
/// - Bold text, darker system colors, cross-fade transitions and reduce
///   transparency are iOS-only settings: false, as AccessibilityInfo answers on
///   Android.
/// - Grayscale, invert colors and reduce motion exist on desktops but Qt has no
///   API for them: the error callback gets an Error with code "E_UNSUPPORTED".
/// - setAccessibilityContentSizeMultipliers and the deprecated
///   setAccessibilityFocus are no-ops (use sendAccessibilityEvent 'focus').
///
/// Construct, call and invalidate on the runtime's thread; Qt work is posted
/// to the GUI thread.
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
  static facebook::jsi::Value unsupported(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                          const facebook::jsi::Value*, size_t);
  static facebook::jsi::Value currentScreenReader(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                                  const facebook::jsi::Value*, size_t);
  static facebook::jsi::Value ignore(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                     const facebook::jsi::Value*, size_t);
  static facebook::jsi::Value announce(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                       const facebook::jsi::Value*, size_t);
};

}  // namespace rnqnx::runtime
