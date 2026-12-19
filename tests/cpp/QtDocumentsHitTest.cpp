// A drop target on a React view must not take presses meant for the view's
// children. Runs the real Fabric mount, QtTouchDispatcher hit test and
// QtDocuments drop target, with the input lifecycle off and on.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "QtDocuments.h"
#include "react-native-qnx/fabric/QtQuickMountingLayer.h"
#include "react-native-qnx/fabric/QtTouchDispatcher.h"
#include "react-native-qnx/fabric/ShadowViewMutationAdapter.h"
#include "react-native-qnx/runtime/QtReactHost.h"
#include "react-native-qnx/views/QtQuickItemFactory.h"
#include <react/renderer/core/RawEvent.h>
#include <QGuiApplication>
#include <QMouseEvent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
void require(bool condition, const std::string& message) {
  if (!condition) throw std::runtime_error(message);
}

// View 601 fills 160x80; its child 602 covers the top-left 80x40.
constexpr const char* kTree = R"JS(
  const fabric = globalThis.nativeFabricUIManager;
  const parent = fabric.createNode(601, 'View', 11, { width: 160, height: 80, collapsable: false }, {});
  fabric.appendChild(parent, fabric.createNode(602, 'View', 11, { width: 80, height: 40, collapsable: false }, {}));
  const children = fabric.createChildSet();
  fabric.appendChildToSet(children, parent);
  fabric.completeRoot(11, children);
  globalThis.RN$stopSurface = (surfaceId) => fabric.completeRoot(surfaceId, fabric.createChildSet());
)JS";

void pressChildUnderDropTarget(bool inputLifecycle) {
  const std::string mode = inputLifecycle ? "input lifecycle on" : "input lifecycle off";
  QQmlEngine engine;
  QQuickWindow window;
  window.resize(320, 240);
  rnqnx::views::QtQuickItemFactory factory(engine);
  factory.registerType(QStringLiteral("View"), QByteArray("import QtQuick\nItem {}"));
  rnqnx::fabric::QtQuickMountingLayer layer(factory, *window.contentItem(), 11);
  rnqnx::fabric::ShadowViewMutationAdapter adapter(layer);
  rnqnx::fabric::QtTouchDispatcher dispatcher(layer, *window.contentItem(), inputLifecycle);
  adapter.mapComponent(QStringLiteral("View"), QStringLiteral("View"));
  adapter.setTouchDispatcher(&dispatcher);
  rnqnx::documents::QtDocuments documents(engine, window,
      [&layer](int tag) { return layer.itemForTag(tag); }, [](const QByteArray&) {});
  rnqnx::runtime::QtReactHost host(adapter);
  host.delegate().setTouchDispatcher(&dispatcher);
  host.installComponentProvider();
  host.startEmptySurface(11, 320, 240);
  require(host.evaluate(kTree, "qt-documents-hit.js"), "fixture evaluation failed");
  require(layer.itemForTag(601) && layer.itemForTag(602), "Fabric fixture not mounted");
  window.show();
  host.pumpEvents();

  documents.command(QStringLiteral("attach"), 1, 601, false);
  QCoreApplication::processEvents();

  std::vector<double> targets;
  auto listener = std::make_shared<const facebook::react::EventListener>(
      [&](const facebook::react::RawEvent& event) {
        if (event.type != "topTouchStart") return false;
        auto& runtime = host.runtime();
        auto payload = event.eventPayload->asJSIValue(runtime).asObject(runtime);
        auto changed = payload.getPropertyAsObject(runtime, "changedTouches").asArray(runtime);
        targets.push_back(
            changed.getValueAtIndex(runtime, 0).asObject(runtime).getProperty(runtime, "target").asNumber());
        return false;
      });
  host.scheduler().addEventListener(listener);
  struct ListenerGuard {
    facebook::react::Scheduler& scheduler;
    std::shared_ptr<const facebook::react::EventListener> listener;
    ~ListenerGuard() { scheduler.removeEventListener(listener); }
  } guard{host.scheduler(), listener};

  QObject input;
  input.installEventFilter(&dispatcher);
  const QPointF childPoint(20, 10);
  QMouseEvent press(QEvent::MouseButtonPress, childPoint, childPoint, Qt::LeftButton,
                    Qt::LeftButton, Qt::NoModifier);
  QCoreApplication::sendEvent(&input, &press);
  QMouseEvent release(QEvent::MouseButtonRelease, childPoint, childPoint, Qt::LeftButton,
                      Qt::NoButton, Qt::NoModifier);
  QCoreApplication::sendEvent(&input, &release);

  require(targets.size() == 1, mode + ": the press under the drop target reached no React view");
  require(targets.front() == 602,
          mode + ": the press went to view " + std::to_string(targets.front()) +
              " instead of the child under the drop target");
  host.stopSurface(11);
}
}  // namespace

int main(int argc, char** argv) {
  QGuiApplication application(argc, argv);
  try {
    pressChildUnderDropTarget(false);
    pressChildUnderDropTarget(true);
    std::cout << "QT_DOCUMENTS_HIT_OK child press under drop target, lifecycle off and on\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "QT_DOCUMENTS_HIT_FAIL " << error.what() << '\n';
    return 1;
  }
}
