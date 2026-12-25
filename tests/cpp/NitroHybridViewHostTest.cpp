// A Nitro HybridView through React Native's Fabric path on the Qt Quick
// renderer: react-native-nitro-modules' own getHostComponent picks the
// component name, Hermes drives nativeFabricUIManager, the hand-written
// nitro::ViewComponentDescriptor parses `resizeMode` as a nitro::ReactProp,
// and the Qt item mounts and repaints when the prop changes. Also checks the
// registry's stable errors. Host evidence only: no QNX, no device, no camera.
#include "support/NitroTestPreviewView.hpp"

#include "react-native-qnx/fabric/NitroHybridViews.h"
#include "react-native-qnx/fabric/QtQuickMountingLayer.h"
#include "react-native-qnx/fabric/ShadowViewMutationAdapter.h"
#include "react-native-qnx/runtime/QtReactHost.h"
#include "react-native-qnx/views/QtQuickItemFactory.h"

#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QQmlEngine>
#include <QQuickWindow>

#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

using rnqnx::nitro_view_test::HybridPreviewViewComponentDescriptor;
using rnqnx::nitro_view_test::HybridPreviewViewProps;
using rnqnx::nitro_view_test::PreviewResizeMode;
using rnqnx::nitro_view_test::TestPreviewItem;

constexpr int kSurface = 31;

void check(bool condition, const std::string& message) {
  if (!condition) throw std::runtime_error(message);
}

rnqnx::fabric::NitroHybridView previewView() {
  return rnqnx::fabric::makeNitroHybridView<HybridPreviewViewComponentDescriptor, TestPreviewItem,
                                            HybridPreviewViewProps>(&rnqnx::nitro_view_test::applyPreviewProps);
}

// Expects \a action to throw std::logic_error whose message starts with \a code.
void expectRegistryError(const std::function<void()>& action, const std::string& code) {
  try {
    action();
  } catch (const std::logic_error& error) {
    const std::string message = error.what();
    check(message.rfind(code + ":", 0) == 0, "expected " + code + ", got: " + message);
    return;
  }
  throw std::runtime_error("expected " + code + ", nothing was thrown");
}

std::string readFile(const char* path) {
  QFile file(QString::fromUtf8(path));
  check(file.open(QIODevice::ReadOnly), std::string("cannot read ") + path);
  return file.readAll().toStdString();
}

class Rig {
 public:
  explicit Rig(bool jsThread)
      : factory_(engine_),
        layer_(factory_, *window_.contentItem(), kSurface),
        adapter_(layer_),
        host_(adapter_, rnqnx::runtime::QtReactHost::Options{.jsThread = jsThread}) {
    factory_.registerType(QStringLiteral("View"), "import QtQuick\nItem {}\n");
    adapter_.mapComponent(QStringLiteral("View"), QStringLiteral("View"));
    host_.installTurboModuleBinding();
    host_.installComponentProvider();
    host_.installPlatformConstants();
    window_.setColor(Qt::white);
    window_.resize(240, 160);
    window_.show();
    host_.startEmptySurface(kSurface, 240.0F, 160.0F);
  }
  ~Rig() { host_.stopSurface(kSurface); }

  void eval(const std::string& script) {
    if (!host_.evaluate(script, "nitro-hybrid-view-test.js")) throw std::runtime_error(host_.lastError().toStdString());
  }
  std::string read(const char* name) {
    std::string value;
    host_.runOnJsThread([&] {
      auto& rt = host_.runtime();
      value = rt.global().getProperty(rt, name).toString(rt).utf8(rt);
    });
    return value;
  }
  void settle(const std::function<bool()>& ready, const std::string& what) {
    QElapsedTimer timer;
    timer.start();
    do {
      host_.pumpEvents();
      QCoreApplication::processEvents();
      if (ready()) return;
    } while (timer.elapsed() < 5000);
    throw std::runtime_error(mode_ + "timed out waiting for " + what);
  }
  TestPreviewItem* preview(int tag) { return dynamic_cast<TestPreviewItem*>(layer_.itemForTag(tag)); }
  rnqnx::runtime::QtReactHost& host() { return host_; }
  QQuickWindow& window() { return window_; }

 private:
  QQuickWindow window_;
  QQmlEngine engine_;
  rnqnx::views::QtQuickItemFactory factory_;
  rnqnx::fabric::QtQuickMountingLayer layer_;
  rnqnx::fabric::ShadowViewMutationAdapter adapter_;
  rnqnx::runtime::QtReactHost host_;
  std::string mode_ = host_.jsThreadEnabled() ? "JS thread: " : "GUI thread: ";
};

// The rendered colour at a point of the item, in window coordinates.
QRgb pixelAt(QQuickWindow& window, QQuickItem& item, QPointF local) {
  const QImage frame = window.grabWindow();
  const QPointF point = item.mapToScene(local) * window.devicePixelRatio();
  return frame.pixel(point.toPoint()) | 0xff000000U;
}

void registryErrors() {
  expectRegistryError([] { rnqnx::fabric::registerNitroHybridView(previewView()); }, "NITRO_VIEW_DUPLICATE");
  auto renamed = previewView();
  renamed.componentName = "camera.OtherView";
  expectRegistryError([&] { rnqnx::fabric::registerNitroHybridView(renamed); }, "NITRO_VIEW_INVALID");
  auto noItem = previewView();
  noItem.createItem = nullptr;
  expectRegistryError([&] { rnqnx::fabric::registerNitroHybridView(noItem); }, "NITRO_VIEW_INVALID");
}

