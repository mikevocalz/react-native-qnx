#pragma once

#include <FBReactNativeSpec/FBReactNativeSpecJSI.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace rnqnx::runtime {

/// One error React Native reported from JavaScript.
struct JavaScriptError {
  std::string message;
  std::string stack;
  bool isFatal{false};
};

/// React Native's ExceptionsManager, implemented for this platform.
///
/// Without it, every JavaScript error aborts the process: React reaches for
/// `TurboModuleRegistry.getEnforcing('ExceptionsManager')` while reporting, that
/// throws, and the throw escapes. React Native ships implementations only for
/// Apple (`React/CoreModules/RCTExceptionsManager.mm`) and Android.
///
/// This one delegates to the host, which is what ADR-0004 requires of the
/// adapter — it does real work rather than swallowing the report. `dismissRedbox`
/// is a genuine no-op: there is no redbox on this platform, and saying so is
/// more honest than pretending to dismiss one.
class QnxExceptionsManager
    : public facebook::react::NativeExceptionsManagerCxxSpec<
          QnxExceptionsManager> {
 public:
  using Reporter = std::function<void(const JavaScriptError&)>;

  QnxExceptionsManager(
      std::shared_ptr<facebook::react::CallInvoker> jsInvoker,
      Reporter reporter);

  void reportFatalException(
      facebook::jsi::Runtime& runtime,
      facebook::jsi::String message,
      facebook::jsi::Array stack,
      double exceptionId);

  void reportSoftException(
      facebook::jsi::Runtime& runtime,
      facebook::jsi::String message,
      facebook::jsi::Array stack,
      double exceptionId);

  void reportException(
      facebook::jsi::Runtime& runtime,
      facebook::jsi::Object data);

  void dismissRedbox(facebook::jsi::Runtime& runtime);

 private:
  Reporter reporter_;
};

/// React Native's SourceCode module.
///
/// `getDevServer` and `resolveAssetSource` read `scriptURL` from it, so an
/// `<Image>` cannot render without it. React Native ships implementations only
/// for Apple and Android. This one reports the bundle the host actually
/// evaluated rather than a placeholder.
class QnxSourceCode
    : public facebook::react::NativeSourceCodeCxxSpec<QnxSourceCode> {
 public:
  QnxSourceCode(
      std::shared_ptr<facebook::react::CallInvoker> jsInvoker,
      std::string scriptUrl);

  /// The generated spec bridges this through `callFromJs<jsi::Object>`
  /// (FBReactNativeSpecJSI.h:4998), so the object is built directly rather than
  /// through the templated constants struct.
  facebook::jsi::Object getConstants(facebook::jsi::Runtime& runtime);

  /// Refresh the retained module before the host evaluates another bundle.
  void setScriptUrl(std::string scriptUrl);

 private:
  std::string scriptUrl_;
};

/// React Native's DeviceInfo module.
///
/// `Dimensions` reads its constants, and `ScrollView` reads `Dimensions`, so
/// this is required before a scroll view can render. Values come from Qt's
/// primary screen rather than from a placeholder; a headless run reports the
/// offscreen platform's screen, which is real for that run.
class QnxDeviceInfo
    : public facebook::react::NativeDeviceInfoCxxSpec<QnxDeviceInfo> {
 public:
  /// Screen size and device pixel ratio read once on the GUI thread. A host
  /// whose JavaScript runs on another thread passes them so no QScreen is read
  /// there (ADR-0021).
  struct ScreenMetrics {
    double width{0};
    double height{0};
    double scale{1};
  };
  /// Reads the primary screen. GUI thread only.
  static ScreenMetrics readPrimaryScreen();

  /// The host window's metrics: the size of the item React renders into, or
  /// of its window while that item is unsized, and the window's device pixel
  /// ratio. Empty when neither has a size yet. GUI thread only.
  using WindowReader = std::function<std::optional<ScreenMetrics>()>;

  explicit QnxDeviceInfo(
      std::shared_ptr<facebook::react::CallInvoker> jsInvoker,
      std::optional<ScreenMetrics> screen = std::nullopt,
      WindowReader window = {});

  facebook::jsi::Object getConstants(facebook::jsi::Runtime& runtime);

 private:
  std::optional<ScreenMetrics> screen_;
  WindowReader window_;
};

}  // namespace rnqnx::runtime
