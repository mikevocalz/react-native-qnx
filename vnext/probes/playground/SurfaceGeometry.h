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

// A single layout pass uses the final content size after width and height change.
inline void followSurfaceSize(QQuickWindow& window, QQuickItem& root, runtime::QtReactHost& host,
                              fabric::ShadowViewMutationAdapter& adapter,
                              facebook::react::SurfaceId surfaceId, QTimer& timer) {
  timer.setSingleShot(true);
  timer.setInterval(0);
  QObject::connect(&timer, &QTimer::timeout, &timer, [&window, &root, &host, &adapter, surfaceId] {
    const QSizeF size = &root == window.contentItem() ? QSizeF(window.size()) : root.size();
    host.resizeSurface(surfaceId, static_cast<float>(size.width()), static_cast<float>(size.height()));
    host.setWindowSize(static_cast<float>(size.width()), static_cast<float>(size.height()),
                       static_cast<float>(window.devicePixelRatio()));
    adapter.surfaceResized();
  });
  const auto schedule = [&timer] { timer.start(); };
  if (&root == window.contentItem()) {
    QObject::connect(&window, &QWindow::widthChanged, &timer, schedule);
    QObject::connect(&window, &QWindow::heightChanged, &timer, schedule);
  } else {
    QObject::connect(&root, &QQuickItem::widthChanged, &timer, schedule);
    QObject::connect(&root, &QQuickItem::heightChanged, &timer, schedule);
  }
}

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
