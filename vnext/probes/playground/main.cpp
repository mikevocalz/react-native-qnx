// Marathon-Shell owns the input panel and React Native Keyboard events on a
// Marathon host (native/platform/linux-host/MarathonKeyboard.hpp). The
// in-app CuteKeyboard would select a second input context and hide the shell
// keyboard, so the two cannot share a binary. CMake skips Marathon targets;
// this stops a build that sets both by hand. See docs/qt-cute-keyboard.md.
#if defined(RNQNX_MARATHON_HOST) && defined(RNQNX_ENABLE_CUTE_KEYBOARD)
#error "RNQNX_ENABLE_CUTE_KEYBOARD is for standalone hosts; Marathon-Shell owns the input panel"
#endif
#if defined(RNQNX_MARATHON_HOST) && defined(RNQNX_ENABLE_QT_DOCUMENTS)
#error "RNQNX_ENABLE_QT_DOCUMENTS is for standalone hosts; Marathon-Shell owns document handling"
#endif
#include "react-native-qnx/views/QtTextInputQml.h"
// Runs apps/rn-playground in a real window.
//
// The host tests prove the same path under the offscreen platform plugin; this
// exists so a person can look at the result. It is also the shape the QNX
// runner will take once a target exists: create a window, build a host, load a
// bundle, start a surface, run the event loop.
//
// Usage:
//   rnqnx_playground_host [--bundle <path>] [--screenshot <path>] [--fullscreen]
//
// With --screenshot it renders, writes a PNG, and exits, which is how it stays
// useful on a machine with no display.

#include "SurfaceGeometry.h"
#ifdef RNQNX_ENABLE_CUTE_KEYBOARD
#include "CuteKeyboard.h"
#endif
#ifdef RNQNX_ENABLE_QT_DOCUMENTS
#if !defined(RNQNX_PLAYGROUND_NITRO_QNX) || !defined(RNQNX_PLAYGROUND_NITRO_QT)
#error "RNQNX_ENABLE_QT_DOCUMENTS reaches JavaScript through Nitro v1; build with the owned Nitro Qt dispatcher"
#endif
#include "QnxDocumentsBackend.hpp"
#include "QtDocumentServices.h"
#include "QtDocuments.h"
#include "react-native-qnx/runtime/QueuedCallTarget.h"
#endif
#include "react-native-qnx/fabric/QtQuickMountingLayer.h"
#include "react-native-qnx/fabric/ShadowViewMutationAdapter.h"
#include "react-native-qnx/runtime/QnxLinkingModule.h"
#include "react-native-qnx/runtime/QtReactHost.h"
#if RNQNX_ENABLE_FRAME_TRACE
#include "react-native-qnx/runtime/RuntimeTraceOutput.h"
#endif
#if RNQNX_ENABLE_WORKLETS
#include "react-native-qnx/worklets/QtWorkletsPlatform.h"
#endif
#if RNQNX_ENABLE_REANIMATED
#include "react-native-qnx/reanimated/QtReanimatedPlatform.h"
#endif
#if RNQNX_ENABLE_GESTURE_HANDLER
#include "react-native-qnx/gesture/QtGesturePlatform.h"
#endif
#include "react-native-qnx/runtime/ApplicationIdentity.h"
#include "react-native-qnx/runtime/ApplicationIcon.h"
#include "react-native-qnx/runtime/RuntimePreflight.h"
#ifdef RNQNX_CONSUMER_APP_HEADER
#include RNQNX_CONSUMER_APP_HEADER
#endif
#include "react-native-qnx/fabric/QtTouchDispatcher.h"
#if RNQNX_ENABLE_WINDOW_CHROME
#include "NodeBeacon.h"
#include "WindowChrome.h"
#if RNQNX_ENABLE_WINDOW_API
#include "QnxWindow.hpp"
#include "WindowSession.h"
#endif
#include "WindowHost.h"
#if defined(RNQNX_PLAYGROUND_NITRO_QNX) && defined(RNQNX_PLAYGROUND_NITRO_QT)
// Nitro windows API, GUI side (docs/nitro/API_CONTRACTS.md, S8).
#define RNQNX_WINDOWS_API 1
#include "QnxWindowsBackend.hpp"
#include "QtWindowServices.h"
#include "WindowCloseGate.h"
#include "react-native-qnx/runtime/QueuedCallTarget.h"
#endif
#ifdef RNQNX_CONSUMER_WINDOW_HEADER
#include RNQNX_CONSUMER_WINDOW_HEADER
#endif
#endif
#include "react-native-qnx/views/QtQuickItemFactory.h"
#if RNQNX_ENABLE_DEV_SUPPORT
#include "react-native-qnx/runtime/QnxDevSupport.h"
#endif
#if RNQNX_ENABLE_INSPECTOR
#include "react-native-qnx/runtime/QnxInspector.h"
#endif

#ifdef RNQNX_CONSUMER_EXPO_HEADER
#include RNQNX_CONSUMER_EXPO_HEADER
#endif
#ifdef RNQNX_PLAYGROUND_NITRO_QNX
#include "QnxNitroRuntime.hpp"
#ifdef RNQNX_CONSUMER_NITRO_HEADER
#include RNQNX_CONSUMER_NITRO_HEADER
#endif
#ifdef RNQNX_PLAYGROUND_NITRO_QT
#include "QtNitroDispatcher.hpp"
#endif
#endif

#ifdef RNQNX_MARATHON_HOST
#include "MainThreadStack.hpp"
#include "MarathonBackKey.hpp"
#include "MarathonKeyboard.hpp"
#include <QInputMethod>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRectF>
#include <folly/json/json.h>
#endif

#ifdef RNQNX_MARATHON_NITRO
#include "MarathonNitroProof.hpp"
#include "MarathonNitroRuntime.hpp"
#include "QtNitroDispatcher.hpp"
#endif

#ifndef RNQNX_ENABLE_TIMING_PROBE
#define RNQNX_ENABLE_TIMING_PROBE 0
#endif
#if RNQNX_ENABLE_TIMING_PROBE
#include "TimingProbe.h"
#include <chrono>
#endif

#include <QByteArray>
#include <QColor>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QEvent>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QImage>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#ifdef RNQNX_ENABLE_GPU_BINDINGS
#include "../gpu/bindings/Install.h"
#endif
#if defined(RNQNX_ENABLE_VULKAN)
#include "../gpu/QtVulkanDevice.h"
#include <QQuickGraphicsConfiguration>
#include <QJsonDocument>
#include <atomic>
#endif
#include <QScopeGuard>
#include <QScreen>
#include <QString>
#include <QThread>
#include <QTimer>
#include <jsi/jsi.h>
#include <utility>
#include <functional>
#include <memory>
#include <QUrl>

#include <cstdio>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <variant>