// Runs with JavaScript on the GUI thread and on its own thread (ADR-0021); in
// the second mode the props snapshots are built on the JS thread and applied
// and released on the GUI thread.
void mountAndUpdate(bool jsThread) {
  const std::string mode = jsThread ? "JS thread: " : "GUI thread: ";
  Rig rig(jsThread);
  check(rig.host().jsThreadEnabled() == jsThread, mode + "the host ignored Options::jsThread");
  check(rig.host().hasComponent("camera.PreviewView"), mode + "camera.PreviewView is not a registered component");

  // Nitro's own getHostComponent, with React Native's registry reduced to what
  // the Fabric renderer reads from it: the view config's uiViewClassName.
  rig.eval("(function (exports, require) {" + readFile(RNQNX_NITRO_GET_HOST_COMPONENT_JS) +
           "\n})(globalThis.nitroViews = {}, (name) => {"
           "  if (name !== 'react-native') throw new Error('unexpected require ' + name);"
           "  return { NativeComponentRegistry: { get: (n, config) => config().uiViewClassName } };"
           "});");
  rig.eval(R"JS(
    globalThis.fabric = globalThis.nativeFabricUIManager;
    globalThis.PreviewView = nitroViews.getHostComponent('camera.PreviewView', {
      resizeMode: nitroViews.NitroViewProp,
    });
    globalThis.handles = {};
    globalThis.nodes = {};
    globalThis.show = (id) => {
      const set = fabric.createChildSet();
      fabric.appendChildToSet(set, nodes[id]);
      fabric.completeRoot()JS" + std::to_string(kSurface) + R"JS(, set);
    };
    globalThis.make = (id, props) => {
      handles[id] = { id };
      nodes[id] = fabric.createNode(id, PreviewView, )JS" + std::to_string(kSurface) + R"JS(,
        Object.assign({ collapsable: false, width: 200, height: 100 }, props), handles[id]);
    };
    globalThis.update = (id, props) => { nodes[id] = fabric.cloneNodeWithNewProps(nodes[id], props); };
  )JS");
  check(rig.read("PreviewView") == "camera.PreviewView", mode + "getHostComponent named the view " + rig.read("PreviewView"));

  rig.eval("make(41, { resizeMode: 'contain' }); show(41);");
  rig.settle([&] { return rig.preview(41) != nullptr; }, "the PreviewView item to mount");
  TestPreviewItem* item = rig.preview(41);
  check(item->resizeMode() == PreviewResizeMode::CONTAIN, mode + "resizeMode 'contain' did not reach the item");
  check(item->width() == 200 && item->height() == 100, mode + "Yoga size did not reach the item");
  check(item->contentRect() == QRectF(50, 0, 100, 100), mode + "contain did not centre the square");
  rig.settle([&] { return pixelAt(rig.window(), *item, {100, 50}) == TestPreviewItem::kContentColor; },
             "contain to paint the centre");
  check(pixelAt(rig.window(), *item, {10, 50}) == 0xffffffffU, mode + "contain painted the letterbox");

  // A prop change updates the same item, and the item repaints.
  const int applied = item->appliedCount();
  rig.eval("update(41, { resizeMode: 'cover' }); show(41);");
  rig.settle([&] { return item->resizeMode() == PreviewResizeMode::COVER; }, "the resizeMode update");
  check(rig.preview(41) == item, mode + "an update replaced the item");
  check(item->appliedCount() > applied, mode + "the update did not apply props");
  rig.settle([&] { return pixelAt(rig.window(), *item, {10, 50}) == TestPreviewItem::kContentColor; },
             "cover to paint the full item");

  // A snapshot without resizeMode keeps the previous ReactProp value.
  rig.eval("update(41, { opacity: 0.99 }); show(41);");
  rig.settle([&] { return item->opacity() < 1.0; }, "the opacity update");
  check(item->resizeMode() == PreviewResizeMode::COVER, mode + "an unrelated update reset resizeMode");

  // Fabric sends null for a removed prop; the optional prop becomes empty.
  rig.eval("update(41, { resizeMode: null }); show(41);");
  rig.settle([&] { return !item->resizeMode().has_value(); }, "the resizeMode removal");

  // An invalid value is a JS error naming the prop, and the mounted item keeps
  // its last good props.
  rig.eval(R"JS(
    globalThis.invalid = '';
    try { update(41, { resizeMode: 'stretch' }); } catch (error) { invalid = error.message; }
  )JS");
  const std::string invalid = rig.read("invalid");
  check(invalid.find("PreviewView.resizeMode") != std::string::npos && invalid.find("stretch") != std::string::npos,
        mode + "an invalid resizeMode was not reported: " + invalid);
  check(rig.preview(41) == item && !item->resizeMode().has_value(), mode + "an invalid value changed the item");
}

}  // namespace

int main(int argc, char** argv) {
  QGuiApplication application(argc, argv);
  QQuickWindow::setGraphicsApi(QSGRendererInterface::Software);
  try {
    rnqnx::fabric::registerNitroHybridView(previewView());
    registryErrors();
    mountAndUpdate(false);
    mountAndUpdate(true);
    // The adapter and host read the registry; it is closed now.
    expectRegistryError([] { rnqnx::fabric::registerNitroHybridView(previewView()); }, "NITRO_VIEW_REGISTRY_CLOSED");
    std::cout << "NITRO_HYBRID_VIEW_OK name mount contain cover keep remove invalid registry gui-thread js-thread\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "NITRO_HYBRID_VIEW_FAIL " << error.what() << '\n';
    return 1;
  }
}
