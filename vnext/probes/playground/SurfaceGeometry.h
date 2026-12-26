#pragma once

#include "react-native-qnx/fabric/ShadowViewMutationAdapter.h"
#include "react-native-qnx/runtime/QtReactHost.h"

#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>

#if RNQNX_ENABLE_WINDOW_CHROME
#include "WindowChrome.h"
#include <jsi/jsi.h>
#endif

namespace rnqnx::playground {

#if RNQNX_ENABLE_WINDOW_CHROME
inline void bindTitleBarInset(window::WindowChrome& chrome, runtime::QtReactHost& host,
                              QObject& lifetime) {
  // Capture GUI-owned geometry before handing the values to Hermes. Using JSI
  // also works in the bytecode-only QNX runtime.
  const auto publish = [&host](const window::TitleBarInset& values) {
    auto& rt = host.runtime();
    namespace jsi = facebook::jsi;
    jsi::Object object(rt);
    object.setProperty(rt, "top", static_cast<double>(values.top));
    object.setProperty(rt, "right", static_cast<double>(values.right));
    object.setProperty(rt, "bottom", static_cast<double>(values.bottom));
    object.setProperty(rt, "left", static_cast<double>(values.left));
    rt.global().setProperty(rt, "__RNQNX_TITLE_BAR_INSET__", object);
    const auto emitter = rt.global().getProperty(rt, "__rctDeviceEventEmitter");
    if (!emitter.isObject()) return;
    auto receiver = emitter.asObject(rt);
    const auto emit = receiver.getProperty(rt, "emit");
    if (emit.isObject() && emit.asObject(rt).isFunction(rt)) {
      emit.asObject(rt).asFunction(rt).callWithThis(
          rt, receiver, jsi::String::createFromAscii(rt, "rnqnxTitleBarInsetDidChange"));
    }
  };
  host.runOnJsThread([publish, values = chrome.titleBarInsetValues()] { publish(values); });
  QObject::connect(&chrome, &window::WindowChrome::layoutChanged, &lifetime, [&host, &chrome, publish] {
    host.postToJsThread([publish, values = chrome.titleBarInsetValues()] { publish(values); });
  });
}
#endif

}  // namespace rnqnx::playground