namespace {

constexpr facebook::react::SurfaceId kSurfaceId = 1;
#if RNQNX_ENABLE_DEV_SUPPORT
// React Native numbers surfaces 1, 11, 21...; the LogBox surface is the second.
constexpr facebook::react::SurfaceId kLogBoxSurfaceId = 11;
#endif
constexpr const char* kViewSource =
    "import QtQuick\n"
    "import QtQuick.Shapes\n"
    "Item {\n"
    "  id: root\n"
    "  visible: true\n"
    "  clip: false\n"
    "  property real radius: 0\n"
    "  property real topLeftRadius: 0\n"
    "  property real topRightRadius: 0\n"
    "  property real bottomRightRadius: 0\n"
    "  property real bottomLeftRadius: 0\n"
    "  property color backgroundColor: \"transparent\"\n"
    "  property real borderWidth: 0\n"
    "  property color borderColor: \"transparent\"\n"
    "  property bool usePerCornerRadius: false\n"
    "  Rectangle {\n"
    "    anchors.fill: parent\n"
    "    visible: !root.usePerCornerRadius\n"
    "    color: root.backgroundColor\n"
    "    radius: root.radius\n"
    "    border.width: root.borderWidth\n"
    "    border.color: root.borderColor\n"
    "  }\n"
    "  Shape {\n"
    "    anchors.fill: parent\n"
    "    visible: root.usePerCornerRadius\n"
    "    ShapePath {\n"
    "      fillColor: root.backgroundColor\n"
    "      strokeColor: root.borderColor\n"
    "      strokeWidth: root.borderWidth\n"
    "      startX: root.topLeftRadius; startY: 0\n"
    "      PathLine { x: root.width - root.topRightRadius; y: 0 }\n"
    "      PathArc {\n"
    "        x: root.width;\n"
    "        y: root.topRightRadius;\n"
    "        radiusX: root.topRightRadius;\n"
    "        radiusY: root.topRightRadius;\n"
    "        useLargeArc: false;\n"
    "        direction: PathArc.Clockwise\n"
    "      }\n"
    "      PathLine { x: root.width; y: root.height - root.bottomRightRadius }\n"
    "      PathArc {\n"
    "        x: root.width - root.bottomRightRadius;\n"
    "        y: root.height;\n"
    "        radiusX: root.bottomRightRadius;\n"
    "        radiusY: root.bottomRightRadius;\n"
    "        useLargeArc: false;\n"
    "        direction: PathArc.Clockwise\n"
    "      }\n"
    "      PathLine { x: root.bottomLeftRadius; y: root.height }\n"
    "      PathArc {\n"
    "        x: 0;\n"
    "        y: root.height - root.bottomLeftRadius;\n"
    "        radiusX: root.bottomLeftRadius;\n"
    "        radiusY: root.bottomLeftRadius;\n"
    "        useLargeArc: false;\n"
    "        direction: PathArc.Clockwise\n"
    "      }\n"
    "      PathLine { x: 0; y: root.topLeftRadius }\n"
    "      PathArc {\n"
    "        x: root.topLeftRadius;\n"
    "        y: 0;\n"
    "        radiusX: root.topLeftRadius;\n"
    "        radiusY: root.topLeftRadius;\n"
    "        useLargeArc: false;\n"
    "        direction: PathArc.Clockwise\n"
    "      }\n"
    "    }\n"
    "  }\n"
    "}\n";
constexpr const char* kTextSource = "import QtQuick\nText { visible: true }\n";
constexpr const char* kImageSource =
    "import QtQuick\n"
    "Image {\n"
    "  id: root\n"
    "  visible: true\n"
    "  property var bridge: null\n"
    "  property string loadingSource: \"\"\n"
    "  Image {\n"
    "    id: loadingImage\n"
    "    objectName: \"loadingImage\"\n"
    "    anchors.fill: parent\n"
    "    source: root.loadingSource\n"
    "    visible: root.loadingSource !== \"\" &&\n"
    "             root.status !== Image.Ready &&\n"
    "             root.status !== Image.Error\n"
    "    z: -1\n"
    "  }\n"
    "  onStatusChanged: { if (bridge) bridge.notify(); }\n"
    "}\n";
// React Native's TextInput renders behind a single-line QML `TextInput` or a
// multi-line `TextEdit`, both hosted in an `Item` that provides a `text`
// property, `textChanged` signal, and an overlaid placeholder `Text`.
const char* kTextInputSource = rnqnx::views::textInputQml();
// Mouse wheel: Flickable turns a wheel notch into a fling scaled to 120
// angle units, but Qt's QNX plugin reports a notch as 10 (Screen's +-1 times
// -10), so a notch moved the page a few pixels. The handler scrolls a fixed
// distance per notch on every platform, eases over 120 ms, and leaves the event
// to an outer scroll view when this one is already at its edge.
constexpr const char* kScrollViewSource =
    "import QtQuick\n"
    "Flickable {\n"
    "  id: root\n"
    "  visible: true\n"
    "  clip: true\n"
    "  boundsBehavior: Flickable.StopAtBounds\n"
    // A ScrollView's own backgroundColor; drawn behind the scrolled content.
    "  property color backgroundColor: 'transparent'\n"
    "  Rectangle { parent: root; anchors.fill: parent; z: -1; color: root.backgroundColor }\n"
    "  property real wheelStep: 100\n"
    "  readonly property real notchUnits: Qt.platform.os === 'qnx' ? 10 : 120\n"
    "  property real wheelTargetX: 0\n"
    "  property real wheelTargetY: 0\n"
    "  function clampTo(value, low, high) { return Math.max(low, Math.min(high, value)); }\n"
    "  NumberAnimation { id: wheelX; target: root; property: 'contentX'; duration: 120;\n"
    "    easing.type: Easing.OutCubic }\n"
    "  NumberAnimation { id: wheelY; target: root; property: 'contentY'; duration: 120;\n"
    "    easing.type: Easing.OutCubic }\n"
    "  WheelHandler {\n"
    "    target: null\n"
    "    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad\n"
    "    onWheel: (event) => {\n"
    "      let dx = event.pixelDelta.x !== 0 ? event.pixelDelta.x\n"
    "                                          : event.angleDelta.x / root.notchUnits * root.wheelStep;\n"
    "      let dy = event.pixelDelta.y !== 0 ? event.pixelDelta.y\n"
    "                                          : event.angleDelta.y / root.notchUnits * root.wheelStep;\n"
    "      if ((event.modifiers & Qt.ShiftModifier) && dx === 0) { dx = dy; dy = 0; }\n"
    "      const maxX = root.originX + Math.max(0, root.contentWidth - root.width);\n"
    "      const maxY = root.originY + Math.max(0, root.contentHeight - root.height);\n"
    "      const fromX = wheelX.running ? root.wheelTargetX : root.contentX;\n"
    "      const fromY = wheelY.running ? root.wheelTargetY : root.contentY;\n"
    "      const toX = root.clampTo(fromX - dx, root.originX, maxX);\n"
    "      const toY = root.clampTo(fromY - dy, root.originY, maxY);\n"
    "      let moved = false;\n"
    "      if (toX !== fromX) { root.wheelTargetX = toX; wheelX.to = toX; wheelX.restart(); moved = true; }\n"
    "      if (toY !== fromY) { root.wheelTargetY = toY; wheelY.to = toY; wheelY.restart(); moved = true; }\n"
    "      event.accepted = moved;\n"
    "    }\n"
    "  }\n"
    "}\n";
constexpr const char* kActivityIndicatorSource =
    "import QtQuick\n"
    "Item {\n"
    "  id: root\n"
    "  property color color: '#999999'\n"
    "  property bool animating: true\n"
    "  property bool hidesWhenStopped: true\n"
    "  property string size: 'small'\n"
    "  visible: animating || !hidesWhenStopped\n"
    "  Rectangle {\n"
    "    id: track\n"
    "    anchors.centerIn: parent\n"
    "    width: Math.min(parent.width, parent.height) * 0.8\n"
    "    height: width\n"
    "    radius: width / 2\n"
    "    color: 'transparent'\n"
    "    border.width: width * 0.1\n"
    "    border.color: root.color\n"
    "    Rectangle {\n"
    "      id: arm\n"
    "      x: track.width / 2 - width / 2\n"
    "      y: track.height / 2 - height\n"
    "      width: track.width * 0.12\n"
    "      height: track.height * 0.4\n"
    "      color: root.color\n"
    "      transformOrigin: Item.Bottom\n"
    "      NumberAnimation on rotation {\n"
    "        from: 0\n"
    "        to: 360\n"
    "        duration: 1000\n"
    "        loops: Animation.Infinite\n"
    "        running: root.animating\n"
    "      }\n"
    "    }\n"
    "  }\n"
    "}\n";
// Drawn like a native switch on any background: a grey off track (white
// track and white thumb used to read as an empty pill), a thumb with a hairline
// edge, a short slide, and a dimmed look when disabled. The root draws nothing
// itself, so RN background styles cannot cover the track.
constexpr const char* kSwitchSource =
    "import QtQuick\n"
    "Item {\n"
    "  id: root\n"
    "  property bool value: false\n"
    "  property bool disabled: false\n"
    "  property color trackOnColor: '#34c759'\n"
    "  property color trackOffColor: '#d1d1d6'\n"
    "  property color thumbColor: '#ffffff'\n"
    "  visible: true\n"
    "  opacity: disabled ? 0.5 : 1\n"
    "  Rectangle {\n"
    "    id: track\n"
    "    objectName: 'switchTrack'\n"
    "    anchors.fill: parent\n"
    "    radius: height / 2\n"
    "    color: root.value ? root.trackOnColor : root.trackOffColor\n"
    "    Behavior on color { ColorAnimation { duration: 120 } }\n"
    "  }\n"
    "  Rectangle {\n"
    "    id: thumb\n"
    "    objectName: 'switchThumb'\n"
    "    width: parent.height - 4\n"
    "    height: width\n"
    "    radius: width / 2\n"
    "    color: root.thumbColor\n"
    "    border.width: 1\n"
    "    border.color: Qt.rgba(0, 0, 0, 0.12)\n"
    "    anchors.verticalCenter: parent.verticalCenter\n"
    "    x: root.value ? parent.width - width - 2 : 2\n"
    "    Behavior on x { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }\n"
    "  }\n"
    "  MouseArea {\n"
    "    anchors.fill: parent\n"
    "    enabled: !root.disabled\n"
    "    cursorShape: Qt.PointingHandCursor\n"
    "    onClicked: root.value = !root.value\n"
    "  }\n"
    "}\n";
constexpr int kWindowWidth = 640;
constexpr int kWindowHeight = 480;


}  // namespace

