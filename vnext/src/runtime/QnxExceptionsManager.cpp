#include "react-native-qnx/runtime/QnxExceptionsManager.h"

#include <QGuiApplication>
#include <QScreen>

#include <utility>

namespace rnqnx::runtime {
namespace {

/// Reads an optional string property, returning an empty string when the
/// property is absent or not a string. React Native's ExceptionData marks
/// several fields optional, so a missing one is expected rather than an error.
std::string stringProperty(
    facebook::jsi::Runtime& runtime,
    const facebook::jsi::Object& object,
    const char* name) {
  const auto value = object.getProperty(runtime, name);
  if (!value.isString()) {
    return {};
  }
  return value.getString(runtime).utf8(runtime);
}

/// Flattens React Native's stack frame array into text. Each frame is an object
/// with methodName, file, lineNumber and column; the shape comes from
/// `Libraries/Core/NativeExceptionsManager.js`.
std::string flattenStack(
    facebook::jsi::Runtime& runtime,
    const facebook::jsi::Array& stack) {
  std::string text;
  const size_t count = stack.size(runtime);
  for (size_t index = 0; index < count; ++index) {
    const auto frame = stack.getValueAtIndex(runtime, index);
    if (!frame.isObject()) {
      continue;
    }
    const auto frameObject = frame.getObject(runtime);
    const auto method = stringProperty(runtime, frameObject, "methodName");
    const auto file = stringProperty(runtime, frameObject, "file");
    const auto line = frameObject.getProperty(runtime, "lineNumber");

    text += "  at ";
    text += method.empty() ? "<anonymous>" : method;
    if (!file.empty()) {
      text += " (";
      text += file;
      if (line.isNumber()) {
        text += ':';
        text += std::to_string(static_cast<long long>(line.getNumber()));
      }
      text += ')';
    }
    text += '\n';
  }
  return text;
}

}  // namespace

QnxExceptionsManager::QnxExceptionsManager(
    std::shared_ptr<facebook::react::CallInvoker> jsInvoker,
    Reporter reporter)
    : NativeExceptionsManagerCxxSpec(std::move(jsInvoker)),
      reporter_(std::move(reporter)) {}

void QnxExceptionsManager::reportFatalException(
    facebook::jsi::Runtime& runtime,
    facebook::jsi::String message,
    facebook::jsi::Array stack,
    double /*exceptionId*/) {
  reporter_(JavaScriptError{
      .message = message.utf8(runtime),
      .stack = flattenStack(runtime, stack),
      .isFatal = true});
}

void QnxExceptionsManager::reportSoftException(
    facebook::jsi::Runtime& runtime,
    facebook::jsi::String message,
    facebook::jsi::Array stack,
    double /*exceptionId*/) {
  reporter_(JavaScriptError{
      .message = message.utf8(runtime),
      .stack = flattenStack(runtime, stack),
      .isFatal = false});
}

void QnxExceptionsManager::reportException(
    facebook::jsi::Runtime& runtime,
    facebook::jsi::Object data) {
  const auto isFatalValue = data.getProperty(runtime, "isFatal");
  const auto stackValue = data.getProperty(runtime, "stack");

  JavaScriptError error{
      .message = stringProperty(runtime, data, "message"),
      .stack = {},
      .isFatal = isFatalValue.isBool() && isFatalValue.getBool()};

  if (stackValue.isObject() && stackValue.getObject(runtime).isArray(runtime)) {
    error.stack =
        flattenStack(runtime, stackValue.getObject(runtime).getArray(runtime));
  }

  reporter_(error);
}

void QnxExceptionsManager::dismissRedbox(
    facebook::jsi::Runtime& /*runtime*/) {
  // There is no redbox on this platform, so there is nothing to dismiss. This
  // is an honest no-op rather than an unimplemented method: React Native calls
  // it unconditionally when an error is cleared.
}

QnxSourceCode::QnxSourceCode(
    std::shared_ptr<facebook::react::CallInvoker> jsInvoker,
    std::string scriptUrl)
    : NativeSourceCodeCxxSpec(std::move(jsInvoker)),
      scriptUrl_(std::move(scriptUrl)) {}

void QnxSourceCode::setScriptUrl(std::string scriptUrl) {
  scriptUrl_ = std::move(scriptUrl);
}

facebook::jsi::Object QnxSourceCode::getConstants(
    facebook::jsi::Runtime& runtime) {
  auto constants = facebook::jsi::Object(runtime);
  constants.setProperty(
      runtime,
      "scriptURL",
      facebook::jsi::String::createFromUtf8(runtime, scriptUrl_));
  return constants;
}

namespace {

/// One display-metrics object in the shape `Dimensions` expects.
facebook::jsi::Object displayMetrics(
    facebook::jsi::Runtime& runtime,
    double width,
    double height,
    double scale,
    double fontScale) {
  auto metrics = facebook::jsi::Object(runtime);
  metrics.setProperty(runtime, "width", width);
  metrics.setProperty(runtime, "height", height);
  metrics.setProperty(runtime, "scale", scale);
  metrics.setProperty(runtime, "fontScale", fontScale);
  metrics.setProperty(runtime, "densityDpi", scale * 160.0);
  return metrics;
}

}  // namespace

QnxDeviceInfo::ScreenMetrics QnxDeviceInfo::readPrimaryScreen() {
  ScreenMetrics metrics;
  if (const auto* screen = QGuiApplication::primaryScreen()) {
    metrics.width = screen->geometry().width();
    metrics.height = screen->geometry().height();
    metrics.scale = screen->devicePixelRatio();
  }
  return metrics;
}

QnxDeviceInfo::QnxDeviceInfo(
    std::shared_ptr<facebook::react::CallInvoker> jsInvoker,
    std::optional<ScreenMetrics> screen,
    WindowReader window)
    : NativeDeviceInfoCxxSpec(std::move(jsInvoker)), screen_(screen), window_(std::move(window)) {}

facebook::jsi::Object QnxDeviceInfo::getConstants(
    facebook::jsi::Runtime& runtime) {
  // Real values from the running system. With no screen at all — which should
  // not happen under a Qt application — the metrics stay zero rather than
  // inventing a device size.
  const ScreenMetrics metrics = screen_ ? *screen_ : readPrimaryScreen();
  // Before the host has a window size, the screen is the best known bound.
  const ScreenMetrics window = [&] {
    if (window_) {
      if (const auto found = window_()) return *found;
    }
    return metrics;
  }();

  // Dimensions.js:126 reads `getConstants().Dimensions`, so the metrics are
  // nested under that key rather than sitting at the top level.
  auto dimensions = facebook::jsi::Object(runtime);
  // Qt sizes are logical; Dimensions.set divides the *PhysicalPixels values
  // by their scale, so they are sent in physical pixels.
  dimensions.setProperty(
      runtime,
      "windowPhysicalPixels",
      displayMetrics(runtime, window.width * window.scale, window.height * window.scale, window.scale, 1.0));
  dimensions.setProperty(
      runtime,
      "screenPhysicalPixels",
      displayMetrics(runtime, metrics.width * metrics.scale, metrics.height * metrics.scale, metrics.scale, 1.0));

  auto constants = facebook::jsi::Object(runtime);
  constants.setProperty(runtime, "Dimensions", dimensions);
  return constants;
}

}  // namespace rnqnx::runtime
