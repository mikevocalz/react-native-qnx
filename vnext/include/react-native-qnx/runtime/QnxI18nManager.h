// SPDX-License-Identifier: MIT
#pragma once

#include <ReactCommon/TurboModule.h>

#include <memory>
#include <string>

namespace rnqnx::runtime {

/// Layout direction state, as React Native's Android I18nUtil keeps it.
///
/// The locale is right to left when Qt's application layout direction or the
/// default QLocale's text direction is. The app's choices (allowRTL, forceRTL,
/// swapLeftAndRightInRTL) are saved with QSettings under
/// `ReactNative/I18nManager` and, as on Android and iOS, take effect at the
/// next start: the host reads them once, before the first surface.
struct I18nState {
  bool allowRTL{true};
  bool forceRTL{false};
  bool swapLeftAndRightInRTL{true};
  bool localeIsRTL{false};
  std::string localeIdentifier;

  bool isRTL() const { return forceRTL || (allowRTL && localeIsRTL); }

  /// Reads the saved choices and the current locale. GUI thread.
  static I18nState read();
};

/// React Native's I18nManager (NativeI18nManager spec). `getConstants` gives
/// `isRTL`, `doLeftAndRightSwapInRTL` and `localeIdentifier` (QLocale name,
/// such as `ar_EG`). `allowRTL`, `forceRTL` and `swapLeftAndRightInRTL` save
/// the choice for the next start; if QSettings cannot write it, the call
/// throws an Error whose message starts with `E_I18N_NOT_SAVED`.
class QnxI18nManager final : public facebook::react::TurboModule {
 public:
  static constexpr const char* kModuleName = "I18nManager";

  QnxI18nManager(std::shared_ptr<facebook::react::CallInvoker> jsInvoker, I18nState state);

 private:
  I18nState state_;

  static facebook::jsi::Value getConstants(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                           const facebook::jsi::Value*, size_t);
  static facebook::jsi::Value allowRTL(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                       const facebook::jsi::Value*, size_t);
  static facebook::jsi::Value forceRTL(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                       const facebook::jsi::Value*, size_t);
  static facebook::jsi::Value swapLeftAndRightInRTL(facebook::jsi::Runtime&, facebook::react::TurboModule&,
                                                    const facebook::jsi::Value*, size_t);
};

}  // namespace rnqnx::runtime
