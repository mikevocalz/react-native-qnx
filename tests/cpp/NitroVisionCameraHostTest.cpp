// VisionCamera's own Nitro specs, generated as C++ by nitrogen and built into
// the QNX host (scripts/nitro-qnx-variant.mjs, cmake/RnqnxNitroPackage.cmake),
// in a real QtReactHost with Hermes. JavaScript must find camera.CameraFactory
// under the key the generated JS uses, construct it, and get the stable
// `camera/backend-unavailable` code from a getter, a synchronous method and a
// Promise, because this build links no camera source. Host evidence only; no
// camera, no QNX target.
#include "QnxNitroRuntime.hpp"
#include "QtNitroDispatcher.hpp"
#include "react-native-qnx/fabric/QtQuickMountingLayer.h"
#include "react-native-qnx/fabric/ShadowViewMutationAdapter.h"
#include "react-native-qnx/runtime/QtReactHost.h"
#include "react-native-qnx/views/QtQuickItemFactory.h"

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QQmlEngine>
#include <QQuickWindow>

#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace rnqnx::nitro::packages {
void registerVisionCamera();
}

namespace {
using rnqnx::runtime::QtReactHost;

void require(bool condition, const std::string& message) {
  if (!condition) throw std::runtime_error(message);
}

int parentCalls = 0;
int childCalls = 0;

void registerChild() { ++childCalls; }
void registerParent() {
  ++parentCalls;
  // Reentrant enqueue must not wait on the mutex held by the install.
  rnqnx::nitro::registerNitroPackage(&registerChild);
  rnqnx::nitro::registerNitroPackage(&registerChild);
}

void exercise(bool jsThread) {
  const std::string mode = jsThread ? "JS thread: " : "GUI thread: ";
  QQmlEngine engine;
  QQuickWindow window;
  rnqnx::views::QtQuickItemFactory factory(engine);
  rnqnx::fabric::QtQuickMountingLayer layer(factory, *window.contentItem(), 1);
  rnqnx::fabric::ShadowViewMutationAdapter adapter(layer);
  QtReactHost host(adapter, QtReactHost::Options{.jsThread = jsThread});
  host.runOnJsThread([&] {
    rnqnx::nitro::installQnxNitroRuntime(
        host.runtime(), std::make_shared<rnqnx::nitro::QtNitroDispatcher>(host.taskQueue()));
  });

  const auto evaluate = [&](const char* source) {
    if (!host.evaluate(source, "nitro-vision-camera-host-test.js"))
      throw std::runtime_error(mode + host.lastError().toStdString());
  };
  const auto read = [&](const char* name) {
    std::string value;
    host.runOnJsThread([&] {
      auto& rt = host.runtime();
      value = rt.global().getProperty(rt, name).toString(rt).utf8(rt);
    });
    return value;
  };

  evaluate(R"JS(
    globalThis.check = (ok, message) => { if (!ok) throw new Error(message); };
    const code = 'camera/backend-unavailable: ';
    // The generated shared/javascript/CameraFactory.cjs looks up this key.
    const CameraFactory = NitroModulesProxy.getHybridClass('camera.CameraFactory');
    check(typeof CameraFactory === 'function', 'camera.CameraFactory is not a constructor');
    globalThis.factory = new CameraFactory();
    check(factory instanceof CameraFactory, 'new CameraFactory() returned another type');

    let getter = '';
    try { factory.cameraPermissionStatus; } catch (error) { getter = error.message; }
    check(getter.includes(code), 'getter error: ' + getter);

    let sync = '';
    try { factory.createPreviewOutput(); } catch (error) { sync = error.message; }
    check(sync.includes(code), 'createPreviewOutput error: ' + sync);

    // Other roots and a returned-only class resolve too.
    const threads = new (NitroModulesProxy.getHybridClass('camera.NativeThreadFactory'))();
    let thread = '';
    try { threads.createNativeThread('t'); } catch (error) { thread = error.message; }
    check(thread.includes('camera/frame-processors-unsupported: '), 'thread error: ' + thread);
    check(typeof NitroModulesProxy.getHybridClass('camera.CameraSession') === 'function',
          'camera.CameraSession is not registered');

    globalThis.rejection = 'pending';
    factory.requestCameraPermission().then(
      () => { rejection = 'resolved'; },
      (error) => { rejection = error.message; });
  )JS");

  QElapsedTimer timer;
  timer.start();
  while (read("rejection") == "pending" && timer.elapsed() < 5000) {
    host.pumpEvents();
    QCoreApplication::processEvents();
  }
  const auto rejection = read("rejection");
  require(rejection.find("camera/backend-unavailable: requestCameraPermission") != std::string::npos,
          mode + "requestCameraPermission: " + rejection);
  std::cout << mode << "camera.CameraFactory resolved; rejection: " << rejection << '\n';
}

} // namespace

int main(int argc, char** argv) {
  QGuiApplication app(argc, argv);
  try {
    rnqnx::nitro::registerNitroPackage(&rnqnx::nitro::packages::registerVisionCamera);
    // Idempotent: a second registration of the same package changes nothing.
    rnqnx::nitro::registerNitroPackage(&rnqnx::nitro::packages::registerVisionCamera);
    rnqnx::nitro::registerNitroPackage(&registerParent);
    exercise(false);
    exercise(true);
    require(parentCalls == 1 && childCalls == 1,
            "nested package registrations must run once across runtime installs");
  } catch (const std::exception& error) {
    std::cerr << "FAIL " << error.what() << '\n';
    return 1;
  }
  std::cout << "PASS nitro VisionCamera host\n";
  return 0;
}