int main(int argc, char** argv) {
#if RNQNX_ENABLE_TIMING_PROBE
  const auto timingOrigin = std::chrono::steady_clock::now();
#endif
#ifdef RNQNX_MARATHON_HOST
  // Before anything starts Hermes: it caches the main thread's stack bounds on
  // first use, and musl reports only the part of the stack mapped so far.
  rnqnx::platform::growMainThreadStackToLimit();
#endif
#if RNQNX_ENABLE_WINDOW_CHROME
  // A desktop app with an initial size opens as a normal window. On QNX the
  // qnx plugin keeps its default full-screen root window: fullscreen-winmgr
  // sets every window to the display size on each post anyway, so the chrome
  // draws the app's window inside it (WindowChrome's contained window).
  // Read before QGuiApplication strips -platform from argv (ADR-0016).
  const QStringList platformSpecs = rnqnx::window::platformSpecsFromArguments(
      argc, argv, qEnvironmentVariable("QT_QPA_PLATFORM"));
#endif
  // Qt Quick holds touch updates until the next frame and merges them. On the
  // Pi 400 a frame can wait about 206 ms for its swap, so a quick swipe's
  // moves and release reached a ScrollView in one batch and it did not scroll,
  // while the same drag with the mouse (never held back) did. Deliver every
  // touch update as it arrives, as mouse moves are. An app that sets
  // QML_NO_TOUCH_COMPRESSION itself keeps its value.
  if (!qEnvironmentVariableIsSet("QML_NO_TOUCH_COMPRESSION"))
    qputenv("QML_NO_TOUCH_COMPRESSION", "1");
#ifdef RNQNX_ENABLE_CUTE_KEYBOARD
  if (!rnqnx::keyboard::prepare()) return 1;
#endif
  QGuiApplication app(argc, argv);
#if defined(RNQNX_ENABLE_VULKAN)
  // Must precede the first window, including any windows created by QML.
  QQuickWindow::setGraphicsApi(QSGRendererInterface::Vulkan);
#endif
  // Qt Quick can post deferred deletes while the window and QML engine are
  // being destroyed, after the last event loop has returned.
  const auto drainDeferredDeletes = qScopeGuard([] {
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
  });
#if defined(Q_OS_QNX)
  // The QNX font database has no system default; with only DejaVu installed Qt
  // picked DejaVu Serif. React Native's default text is a sans-serif face.
  {
    const QStringList families = QFontDatabase::families();
    for (const char* name : {"Inter", "Roboto", "Noto Sans", "DejaVu Sans"}) {
      if (families.contains(QLatin1String(name))) {
        QFont font = QGuiApplication::font();
        font.setFamily(QLatin1String(name));
        QGuiApplication::setFont(font);
        break;
      }
    }
  }
#endif
#ifdef RNQNX_MARATHON_HOST
  // Qt Wayland uses desktopFileName for xdg_toplevel app_id. Marathon's app
  // identity/manifest must ultimately match the upstream-approved runner.
  QCoreApplication::setApplicationName(QStringLiteral("rnqnx-marathon"));
  QGuiApplication::setDesktopFileName(
      QStringLiteral("org.rnqnx.marathon.playground"));
#else
  QCoreApplication::setApplicationName(QStringLiteral("rnqnx-playground"));
#endif

  QCommandLineParser parser;
  parser.setApplicationDescription(
      QStringLiteral("Runs the React Native QNX playground in a window."));
  parser.addHelpOption();
  rnqnx::runtime::addApplicationIdentityOptions(parser);
  const QCommandLineOption bundleOption(
      QStringLiteral("bundle"),
      QStringLiteral("Path to the Metro bundle."),
      QStringLiteral("path"));
  const QCommandLineOption screenshotOption(
      QStringLiteral("screenshot"),
      QStringLiteral("Render once, write a PNG here, and exit."),
      QStringLiteral("path"));
  const QCommandLineOption settleOption(
      QStringLiteral("screenshot-settle-ms"),
      QStringLiteral("Run the event loop after the initial mount before capturing (0 to 10000 ms)."),
      QStringLiteral("ms"),
      QStringLiteral("0"));
  const QCommandLineOption fullscreenOption(
      QStringLiteral("fullscreen"),
      QStringLiteral("Fill the current monitor and use its size for the React surface."));
#if RNQNX_ENABLE_FRAME_TRACE
  const QCommandLineOption traceOption(QStringLiteral("trace-json"),
      QStringLiteral("Export bounded native diagnostics after host shutdown (new file only)."),
      QStringLiteral("path"));
  parser.addOption(traceOption);
  const QCommandLineOption traceChromeOption(QStringLiteral("trace-chrome"),
      QStringLiteral("Export the same diagnostics as Chrome Trace Event JSON for Perfetto "
                     "or chrome://tracing after host shutdown (new file only)."),
      QStringLiteral("path"));
  parser.addOption(traceChromeOption);
#endif
  parser.addOption(fullscreenOption);
  // Window-chrome receipt: ask the QPA whether it can start a system move or
  // resize (gate window-chrome, ADR-0016). Logs one line; changes nothing.
  const QCommandLineOption probeSystemMoveOption(
      QStringLiteral("probe-system-move"),
      QStringLiteral("Log whether QWindow::startSystemMove and startSystemResize succeed on this QPA."));
  parser.addOption(probeSystemMoveOption);
#if RNQNX_ENABLE_TIMING_PROBE
  const QCommandLineOption timingOption(QStringLiteral("timing-json"),
      QStringLiteral("Record startup, frame swaps and RSS, write a new JSON file and exit."),
      QStringLiteral("path"));
  const QCommandLineOption timingSettleOption(QStringLiteral("timing-settle-ms"),
      QStringLiteral("Run this long after the first frame before the wheel script (default 500)."),
      QStringLiteral("ms"));
  const QCommandLineOption timingNotchesOption(QStringLiteral("timing-wheel-notches"),
      QStringLiteral("Wheel notches to post after settling (default 0)."), QStringLiteral("n"));
  const QCommandLineOption timingGapOption(QStringLiteral("timing-wheel-gap-ms"),
      QStringLiteral("Gap between wheel notches (default 200)."), QStringLiteral("ms"));
  const QCommandLineOption timingDragStepsOption(QStringLiteral("timing-drag-steps"),
      QStringLiteral("Post a left-edge drag with this many moves, then the drag back (default 0, off)."),
      QStringLiteral("n"));
  const QCommandLineOption timingDragGapOption(QStringLiteral("timing-drag-gap-ms"),
      QStringLiteral("Gap between drag events (default 16)."), QStringLiteral("ms"));
  const QCommandLineOption timingObserveOption(QStringLiteral("timing-observe-ms"),
      QStringLiteral("Post nothing; record when platform pointer events reach the window for this long (default 0, off)."),
      QStringLiteral("ms"));
  parser.addOption(timingDragStepsOption);
  parser.addOption(timingDragGapOption);
  parser.addOption(timingObserveOption);
  parser.addOption(timingOption);
  parser.addOption(timingSettleOption);
  parser.addOption(timingNotchesOption);
  parser.addOption(timingGapOption);
#endif
  // Deep-link input: Linking.getInitialURL() resolves it. With window chrome,
  // a running copy of the app gets it as a Linking `url` event instead.
  const QCommandLineOption urlOption(QStringLiteral("url"),
      QStringLiteral("Open the app at this deep-link URL (scheme:...)."), QStringLiteral("url"));
  parser.addOption(urlOption);
#if RNQNX_ENABLE_WINDOW_CHROME
  // One instance per app (build variants share it). Default: a second launch
  // restores the running window and exits.
  const QCommandLineOption replaceOption(QStringLiteral("replace"),
      QStringLiteral("Quit the running instance of this app (graceful, then SIGTERM) and start this one."));
  const QCommandLineOption restoreOnlyOption(QStringLiteral("restore-only"),
      QStringLiteral("Show the running instance and exit; exit 75 without starting when none answers."));
  const QCommandLineOption stopRunningOption(QStringLiteral("stop-running"),
      QStringLiteral("Quit the running instance of this app and exit without starting."));
  parser.addOption(replaceOption);
  parser.addOption(restoreOnlyOption);
  parser.addOption(stopRunningOption);
  const QCommandLineOption windowControlsOption(QStringLiteral("window-controls"),
      QStringLiteral("Title bar control layout: macos or windows."), QStringLiteral("layout"));
  const QCommandLineOption titleBarStyleOption(QStringLiteral("title-bar-style"),
      QStringLiteral("Title bar style: default, hidden or none."), QStringLiteral("style"));
  const QCommandLineOption windowSizeOption(QStringLiteral("window-size"),
      QStringLiteral("Initial outer window size, clamped to the screen."), QStringLiteral("WxH"));
  const QCommandLineOption unavailableControlsOption(QStringLiteral("unavailable-controls"),
      QStringLiteral("Controls this platform cannot run: hide (default) or disable (drawn grey)."),
      QStringLiteral("mode"));
  const QCommandLineOption windowIconOption(QStringLiteral("window-icon"),
      QStringLiteral("Image drawn beside the title."), QStringLiteral("path"));
  parser.addOption(windowControlsOption);
  parser.addOption(titleBarStyleOption);
  parser.addOption(windowSizeOption);
  parser.addOption(unavailableControlsOption);
  parser.addOption(windowIconOption);
#endif
  parser.addOption(bundleOption);
  parser.addOption(screenshotOption);
  parser.addOption(settleOption);
  // Both files default to the executable's directory, where the runner archive
  // and `rnqnx project run` put them. The options exist for tests.
  const QCommandLineOption runnerDetailsOption(QStringLiteral("runner-details"),
      QStringLiteral("This runner's rnqnx-runtime.json (default: next to the executable)."),
      QStringLiteral("path"));
  const QCommandLineOption appRequirementsOption(QStringLiteral("app-requirements"),
      QStringLiteral("The app's rnqnx-app.json; with it the runner is checked before the bundle runs "
                     "(default: next to the executable, when present)."),
      QStringLiteral("path"));
  parser.addOption(runnerDetailsOption);
  parser.addOption(appRequirementsOption);
#ifdef RNQNX_MARATHON_NITRO
  const QCommandLineOption nitroProofOption(QStringLiteral("nitro-proof"),
      QStringLiteral("Run JavaScript that reads the MarathonPlatformInfo Nitro hybrid and exit "
                     "with an error if the native values are wrong."));
  parser.addOption(nitroProofOption);
#endif
#if RNQNX_ENABLE_DEV_SUPPORT
  // Development client: `--dev-server http://<computer>:8081` (or
  // RNQNX_DEV_SERVER in the launcher's environment) loads the bundle from
  // Metro with Fast Refresh, reload and LogBox. Without it this build runs the
  // staged bundle exactly like a release build.
  const QCommandLineOption devServerOption(QStringLiteral("dev-server"),
      QStringLiteral("Load the JavaScript bundle from this Metro server (http://host:port) "
                     "with Fast Refresh, reload (Ctrl+R) and the developer menu (Ctrl+D)."),
      QStringLiteral("url"));
  const QCommandLineOption devEntryOption(QStringLiteral("dev-entry"),
      QStringLiteral("Bundle entry on the dev server, without .bundle (default: index)."),
      QStringLiteral("name"));
  parser.addOption(devServerOption);
  parser.addOption(devEntryOption);
#endif
#if RNQNX_ENABLE_INSPECTOR
  // React Native DevTools (docs/getting-started/devtools.md): only when asked,
  // with --inspector or RNQNX_INSPECTOR=1, and only with a dev server.
  const QCommandLineOption inspectorOption(QStringLiteral("inspector"),
      QStringLiteral("Make the app debuggable with React Native DevTools through the dev server's "
                     "inspector proxy (press j in Metro). Needs --dev-server."));
  parser.addOption(inspectorOption);
#endif
  parser.process(app);
  bool validSettle = false;
  const int settleMs = parser.value(settleOption).toInt(&validSettle);
  if (!validSettle || settleMs < 0 || settleMs > 10000 ||
      (parser.isSet(settleOption) && !parser.isSet(screenshotOption))) {
    std::fprintf(stderr, "--screenshot-settle-ms requires --screenshot and a value from 0 to 10000\n");
    return 2;
  }

#if RNQNX_ENABLE_TIMING_PROBE
  std::optional<rnqnx::probe::TimingConfig> timingConfig;
  {
    const auto timingError = [](const QString& reason) {
      std::fprintf(stderr, "RNQNX_TIMING_CONFIG_ERROR %s\n", reason.toUtf8().constData());
      return 2;
    };
    const bool timingRequested = parser.isSet(timingOption);
    if (!timingRequested && (parser.isSet(timingSettleOption) || parser.isSet(timingNotchesOption) ||
                             parser.isSet(timingGapOption) || parser.isSet(timingDragStepsOption) ||
                             parser.isSet(timingDragGapOption) || parser.isSet(timingObserveOption))) {
      return timingError(QStringLiteral("a timing option needs --timing-json"));
    }
    if (timingRequested) {
      if (!parser.isSet(bundleOption)) return timingError(QStringLiteral("--timing-json needs --bundle"));
      if (parser.isSet(screenshotOption)) {
        return timingError(QStringLiteral("--timing-json cannot be combined with --screenshot"));
      }
#if RNQNX_ENABLE_DEV_SUPPORT
      if (parser.isSet(devServerOption)) {
        return timingError(QStringLiteral("--timing-json cannot be combined with --dev-server"));
      }
#endif
      QString reason;
      timingConfig = rnqnx::probe::TimingConfig::fromStrings(
          parser.value(timingSettleOption), parser.value(timingNotchesOption),
          parser.value(timingGapOption), &reason, parser.value(timingDragStepsOption),
          parser.value(timingDragGapOption), parser.value(timingObserveOption));
      if (!timingConfig) return timingError(reason);
#if RNQNX_ENABLE_WINDOW_CHROME
      if (parser.isSet(replaceOption) || parser.isSet(restoreOnlyOption) ||
          parser.isSet(stopRunningOption)) {
        return timingError(QStringLiteral("--timing-json cannot be combined with --replace, "
                                          "--restore-only or --stop-running"));
      }
#endif
      const QFileInfo output(parser.value(timingOption));
      if (parser.value(timingOption).isEmpty() || output.exists()) {
        return timingError(QStringLiteral("output is empty or exists: ") + parser.value(timingOption));
      }
      if (!output.absoluteDir().exists() || !QFileInfo(output.absolutePath()).isWritable()) {
        return timingError(QStringLiteral("output directory is missing or not writable: ") +
                           output.absolutePath());
      }
    }
  }
#endif

  rnqnx::runtime::ApplicationIdentity identity;
  try {
#ifdef RNQNX_CONSUMER_APP_HEADER
    identity = rnqnx::runtime::configuredApplicationIdentity();
#endif
    identity = rnqnx::runtime::readApplicationIdentity(parser, identity);
    rnqnx::runtime::applyApplicationIdentity(identity);
  } catch (const std::exception& error) {
    std::fprintf(stderr, "RNQNX_APP_IDENTITY_ERROR %s\n", error.what());
    return 2;
  }
#ifdef RNQNX_CONSUMER_APP_HEADER
  // Window icon from the staged, hash-checked set. A missing or skipped set
  // is not fatal: the app runs with the platform's default icon.
  if (rnqnx::runtime::configuredIconSizes().isEmpty()) {
    std::fprintf(stderr, "RNQNX_APP_ICON_WARNING no icon set was generated for this build\n");
  } else {
    try {
      rnqnx::runtime::applyApplicationIcon(rnqnx::runtime::loadApplicationIcon(
          QCoreApplication::applicationDirPath() + QStringLiteral("/icons"),
          rnqnx::runtime::configuredIconSizes()));
      // Read back what QGuiApplication now holds, so a device log shows the
      // window icon came from this app's set and not Qt's default.
      // --describe-app prints only its JSON, so it skips this line.
      if (!parser.isSet(QStringLiteral("describe-app"))) {
        QStringList held;
        for (const QSize& size : QGuiApplication::windowIcon().availableSizes())
          held.append(QString::number(size.width()));
        std::fprintf(stderr, "RNQNX_APP_ICON window icon sizes %s\n",
            held.join(QLatin1Char(',')).toUtf8().constData());
      }
    } catch (const std::exception& error) {
      std::fprintf(stderr, "RNQNX_APP_ICON_WARNING %s\n", error.what());
    }
  }
#endif
#if RNQNX_ENABLE_WINDOW_CHROME && !defined(RNQNX_CONSUMER_APP_HEADER)
  // A prebuilt runner has no compiled icon set. The app's own icon arrives
  // with --window-icon; use it for the window as well as the title bar.
  if (parser.isSet(windowIconOption) && QFile::exists(parser.value(windowIconOption))) {
    QGuiApplication::setWindowIcon(QIcon(parser.value(windowIconOption)));
  }
#endif
  if (parser.isSet(QStringLiteral("describe-app"))) {
    std::printf("%s\n", rnqnx::runtime::describeApplicationIdentity(identity).constData());
    return 0;
  }

#if RNQNX_ENABLE_DEV_SUPPORT
  std::optional<QUrl> devServer;
  {
    const QString requested = parser.isSet(devServerOption)
        ? parser.value(devServerOption)
        : qEnvironmentVariable("RNQNX_DEV_SERVER");
    if (!requested.isEmpty()) {
      QString why;
      devServer = rnqnx::runtime::QnxDevSupport::parseServer(requested, &why);
      if (!devServer) {
        std::fprintf(stderr, "RNQNX_DEV_SERVER_ERROR %s: %s\n",
                     requested.toUtf8().constData(), why.toUtf8().constData());
        return 2;
      }
    }
  }
  const bool devMode = devServer.has_value();
#else
  constexpr bool devMode = false;
#endif
#if RNQNX_ENABLE_INSPECTOR
  const bool inspectorRequested = parser.isSet(inspectorOption) ||
      qEnvironmentVariable("RNQNX_INSPECTOR") == QLatin1String("1");
  if (inspectorRequested && !devMode) {
    std::fprintf(stderr, "RNQNX_INSPECTOR_ERROR --inspector needs --dev-server\n");
    return 2;
  }
#endif

  std::optional<std::string> launchURL;
  if (parser.isSet(urlOption)) {
    launchURL = parser.value(urlOption).toStdString();
    if (!rnqnx::runtime::isAcceptableLinkURL(*launchURL)) {
      std::fprintf(stderr, "RNQNX_LINK_URL_ERROR not an acceptable deep-link URL: %s\n",
                   launchURL->c_str());
      return 2;
    }
  }

#if RNQNX_ENABLE_WINDOW_CHROME || RNQNX_ENABLE_DEV_SUPPORT
  // Set when a later `--replace` launch asked this instance to quit. Only the
  // window-chrome single-instance handler sets it, but the development loops
  // read it, so a development client without window chrome needs it too.
  bool quitByLaunch = false;
#endif
#if RNQNX_ENABLE_WINDOW_CHROME
  // One window per app: launching it again (from a launcher tile or its run
  // script) brings back the running copy, including after minimize, instead
  // of starting a second one. Screenshot runs are one-shot and skip this.
  std::unique_ptr<rnqnx::window::SingleInstance> singleInstance;
  // A launch with --url hands it to the running copy; without, it restores it.
  const auto forwardLaunch = [&](rnqnx::window::SingleInstance& instance) {
    return launchURL ? instance.forwardedURLToRunningInstance(QString::fromStdString(*launchURL))
                     : instance.forwardedToRunningInstance();
  };
  // An app with no identity of its own (the playground) keys on a stable
  // default id, so --restore-only and --stop-running still find it. Its
  // one-shot timing runs stay outside, as screenshot runs do.
#if RNQNX_ENABLE_TIMING_PROBE
  const bool timingRun = parser.isSet(timingOption);
#else
  constexpr bool timingRun = false;
#endif
  const QString instanceId = rnqnx::runtime::instanceApplicationId(identity);
  if ((identity.custom || !timingRun) && !parser.isSet(screenshotOption)) {
    // The key is the base app id: a development client and the installed
    // release copy of one app are the same app, so they never run side by
    // side. --replace swaps the running one for this launch.
    singleInstance = std::make_unique<rnqnx::window::SingleInstance>(
        instanceId,
        devMode ? rnqnx::window::BuildKind::Dev : rnqnx::window::BuildKind::Release);
    if (parser.isSet(replaceOption) || parser.isSet(stopRunningOption)) {
      const auto result = singleInstance->replaceRunningInstance();
      if (result == rnqnx::window::ReplaceResult::Failed) {
        std::fprintf(stderr, "RNQNX_SINGLE_INSTANCE_ERROR the running %s did not stop\n",
                     instanceId.toUtf8().constData());
        return 1;
      }
      if (parser.isSet(stopRunningOption)) {
        std::printf("RNQNX_SINGLE_INSTANCE stopped %s\n", instanceId.toUtf8().constData());
        return 0;
      }
    } else if (forwardLaunch(*singleInstance)) {
      std::printf("RNQNX_SINGLE_INSTANCE restored the running %s\n",
                  instanceId.toUtf8().constData());
      return 0;
    } else if (parser.isSet(restoreOnlyOption)) {
      std::printf("RNQNX_SINGLE_INSTANCE no running %s answered\n",
                  instanceId.toUtf8().constData());
      return 75;
    }
    // Two launches that start together can both miss the other's socket; the
    // one that cannot take it finds the owner now and restores it instead.
    // When the key is held and nobody has answered yet, give the owner a
    // moment to start listening; a second window is never the fallback.
    if (!singleInstance->listen()) {
      bool restored = false;
      const int attempts = singleInstance->failedBecauseOwned() ? 10 : 1;
      for (int attempt = 0; attempt < attempts && !restored; ++attempt) {
        restored = forwardLaunch(*singleInstance);
        if (!restored && attempt + 1 < attempts) QThread::msleep(300);
      }
      if (restored) {
        std::printf("RNQNX_SINGLE_INSTANCE restored the running %s\n",
                    instanceId.toUtf8().constData());
        return 0;
      }
      if (singleInstance->failedBecauseOwned()) {
        std::fprintf(stderr, "RNQNX_SINGLE_INSTANCE_ERROR %s is owned by another launch that does not answer\n",
                     instanceId.toUtf8().constData());
        return 75;
      }
    }
  }
#endif

  QString bundlePath = parser.isSet(bundleOption)
      ? parser.value(bundleOption)
#ifdef RNQNX_CONSUMER_APP_HEADER
      : QCoreApplication::applicationDirPath() + QStringLiteral("/app.bundle.js");
#else
      : QStringLiteral(RNQNX_PLAYGROUND_BUNDLE_PATH);
#endif


  QByteArray bundle;
  if (!devMode) {
    QFile bundleFile(bundlePath);
    if (!bundleFile.open(QIODevice::ReadOnly)) {
      std::fprintf(
          stderr,
          "Could not read the bundle at %s\n",
          bundlePath.toUtf8().constData());
      return 1;
    }
    bundle = bundleFile.readAll();
  }

  // Missing files are nullopt; a file that exists but cannot be read is empty,
  // which the preflight reports as invalid rather than skipping the check.
  const auto readOptionalFile = [](const QString& path) -> std::optional<QByteArray> {
    QFile file(path);
    if (!file.exists()) return std::nullopt;
    if (!file.open(QIODevice::ReadOnly)) return QByteArray();
    return file.readAll();
  };
  // Read at each start, so a reload after `project run` rewrote them sees the new files.
  const auto readRunnerDetails = [&]() {
    return readOptionalFile(parser.isSet(runnerDetailsOption)
        ? parser.value(runnerDetailsOption)
        : QCoreApplication::applicationDirPath() + QStringLiteral("/rnqnx-runtime.json"));
  };
  const auto readAppRequirements = [&]() {
    return readOptionalFile(parser.isSet(appRequirementsOption)
        ? parser.value(appRequirementsOption)
        : QCoreApplication::applicationDirPath() + QStringLiteral("/rnqnx-app.json"));
  };

#if RNQNX_ENABLE_WINDOW_CHROME
  // The playground keeps its original chromeless window unless asked; a
  // consumer app uses the `window` object from its native-app.json.
  rnqnx::window::WindowChromeConfig chromeConfig;
  chromeConfig.titleBarStyle = rnqnx::window::TitleBarStyle::None;
  try {
#ifdef RNQNX_CONSUMER_WINDOW_HEADER
    chromeConfig = rnqnx::window::configuredWindowChrome();
#endif
    if (parser.isSet(windowControlsOption)) {
      chromeConfig.controls = rnqnx::window::parseControlsLayout(parser.value(windowControlsOption));
      if (!parser.isSet(titleBarStyleOption) &&
          chromeConfig.titleBarStyle == rnqnx::window::TitleBarStyle::None) {
        chromeConfig.titleBarStyle = rnqnx::window::TitleBarStyle::Default;
      }
    }
    if (parser.isSet(titleBarStyleOption)) {
      chromeConfig.titleBarStyle = rnqnx::window::parseTitleBarStyle(parser.value(titleBarStyleOption));
    }
    if (parser.isSet(unavailableControlsOption)) {
      chromeConfig.unavailableControls =
          rnqnx::window::parseUnavailableControls(parser.value(unavailableControlsOption));
    }
    if (parser.isSet(windowSizeOption)) {
      const QStringList edges = parser.value(windowSizeOption).split(QLatin1Char('x'));
      bool widthOk = false;
      bool heightOk = false;
      const int width = edges.size() == 2 ? edges.at(0).toInt(&widthOk) : 0;
      const int height = edges.size() == 2 ? edges.at(1).toInt(&heightOk) : 0;
      if (!widthOk || !heightOk || width < 1 || height < 1 ||
          width > rnqnx::window::kMaxWindowEdge || height > rnqnx::window::kMaxWindowEdge) {
        throw std::invalid_argument("--window-size must be WxH with edges from 1 to 16384.");
      }
      chromeConfig.initialSize = QSize(width, height);
    }
  } catch (const std::exception& error) {
    std::fprintf(stderr, "RNQNX_WINDOW_CONFIG_ERROR %s\n", error.what());
    return 2;
  }
#endif

#if defined(RNQNX_ENABLE_VULKAN)
  // Lives across JS reloads. Failed generations cannot be hidden by a later
  // reload or by a successful screenshot through a fallback backend.
  std::atomic<bool> vulkanFailed{false};
  QVulkanInstance gpuInstance;
  gpuInstance.setExtensions(QQuickGraphicsConfiguration::preferredInstanceExtensions());
  if (!rnqnx::gpu::createVulkanInstance(gpuInstance)) {
    std::fprintf(stderr, "RNQNX_VULKAN_INSTANCE_ERROR %d\n", int(gpuInstance.errorCode()));
    return 3;
  }
#endif
  QQuickWindow window;
#if defined(RNQNX_ENABLE_VULKAN)
  window.setVulkanInstance(&gpuInstance);
  QObject::connect(&window, &QQuickWindow::sceneGraphInitialized, &window, [&] {
    QJsonObject details;
    const auto verdict = rnqnx::gpu::inspectDevice(window, details);
    details.insert("reason", QString::fromLatin1(rnqnx::gpu::name(verdict)));
    std::fprintf(stderr, "RNQNX_VULKAN_DEVICE %s\n",
                 QJsonDocument(details).toJson(QJsonDocument::Compact).constData());
    if (verdict != rnqnx::gpu::Verdict::Ready) {
      vulkanFailed.store(true);
      QMetaObject::invokeMethod(&app, &QCoreApplication::quit, Qt::QueuedConnection);
    }
  }, Qt::DirectConnection);
  QObject::connect(&window, &QQuickWindow::sceneGraphError, &window,
      [&](QQuickWindow::SceneGraphError, const QString& message) {
        vulkanFailed.store(true);
        std::fprintf(stderr, "RNQNX_VULKAN_ERROR %s\n", qPrintable(message));
        QMetaObject::invokeMethod(&app, &QCoreApplication::quit, Qt::QueuedConnection);
      }, Qt::DirectConnection);
#endif
#if RNQNX_ENABLE_TIMING_PROBE
  std::unique_ptr<rnqnx::probe::TimingProbe> timing;
  if (timingConfig) {
    timing = std::make_unique<rnqnx::probe::TimingProbe>(window, *timingConfig, timingOrigin);
  }
#endif
#ifdef RNQNX_MARATHON_HOST
  window.setTitle(QStringLiteral("React Native MarathonOS playground"));
#else
  window.setTitle(QStringLiteral("react-native-qnx playground"));
#endif
  if (identity.custom) window.setTitle(identity.displayName);
  window.setWidth(kWindowWidth);
  window.setHeight(kWindowHeight);
#if RNQNX_ENABLE_WINDOW_CHROME
  if (chromeConfig.initialSize && !parser.isSet(fullscreenOption)) {
    const QRect available = window.screen() != nullptr ? window.screen()->availableGeometry() : QRect();
    const QSize size = rnqnx::window::clampWindowSize(*chromeConfig.initialSize, available.size());
    window.resize(size);
    if (available.isValid()) {
      window.setPosition(available.center() - QPoint(size.width() / 2, size.height() / 2));
    }
  }
#endif
  window.setColor(QColor(Qt::white));
  if (parser.isSet(fullscreenOption)) {
    if (window.screen() == nullptr) {
      std::fprintf(stderr, "No screen is available for fullscreen mode\n");
      return 1;
    }
    window.setGeometry(window.screen()->geometry());
  }

  QQmlEngine engine;
#ifdef RNQNX_ENABLE_CUTE_KEYBOARD
  auto cuteKeyboard = rnqnx::keyboard::attach(engine, window);
  if (!cuteKeyboard) return 1;
#endif
  rnqnx::views::QtQuickItemFactory factory(engine);
  factory.registerType(QStringLiteral("View"), QByteArray(kViewSource));
  factory.registerType(QStringLiteral("Text"), QByteArray(kTextSource));
  factory.registerType(QStringLiteral("Image"), QByteArray(kImageSource));
  factory.registerType(
      QStringLiteral("ScrollView"), QByteArray(kScrollViewSource));
  factory.registerType(
      QStringLiteral("TextInput"), QByteArray(kTextInputSource));
  factory.registerType(
      QStringLiteral("ActivityIndicatorView"),
      QByteArray(kActivityIndicatorSource));
  factory.registerType(
      QStringLiteral("Switch"), QByteArray(kSwitchSource));

  QQuickItem* mountRoot = window.contentItem();
#if RNQNX_ENABLE_WINDOW_CHROME
  // Declared after the engine and before the mounting layer, so the layer
  // unmounts first and the chrome items go before the engine.
  std::unique_ptr<rnqnx::window::WindowChrome> chrome;
  std::unique_ptr<rnqnx::window::NodeBeacon> beacon;
#ifdef RNQNX_WINDOWS_API
  // After the chrome they use, so they are destroyed first.
  rnqnx::runtime::QueuedCallTarget guiCalls;
  std::unique_ptr<rnqnx::window::WindowCloseGate> closeGate;
  std::unique_ptr<rnqnx::window::QtWindowServices> windowServices;
#endif
  if (!parser.isSet(fullscreenOption) &&
      chromeConfig.titleBarStyle != rnqnx::window::TitleBarStyle::None) {
    const QStringList platformOptions =
        rnqnx::window::platformOptionsFor(QGuiApplication::platformName(), platformSpecs);
    const bool forcedFullScreen =
        rnqnx::window::platformForcesFullScreen(QGuiApplication::platformName(), platformOptions);
    // The host resizes the React surface with the window (below), so
    // maximize can be offered wherever the platform can run it.
    rnqnx::window::WindowCapabilities capabilities = rnqnx::window::capabilitiesForPlatform(
        QGuiApplication::platformName(), platformOptions, rnqnx::window::SurfaceResize::FollowsWindow);
    // rnqnx-winmgr keeps the window at the size Qt asks for, so the app can
    // open a real window on the QNX desktop. The qnx plugin still makes the
    // first window full screen unless started with `no-fullscreen`.
    if (capabilities.containedWindow && !forcedFullScreen && chromeConfig.initialSize &&
        rnqnx::window::windowManagerKeepsWindowSize(window)) {
      capabilities = rnqnx::window::withSizeKeepingWindowManager(capabilities);
      // Screen dropped the position Qt gave the new window before the
      // manager allowed it to place itself; send it again.
      rnqnx::window::applyNativePosition(window);
    }
    // A contained window ends up display-sized: the qnx QPA resizes the root
    // window to the screen only once events run, after the surface has
    // started, and fullscreen-winmgr does the same on every post. Apply that
    // size now so the content item and the React surface match the window
    // from the first frame.
    if ((forcedFullScreen || capabilities.containedWindow) && window.screen() != nullptr) {
      window.setGeometry(window.screen()->geometry());
    }
    try {
      chrome = std::make_unique<rnqnx::window::WindowChrome>(window, engine, chromeConfig,
                                                             capabilities);
    } catch (const std::exception& error) {
      std::fprintf(stderr, "RNQNX_WINDOW_CHROME_ERROR %s\n", error.what());
      return 1;
    }
    mountRoot = &chrome->contentRoot();
    // scripts/pi-mouse-smoke.sh waits for these lines before it injects input.
    QStringList beaconNodes;
    if (chrome->barHeight() > 0) beaconNodes.append(QStringLiteral("rnqnxWindowChrome"));
    if (chrome->barVisible()) beaconNodes.append(QStringLiteral("rnqnxTitleBar"));
    beacon = std::make_unique<rnqnx::window::NodeBeacon>(window, *chrome->chromeItem(), beaconNodes);
#ifdef RNQNX_WINDOWS_API
    closeGate = std::make_unique<rnqnx::window::WindowCloseGate>(window);
    windowServices = std::make_unique<rnqnx::window::QtWindowServices>(
        window, *chrome, *closeGate, capabilities, forcedFullScreen, guiCalls);
#endif
    std::printf("RNQNX_WINDOW_CHROME platform=%s controls=%s style=%s inset=%g window=%dx%d mode=%s\n",
        QGuiApplication::platformName().toUtf8().constData(),
        rnqnx::window::nameOf(chromeConfig.controls).toUtf8().constData(),
        rnqnx::window::nameOf(chromeConfig.titleBarStyle).toUtf8().constData(),
        chrome->layout().contentInset, window.width(), window.height(),
        chrome->contained() ? "contained" : chrome->movesWindow() ? "native-moved" : "native");
    for (const QString& line : chrome->describeHiddenControls()) {
      std::printf("%s\n", line.toUtf8().constData());
    }
    // The title bar shows the app icon: the generated icon set of a consumer
    // app (the same files the window icon comes from), or --window-icon.
    QString iconPath;
#ifdef RNQNX_CONSUMER_APP_HEADER
    {
      int chosen = 0;
      for (const int size : rnqnx::runtime::configuredIconSizes()) {
        // Smallest size that still looks sharp at 20 px on a 2x screen.
        if (size >= 40 && (chosen == 0 || size < chosen)) chosen = size;
      }
      if (chosen == 0 && !rnqnx::runtime::configuredIconSizes().isEmpty())
        chosen = rnqnx::runtime::configuredIconSizes().last();
      if (chosen != 0) {
        iconPath = QCoreApplication::applicationDirPath() +
            QStringLiteral("/icons/icon-%1.png").arg(chosen);
      }
    }
#endif
    if (parser.isSet(windowIconOption)) iconPath = parser.value(windowIconOption);
    if (!iconPath.isEmpty()) {
      if (QFile::exists(iconPath)) {
        chrome->setIconSource(QUrl::fromLocalFile(QFileInfo(iconPath).absoluteFilePath()));
      } else {
        std::fprintf(stderr, "RNQNX_WINDOW_ICON_WARNING no file at %s\n", iconPath.toUtf8().constData());
      }
    }
    QObject::connect(chrome.get(), &rnqnx::window::WindowChrome::actionUnavailable,
        [](const QString& action, const QString& reason) {
          std::printf("RNQNX_WINDOW_ACTION_UNAVAILABLE %s reason=%s\n", action.toUtf8().constData(),
              reason.toUtf8().constData());
          std::fflush(stdout);
        });
    QObject::connect(chrome.get(), &rnqnx::window::WindowChrome::actionTriggered,
        [](const QString& action) {
          std::printf("RNQNX_WINDOW_ACTION %s\n", action.toUtf8().constData());
          std::fflush(stdout);
        });
  }
#endif
  rnqnx::fabric::QtQuickMountingLayer layer(
      factory, *mountRoot, kSurfaceId);
  rnqnx::fabric::ShadowViewMutationAdapter adapter(layer);
  adapter.mapComponent(QStringLiteral("View"), QStringLiteral("View"));
  adapter.mapComponent(QStringLiteral("Paragraph"), QStringLiteral("Text"));
  adapter.mapComponent(QStringLiteral("Image"), QStringLiteral("Image"));
  adapter.mapComponent(
      QStringLiteral("ScrollView"), QStringLiteral("ScrollView"));
  adapter.mapComponent(
      QStringLiteral("TextInput"), QStringLiteral("TextInput"));
  adapter.mapComponent(
      QStringLiteral("ActivityIndicatorView"),
      QStringLiteral("ActivityIndicatorView"));
  adapter.mapComponent(
      QStringLiteral("Switch"), QStringLiteral("Switch"));
  adapter.mapComponent(
      QStringLiteral("SafeAreaView"), QStringLiteral("View"));

  // Every build sends pointer and touch input to React. RNQNX_ENABLE_INPUT_LIFECYCLE
  // selects only the dispatcher's cancellation semantics (see QtTouchDispatcher.h);
  // before December 2026 the dispatcher itself sat behind that option, so a
  // default build's Pressable, ScrollView responders and Touchables got no input.
  // Outlive the host: stopping its surface can still remove captured targets.
  rnqnx::fabric::QtTouchDispatcher touchDispatcher(layer, *mountRoot);
  adapter.setTouchDispatcher(&touchDispatcher);
  window.installEventFilter(&touchDispatcher);
#ifdef RNQNX_ENABLE_CUTE_KEYBOARD
  touchDispatcher.addInputShield(*cuteKeyboard);
#endif
#ifdef RNQNX_ENABLE_QT_DOCUMENTS
  // Outlive every React host: the QnxDocuments Nitro class queues its calls
  // here from the JS thread until the host's teardown hook has run.
  rnqnx::runtime::QueuedCallTarget documentCalls;
  rnqnx::documents::QtDocuments documents(engine, window,
      [&layer](int tag) { return layer.itemForTag(tag); });
  const auto documentServices = rnqnx::documents::makeDocumentServices(documents, documentCalls);
  touchDispatcher.addInputShield(documents.inputShield());
#endif
#if RNQNX_ENABLE_WINDOW_CHROME
  if (chrome) for (auto* shield : chrome->inputShields()) touchDispatcher.addInputShield(*shield);
#endif
#if RNQNX_ENABLE_GESTURE_HANDLER
  // Fabric descriptors must exist before the first host builds its registry.
  rnqnx::gesture::registerComponents();
#endif
#if RNQNX_ENABLE_FRAME_TRACE
  std::shared_ptr<rnqnx::runtime::RuntimeTrace> trace;
  if (parser.isSet(traceOption) || parser.isSet(traceChromeOption)) {
    trace = std::make_shared<rnqnx::runtime::RuntimeTrace>(16384);
  }
#endif
#if RNQNX_ENABLE_DEV_SUPPORT
  // Kept across reloads: each reload builds a new React host underneath it.
  std::unique_ptr<rnqnx::runtime::QnxDevSupport> dev;
#if RNQNX_ENABLE_INSPECTOR
  // Declared after `dev`, so it goes first: its callbacks reach `dev`.
  std::unique_ptr<rnqnx::runtime::QnxInspector> inspector;
#endif
  bool reloadRequested = false;
  // Only quit the application loop from inside it: an exit() while
  // fetchBundle's own loop runs would also make every later nested loop
  // return at once. fetchBundle ends itself on reloadRequested.
  bool inApplicationLoop = false;
  const auto runApplicationLoop = [&inApplicationLoop]() {
    inApplicationLoop = true;
    const int code = QGuiApplication::exec();
    inApplicationLoop = false;
    return code;
  };
  if (devMode) {
    rnqnx::runtime::QnxDevSupport::Options devOptions;
    devOptions.server = *devServer;
    if (parser.isSet(devEntryOption)) devOptions.entry = parser.value(devEntryOption);
    devOptions.appId = identity.appId;
    dev = std::make_unique<rnqnx::runtime::QnxDevSupport>(devOptions, window, engine, *mountRoot);
    layer.addRoot(dev->logBoxRoot(), kLogBoxSurfaceId);
    touchDispatcher.addRootItem(dev->logBoxRoot());
    touchDispatcher.addInputShield(dev->inputShield());
    QObject::connect(dev.get(), &rnqnx::runtime::QnxDevSupport::reloadRequested, &app,
        [&reloadRequested, &inApplicationLoop](const QString&) {
          reloadRequested = true;
          if (inApplicationLoop) QCoreApplication::exit(0);
        });
#if RNQNX_ENABLE_INSPECTOR
    if (inspectorRequested) {
      // One debuggable page for the window, kept across reloads like `dev`.
      rnqnx::runtime::QnxInspector::Options inspectorOptions;
      inspectorOptions.server = *devServer;
      inspectorOptions.appId = identity.appId.isEmpty()
          ? rnqnx::runtime::defaultApplicationId() : identity.appId;
      inspectorOptions.appName = identity.displayName;
      inspectorOptions.onReload = [devPtr = dev.get()]() {
        devPtr->requestReload(QStringLiteral("DevTools"));
      };
      inspectorOptions.onPausedMessage = [devPtr = dev.get()](const std::optional<QString>& message) {
        if (message) {
          devPtr->showMessage(*message, QColor(QStringLiteral("#000000")),
                              QColor(QStringLiteral("#ffd54f")));
        } else {
          devPtr->hideMessage();
        }
      };
      inspector = std::make_unique<rnqnx::runtime::QnxInspector>(std::move(inspectorOptions));
      std::printf("RNQNX_INSPECTOR_DEVICE %s\n", inspector->deviceId().toUtf8().constData());
      std::fflush(stdout);
    }
#endif
    // The bundle comes over the network, so show the window (and its loading
    // banner) first.
    if (parser.isSet(fullscreenOption)) {
      window.showFullScreen();
    } else {
      window.show();
    }
  }
#endif
  int result = 0;
#if RNQNX_ENABLE_WINDOW_CHROME
  // --replace from a later launch: leave the event loop, whatever state the
  // app is in (fetching the bundle, showing the dev error screen, running).
  // Connected once, here, so it holds across reloads. The launcher escalates
  // to SIGTERM if this takes too long.
  if (singleInstance) {
    QObject::connect(singleInstance.get(), &rnqnx::window::SingleInstance::quitRequested, &app,
        [&quitByLaunch
#if RNQNX_ENABLE_DEV_SUPPORT
         , &reloadRequested, &inApplicationLoop
#endif
        ]() {
          std::printf("RNQNX_WINDOW_ACTION quit\n");
          std::fflush(stdout);
          quitByLaunch = true;
#if RNQNX_ENABLE_DEV_SUPPORT
          // Ends a bundle fetch in progress; the loops below then stop.
          reloadRequested = true;
          // Only exit() from inside the application loop: during a fetch it
          // would end every later nested loop at once.
          if (inApplicationLoop) QCoreApplication::exit(0);
#else
          QTimer::singleShot(0, QCoreApplication::instance(), []() { QCoreApplication::quit(); });
#endif
        });
  }
#endif
  for (;;) {
#if RNQNX_ENABLE_DEV_SUPPORT
  if (!quitByLaunch) reloadRequested = false;
  if (dev) {
    dev->resetForReload();
    const auto fetched = dev->fetchBundle();
    if (quitByLaunch) break;
    if (fetched.superseded || reloadRequested) continue;
    if (!fetched.ok) {
      dev->showError(fetched.errorTitle, fetched.errorMessage);
      if (parser.isSet(screenshotOption)) return 1;
      result = quitByLaunch ? 0 : runApplicationLoop();
      if (reloadRequested && !quitByLaunch) continue;
      break;
    }
    bundle = fetched.source;
    bundlePath = fetched.url;
  }
#endif
  result = [&]() {
  // Before a JavaScript runtime exists: an app that needs native code this
  // runner does not have must not reach evaluation (hardening item A4).
  const auto preflight = rnqnx::runtime::checkRuntimePreflight(
      readRunnerDetails(), readAppRequirements(), rnqnx::runtime::hermesBytecodeVersion(bundle));
  if (!std::holds_alternative<rnqnx::runtime::PreflightNotChecked>(preflight) &&
      !std::holds_alternative<rnqnx::runtime::PreflightCompatible>(preflight)) {
    const auto title = rnqnx::runtime::preflightTitle(preflight);
    const auto message = rnqnx::runtime::preflightMessage(preflight);
    std::fprintf(stderr, "RNQNX_PLAYGROUND_PREFLIGHT_FAILED %s\n%s\n",
                 title.toUtf8().constData(), message.toUtf8().constData());
#if RNQNX_ENABLE_DEV_SUPPORT
    if (dev && !parser.isSet(screenshotOption)) {
      dev->showError(title, message);
      return quitByLaunch ? 0 : runApplicationLoop();
    }
#endif
    return 1;
  }
#if RNQNX_ENABLE_FRAME_TRACE
  rnqnx::runtime::QtReactHost host(adapter, trace);
#else
  rnqnx::runtime::QtReactHost host(adapter);
#endif
#if RNQNX_ENABLE_WINDOW_API
  // GUI controller precedes runtime teardown. Its guard rejects any native
  // commands still queued when this application attempt exits or reloads.
  const auto apiCapabilities = chrome ? chrome->capabilities() :
      rnqnx::window::capabilitiesForPlatform(QGuiApplication::platformName());
  rnqnx::window::WindowSession windowSession(window, chrome.get(), apiCapabilities,
#ifdef RNQNX_WINDOWS_API
      closeGate.get()
#else
      nullptr
#endif
  );
  struct CloseWindowAdmission {
    rnqnx::window::WindowSession& session;
    ~CloseWindowAdmission() { session.shutdown(); }
  } closeWindowAdmission{windowSession};
#endif
  // A reload creates a new host. Keep this boundary explicit as well: only
  // reports from this application attempt can reject its startup or capture.
  const auto firstErrorReport = host.javaScriptErrors().size();
  const auto applicationFailure = [&, firstErrorReport]() -> QString {
#if defined(RNQNX_ENABLE_VULKAN)
    if (vulkanFailed.load()) return QStringLiteral("Qt Vulkan initialization failed");
#endif
    if (!host.lastError().isEmpty()) return host.lastError();
    const auto& reports = host.javaScriptErrors();
    for (auto i = firstErrorReport; i < reports.size(); ++i) {
      if (reports[i].isFatal) {
        return reports[i].message.empty()
            ? QStringLiteral("JavaScript reported a fatal error")
            : QString::fromStdString(reports[i].message);
      }
    }
    return {};
  };
  host.delegate().setTouchDispatcher(&touchDispatcher);
#if RNQNX_ENABLE_TABLET_INPUT
  const auto tabletBinding = touchDispatcher.bindTablet([&host](folly::dynamic payload) {
    host.callFunctionOnModule("RCTDeviceEventEmitter", "emit",
        folly::dynamic::array("rnqnxTablet", std::move(payload)), true);
  });
#endif
#if RNQNX_ENABLE_DEV_SUPPORT
  if (dev) {
    host.setTurboModuleProvider(
        [delegate = dev->delegate()](const std::string& name,
                                     const std::shared_ptr<facebook::react::CallInvoker>& jsInvoker) {
          return rnqnx::runtime::makeDevSupportModule(name, jsInvoker, delegate);
        });
    host.installGlobalEvalWithSourceUrl();
  }
#endif
#if RNQNX_ENABLE_INSPECTOR
  // Before anything runs in the runtime, so DevTools sees every script and
  // log. Declared after `host`: it ends its registration before the host goes
  // (and the host's teardown hook ends it anyway).
  std::optional<rnqnx::runtime::QnxInspectorRuntime> inspectorRuntime;
  if (inspector) inspectorRuntime.emplace(*inspector, host);
#endif
#ifdef RNQNX_PLAYGROUND_NITRO_QNX
#ifdef RNQNX_CONSUMER_NITRO_HEADER
  // Hybrid classes from the app's Nitro dependencies (docs/adr/0019), before
  // the Nitro proxy is installed into the runtime.
  rnqnx::consumer::registerNitroModules();
#endif
#ifdef RNQNX_PLAYGROUND_NITRO_QT
  const auto nitroDispatcher = std::make_shared<rnqnx::nitro::QtNitroDispatcher>(host.taskQueue());
  rnqnx::nitro::installQnxNitroRuntime(host.runtime(), nitroDispatcher);
#ifdef RNQNX_WINDOWS_API
  if (windowServices) {
    // The windows API owns JavaScript callbacks; its teardown hook releases
    // them on the JS thread before Hermes goes (ADR-0021).
    std::shared_ptr<rnqnx::nitro::QnxWindowsBackend> windowsBackend;
    host.runOnJsThread([&] {
      windowsBackend = rnqnx::nitro::installQnxWindows(nitroDispatcher, windowServices->services());
    });
    host.addTeardownHook([windowsBackend] { windowsBackend->teardown(); });
  }
#endif
#ifdef RNQNX_ENABLE_QT_DOCUMENTS
  {
    // The documents class owns pick Promises and drop listeners; its teardown
    // hook releases them on the JS thread before Hermes goes.
    std::shared_ptr<rnqnx::nitro::QnxDocumentsBackend> documentsBackend;
    host.runOnJsThread([&] {
      documentsBackend = rnqnx::nitro::installQnxDocuments(nitroDispatcher, documentServices);
    });
    host.addTeardownHook([documentsBackend] { documentsBackend->teardown(); });
  }
#endif
#else
  rnqnx::nitro::installQnxNitroRuntime(host.runtime());
#endif
#endif
#if RNQNX_ENABLE_WINDOW_API
  rnqnx::nitro::windowapi::installWindowHost(host, windowSession.state());
#endif
#ifdef RNQNX_MARATHON_NITRO
  // Marathon's own Nitro v1 adapter. The dispatcher is the Qt one over the
  // host's task queue, so Promises and callbacks reach JS on the owner thread
  // and accepted work is drained at host teardown, as on the QNX Qt path.
  rnqnx::nitro::installMarathonNitroRuntime(
      host.runtime(), std::make_shared<rnqnx::nitro::QtNitroDispatcher>(host.taskQueue()));
  if (parser.isSet(nitroProofOption)) {
    std::string proof;
    try {
      if (!host.evaluate(rnqnx::nitro::kMarathonNitroProofSource, "marathon-nitro-proof.js")) {
        throw std::runtime_error(host.lastError().toStdString());
      }
      proof = rnqnx::nitro::verifyMarathonNitroProof(host.runtime());
    } catch (const std::exception& error) {
      std::fprintf(stderr, "RNQNX_MARATHON_NITRO_FAILED %s\n", error.what());
      return 1;
    }
    std::printf("RNQNX_MARATHON_NITRO_OK %s\n", proof.c_str());
    std::fflush(stdout);
  }
#endif
#ifdef RNQNX_CONSUMER_EXPO_HEADER
  // Expo modules from the app's dependencies: globalThis.expo exists before
  // the bundle runs, which is the native-startup path expo-modules-core takes.
#if RNQNX_ENABLE_DEV_SUPPORT
  rnqnx::consumer::installExpoModules(host.runtime(), true);
#else
  rnqnx::consumer::installExpoModules(host.runtime(), false);
#endif
#endif
#if RNQNX_ENABLE_WORKLETS
  // react-native-worklets: a UI-worklet thread, its frame callbacks and the
  // WorkletsModule TurboModule. The host stops them before Hermes goes away.
  const auto worklets = rnqnx::worklets::QtWorkletsPlatform::install(host, &window);
#if RNQNX_ENABLE_REANIMATED
  rnqnx::reanimated::installReanimated(host, worklets);
#endif
#if RNQNX_ENABLE_GESTURE_HANDLER
  rnqnx::gesture::QtGesturePlatform::install(host, adapter, layer, window, worklets);
#endif
#endif
#ifdef RNQNX_ENABLE_GPU_BINDINGS
  rnqnx::gpu::attach(host, static_cast<float>(window.devicePixelRatio()));
#endif
  host.setInitialURL(launchURL);
  host.installTurboModuleBinding();
  host.installComponentProvider();
  host.installPlatformConstants();
  host.installTimers();
#ifdef RNQNX_MARATHON_HOST
  {
    // BackHandler.exitApp: the shell treats a client that leaves as closed
    // (docs/NATIVE_APP_LIFECYCLE.md). Quit through the event loop, not from
    // inside the JS call.
    auto& rt = host.runtime();
    rt.global().setProperty(rt, "__rnqnxMarathonExitApp",
        facebook::jsi::Function::createFromHostFunction(rt,
            facebook::jsi::PropNameID::forAscii(rt, "__rnqnxMarathonExitApp"), 0,
            [](facebook::jsi::Runtime&, const facebook::jsi::Value&,
               const facebook::jsi::Value*, size_t) {
              QMetaObject::invokeMethod(QCoreApplication::instance(), &QCoreApplication::quit,
                  Qt::QueuedConnection);
              return facebook::jsi::Value::undefined();
            }));
  }
#endif

  const bool evaluated = host.evaluate(bundle.toStdString(), bundlePath.toStdString());
#if RNQNX_ENABLE_TIMING_PROBE
  if (timing) timing->markBundleEvaluated();
#endif
  const auto bundleFailure = applicationFailure();
  if (!evaluated || !bundleFailure.isEmpty()) {
    std::fprintf(
        stderr,
        "RNQNX_PLAYGROUND_BUNDLE_FAILED %s\n",
        bundleFailure.toUtf8().constData());
#if RNQNX_ENABLE_DEV_SUPPORT
    if (dev && !parser.isSet(screenshotOption)) {
      // Keep the window: show the error and wait for a fix and a reload.
      dev->showError(QStringLiteral("The JavaScript bundle threw while loading"),
                     bundleFailure);
      return quitByLaunch ? 0 : runApplicationLoop();
    }
#endif
    return 1;
  }

  if (parser.isSet(fullscreenOption)) {
    window.showFullScreen();
  } else {
    window.show();
  }
  if (parser.isSet(probeSystemMoveOption)) {
    // One second after show, so the platform window exists. A platform that
    // does not implement the call returns false (QPlatformWindow base).
    QTimer::singleShot(1000, &window, [&window]() {
      const bool move = window.startSystemMove();
      QStringList resize;
      const std::pair<const char*, Qt::Edges> edges[] = {
          {"left", Qt::LeftEdge},     {"right", Qt::RightEdge},
          {"top", Qt::TopEdge},       {"bottom", Qt::BottomEdge},
          {"top-left", Qt::TopEdge | Qt::LeftEdge}, {"bottom-right", Qt::BottomEdge | Qt::RightEdge}};
      for (const auto& [name, edge] : edges) {
        resize << QStringLiteral("%1=%2").arg(QLatin1String(name)).arg(window.startSystemResize(edge) ? 1 : 0);
      }
      std::fprintf(stderr, "RNQNX_SYSTEM_MOVE_PROBE platform=%s startSystemMove=%d startSystemResize %s\n",
                   QGuiApplication::platformName().toUtf8().constData(), move ? 1 : 0,
                   resize.join(QLatin1Char(' ')).toUtf8().constData());
    });
  }
  // Without chrome the surface is the whole window, as before.
  QTimer surfaceResize;
  QSizeF surfaceSize(window.width(), window.height());
#if RNQNX_ENABLE_WINDOW_CHROME
  if (chrome) {
    surfaceSize = chrome->contentRoot().size();
    rnqnx::playground::bindTitleBarInset(*chrome, host, surfaceResize);
  }
#endif
  host.startSurface(
      kSurfaceId,
      identity.componentName.toStdString(),
      static_cast<float>(surfaceSize.width()),
      static_cast<float>(surfaceSize.height()));
  host.setWindowSize(static_cast<float>(surfaceSize.width()), static_cast<float>(surfaceSize.height()),
                     static_cast<float>(window.devicePixelRatio()));
#if RNQNX_ENABLE_TIMING_PROBE
  if (timing) timing->markSurfaceStarted();
#endif
  if (const auto failure = applicationFailure(); !failure.isEmpty()) {
    std::fprintf(stderr, "RNQNX_PLAYGROUND_RENDER_FAILED %s\n", failure.toUtf8().constData());
#if RNQNX_ENABLE_DEV_SUPPORT
    if (dev && !parser.isSet(screenshotOption)) {
      dev->showError(QStringLiteral("The JavaScript application failed to start"), failure);
      return quitByLaunch ? 0 : runApplicationLoop();
    }
#endif
    return 1;
  }

#if RNQNX_ENABLE_DEV_SUPPORT
  // Fast Refresh: what AppDelegate/ReactHost do on iOS and Android after the
  // bundle runs. HMRClient opens ws://<server>/hot and applies Metro's updates.
  // Signals are bound to `devScope` so they end with this host.
  QObject devScope;
  bool logBoxRunning = false;
  const auto stopLogBox = [&]() {
    if (!logBoxRunning) return;
    host.stopSurface(kLogBoxSurfaceId);
    dev->logBoxRoot().setVisible(false);
    logBoxRunning = false;
  };
  if (dev) {
    host.callFunctionOnModule("HMRClient", "setup",
        folly::dynamic::array(dev->platform().toStdString(), dev->bundleEntry().toStdString(),
                              dev->host().toStdString(), dev->port(), dev->hotLoadingEnabled(),
                              dev->scheme().toStdString()));
    QObject::connect(dev.get(), &rnqnx::runtime::QnxDevSupport::showLogBoxRequested, &devScope,
        [&]() {
          if (logBoxRunning) return;
          QQuickItem& root = dev->logBoxRoot();
          root.setVisible(true);
          host.startSurface(kLogBoxSurfaceId, "LogBox", static_cast<float>(root.width()),
                            static_cast<float>(root.height()));
          logBoxRunning = true;
          std::printf("RNQNX_DEV_LOGBOX shown\n");
          std::fflush(stdout);
        });
    QObject::connect(dev.get(), &rnqnx::runtime::QnxDevSupport::hideLogBoxRequested, &devScope,
        [&]() {
          stopLogBox();
          std::printf("RNQNX_DEV_LOGBOX hidden\n");
          std::fflush(stdout);
        });
    const auto resizeLogBox = [&]() {
      if (logBoxRunning) {
        host.resizeSurface(kLogBoxSurfaceId, static_cast<float>(dev->logBoxRoot().width()),
                           static_cast<float>(dev->logBoxRoot().height()));
      }
    };
    QObject::connect(&dev->logBoxRoot(), &QQuickItem::widthChanged, &devScope, resizeLogBox);
    QObject::connect(&dev->logBoxRoot(), &QQuickItem::heightChanged, &devScope, resizeLogBox);
    QObject::connect(dev.get(), &rnqnx::runtime::QnxDevSupport::menuItemSelected, &devScope,
        [&](const QString& title) {
          host.callFunctionOnModule("RCTDeviceEventEmitter", "emit",
              folly::dynamic::array("didPressMenuItem",
                                    folly::dynamic::object("title", title.toStdString())));
        });
    QObject::connect(dev.get(), &rnqnx::runtime::QnxDevSupport::hotLoadingToggled, &devScope,
        [&](bool enabled) {
          host.callFunctionOnModule("HMRClient", enabled ? "enable" : "disable",
                                    folly::dynamic::array());
        });
  }
#endif

  rnqnx::playground::followSurfaceSize(window, *mountRoot, host, adapter, kSurfaceId, surfaceResize);
#if RNQNX_ENABLE_WINDOW_CHROME
  if (singleInstance) {
    QObject::connect(singleInstance.get(), &rnqnx::window::SingleInstance::urlRequested, &window,
        [&host](const QString& url) {
          const bool accepted = host.deliverURL(url.toStdString());
          std::printf("RNQNX_LINK_URL %s %s\n", accepted ? "delivered" : "rejected",
                      url.toUtf8().constData());
          std::fflush(stdout);
        });
    const bool sizeKeepingManager = chrome && chrome->capabilities().clientMoveResize;
    QObject::connect(singleInstance.get(), &rnqnx::window::SingleInstance::restoreRequested,
        &window, [&window, sizeKeepingManager]() {
          std::printf("RNQNX_WINDOW_ACTION restore\n");
          std::fflush(stdout);
          rnqnx::window::restoreMinimizedWindow(window, sizeKeepingManager);
        });
  }
#endif

  if (parser.isSet(screenshotOption)) {
    for (int i = 0; i < 20; ++i) {
      host.runtime().drainMicrotasks();
      host.pumpEvents();
    }
    if (settleMs > 0) {
      // Slow targets can spend the whole capture interval mounting the first
      // frame. Start the clock only after the initial React work above.
      QEventLoop animation;
      QTimer microtasks;
      QObject::connect(&microtasks, &QTimer::timeout, &animation, [&host]() {
        host.runtime().drainMicrotasks();
      });
      microtasks.start(16);
      QTimer::singleShot(settleMs, &animation, &QEventLoop::quit);
      animation.exec();
      microtasks.stop();
      host.runtime().drainMicrotasks();
      host.pumpEvents();
    }
    if (const auto failure = applicationFailure(); !failure.isEmpty()) {
      std::fprintf(
          stderr,
          "RNQNX_PLAYGROUND_RENDER_FAILED %s\n",
          failure.toUtf8().constData());
      return 1;
    }
    const QImage frame = window.grabWindow();
    // Include React's surface cleanup in this one-shot trial while the runtime
    // is still available to report errors. Keep the captured frame unchanged.
    host.stopSurface(kSurfaceId);
    for (int i = 0; i < 20; ++i) {
      host.runtime().drainMicrotasks();
      host.pumpEvents();
    }
    // grabWindow and surface cleanup can process events. A valid Qt image
    // cannot turn a failed application or failed cleanup into a passing trial.
    if (const auto failure = applicationFailure(); !failure.isEmpty()) {
      std::fprintf(
          stderr,
          "RNQNX_PLAYGROUND_RENDER_FAILED %s\n",
          failure.toUtf8().constData());
      return 1;
    }
    if (frame.isNull() || !frame.save(parser.value(screenshotOption))) {
      std::fprintf(stderr, "Could not write the screenshot\n");
      return 1;
    }
    std::printf(
        "RNQNX_PLAYGROUND_SCREENSHOT %s %dx%d\n",
        parser.value(screenshotOption).toUtf8().constData(),
        frame.width(),
        frame.height());
    return 0;
  }

#if RNQNX_ENABLE_TIMING_PROBE
  if (timing) {
    // The same 16 ms microtask drain as a normal run; its quantisation is part
    // of what this run measures.
    QString timingFailure;
    QTimer timingDrain;
    QObject::connect(&timingDrain, &QTimer::timeout, [&]() {
      host.runtime().drainMicrotasks();
      if (timingFailure.isEmpty()) timingFailure = applicationFailure();
      if (!timingFailure.isEmpty()) {
        QMetaObject::invokeMethod(QCoreApplication::instance(), &QCoreApplication::quit,
                                  Qt::QueuedConnection);
      }
    });
    timingDrain.start(16);
    bool timingOk = false;
    timing->start([&timingOk](bool ok) {
      timingOk = ok;
      QMetaObject::invokeMethod(QCoreApplication::instance(), &QCoreApplication::quit,
                                Qt::QueuedConnection);
    });
    QGuiApplication::exec();
    timingDrain.stop();
    if (timingFailure.isEmpty()) timingFailure = applicationFailure();
    if (!timingFailure.isEmpty()) {
      std::fprintf(stderr, "RNQNX_PLAYGROUND_RENDER_FAILED %s\n", timingFailure.toUtf8().constData());
      return 1;
    }
    if (!timingOk) {
      if (!window.isVisible()) {
        std::fprintf(stderr, "RNQNX_TIMING_ABORTED the window closed before the run finished\n");
      } else {
        std::fprintf(stderr, "RNQNX_TIMING_NO_FRAME no frame swapped after the surface started\n");
      }
      return 1;
    }
    host.stopSurface(kSurfaceId);
    for (int i = 0; i < 20; ++i) {
      host.runtime().drainMicrotasks();
      host.pumpEvents();
    }
    if (const auto failure = applicationFailure(); !failure.isEmpty()) {
      std::fprintf(stderr, "RNQNX_PLAYGROUND_RENDER_FAILED %s\n", failure.toUtf8().constData());
      return 1;
    }
    const QString exportError = timing->writeJson(parser.value(timingOption));
    if (!exportError.isEmpty()) {
      std::fprintf(stderr, "RNQNX_TIMING_EXPORT_FAILED %s\n", exportError.toUtf8().constData());
      return 1;
    }
    std::printf("RNQNX_TIMING_EXPORTED %s\n", parser.value(timingOption).toUtf8().constData());
    return 0;
  }
#endif

  // React schedules through microtasks and the RuntimeScheduler; with a running
  // event loop the host still has to drain the microtask queue, so this pumps
  // it alongside Qt's own events.
  QTimer drainTimer;
  QObject::connect(&drainTimer, &QTimer::timeout, [&host]() {
    host.runtime().drainMicrotasks();
  });
  drainTimer.start(16);

#ifdef RNQNX_MARATHON_HOST
  // Marathon-Shell sends Back as XF86Back. JavaScript gets it as the
  // `hardwareBackPress` device event that React Native's BackHandler reads on
  // Android; the Marathon BackHandler override subscribes to it.
  rnqnx::marathon::BackKeyFilter backKey([&host]() {
    std::printf("RNQNX_MARATHON_BACK_KEY\n");
    std::fflush(stdout);
    static constexpr const char* kEmit =
        "(function(){var e=globalThis.__rctDeviceEventEmitter;"
        "if(e&&e.emit)e.emit('hardwareBackPress');})();";
    if (!host.evaluate(kEmit, "marathon-back-key.js")) {
      std::fprintf(stderr, "RNQNX_MARATHON_BACK_FAILED %s\n", host.lastError().toUtf8().constData());
    }
  });
  window.installEventFilter(&backKey);

  // Marathon-Shell's software keyboard, through Qt's Wayland text input. JS
  // gets keyboardWillShow/DidShow/WillHide/DidHide on RCTDeviceEventEmitter,
  // as on Android; React Native's Keyboard and KeyboardAvoidingView read them.
  // See native/platform/linux-host/MarathonKeyboard.hpp.
  QInputMethod* inputMethod = QGuiApplication::inputMethod();
  rnqnx::marathon::KeyboardFocusRequests keyboardFocus(inputMethod);
  rnqnx::marathon::KeyboardObserver keyboard(
      inputMethod,
      [mountRoot]() {
        return mountRoot->mapRectToScene(QRectF(0.0, 0.0, mountRoot->width(), mountRoot->height()));
      },
      [&host](const char* event, const QJsonObject& payload) {
        const QByteArray json = QJsonDocument(payload).toJson(QJsonDocument::Compact);
        std::printf("RNQNX_MARATHON_KEYBOARD %s %s\n", event, json.constData());
        std::fflush(stdout);
        host.callFunctionOnModule("RCTDeviceEventEmitter", "emit",
            folly::dynamic::array(event, folly::parseJson(json.toStdString())),
            /*ifRegistered=*/true);
      });
  QObject::connect(mountRoot, &QQuickItem::heightChanged, &keyboard,
                   &rnqnx::marathon::KeyboardObserver::update);
  QObject::connect(mountRoot, &QQuickItem::widthChanged, &keyboard,
                   &rnqnx::marathon::KeyboardObserver::update);
#endif

#if RNQNX_ENABLE_DEV_SUPPORT
  // A quit that arrived while the host was starting has no loop to leave yet.
  const int exitCode = quitByLaunch ? 0 : runApplicationLoop();
#else
  const int exitCode = QGuiApplication::exec();
#endif
#if RNQNX_ENABLE_DEV_SUPPORT
  // A reload tears this host down; stop LogBox first so its surface does not
  // outlive the runtime that renders it.
  if (dev) stopLogBox();
#endif
  return exitCode;
  }();
#if RNQNX_ENABLE_DEV_SUPPORT
  if (reloadRequested && !quitByLaunch) continue;
#endif
  break;
  }
#if RNQNX_ENABLE_FRAME_TRACE
  if (trace) {
    // The host is gone, so every producer has stopped; freeze once and write
    // each requested format from the same snapshot.
    const auto snapshot = trace->freeze();
    using rnqnx::runtime::TraceFileFormat;
    for (const auto& [option, format] : {std::pair{&traceOption, TraceFileFormat::Native},
                                         std::pair{&traceChromeOption, TraceFileFormat::Chrome}}) {
      if (!parser.isSet(*option)) continue;
      try {
        rnqnx::runtime::exportTraceFile(snapshot, format,
                                        QFile::encodeName(parser.value(*option)).toStdString());
      } catch (const std::exception&) {
        std::fprintf(stderr, "RNQNX_TRACE_EXPORT_FAILED format=%s\n",
                     format == TraceFileFormat::Chrome ? "chrome" : "native");
        return 1;
      }
      std::printf("RNQNX_TRACE_EXPORTED records=%zu dropped=%llu format=%s\n", snapshot.events.size(),
                  static_cast<unsigned long long>(snapshot.dropped),
                  format == TraceFileFormat::Chrome ? "chrome" : "native");
    }
  }
#endif
#if defined(RNQNX_ENABLE_VULKAN)
  if (vulkanFailed.load()) return 1;
#endif
  return result;
}
