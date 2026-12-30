#include "react-native-qnx/embed/CoreViewTypes.h"

#include "react-native-qnx/fabric/ShadowViewMutationAdapter.h"
#include "react-native-qnx/views/QtQuickItemFactory.h"
#include "react-native-qnx/views/QtTextInputQml.h"

#include <QByteArray>
#include <QString>

namespace rnqnx::embed {
namespace {

// One Rectangle draws both uniform and per-corner radii (Rectangle's
// topLeftRadius and siblings, Qt 6.7+). The QtQuick.Shapes module this used
// before is not on every target: the Rabbit R1 image ships Qt Quick without it,
// so every View failed to load there. The Rectangle is decoration: a press on
// it belongs to the View, so the touch dispatcher looks through it.
constexpr const char* kViewSource =
    "import QtQuick\n"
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
    "    property bool rnqnxInputTransparent: true\n"
    "    anchors.fill: parent\n"
    "    color: root.backgroundColor\n"
    "    radius: root.radius\n"
    "    topLeftRadius: root.usePerCornerRadius ? root.topLeftRadius : root.radius\n"
    "    topRightRadius: root.usePerCornerRadius ? root.topRightRadius : root.radius\n"
    "    bottomRightRadius: root.usePerCornerRadius ? root.bottomRightRadius : root.radius\n"
    "    bottomLeftRadius: root.usePerCornerRadius ? root.bottomLeftRadius : root.radius\n"
    "    border.width: root.borderWidth\n"
    "    border.color: root.borderColor\n"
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
#ifdef RNQNX_ENABLE_WHEEL_KEYS
    "  function claimIfIdle() {\n"
    "    if (visible && enabled && interactive && root.Window.window &&\n"
    "        (!root.Window.window.activeFocusItem || root.Window.window.activeFocusItem === root.Window.window.contentItem))\n"
    "      forceActiveFocus();\n"
    "  }\n"
    "  Window.onWindowChanged: Qt.callLater(claimIfIdle)\n"
    "  onVisibleChanged: if (visible) Qt.callLater(claimIfIdle)\n"
    "  onInteractiveChanged: if (interactive) Qt.callLater(claimIfIdle)\n"
    "  onMovementStarted: if (dragging) forceActiveFocus()\n"
    "  TapHandler {\n"
    "    enabled: root.interactive\n"
    "    onTapped: (point) => {\n"
    "      // A passive handler also sees taps in nested lists and editors.\n"
    "      let item = root.contentItem;\n"
    "      while (item) {\n"
    "        const pos = item.mapFromItem(root.contentItem, point.position);\n"
    "        item = item.childAt(pos.x, pos.y);\n"
    "        if (item && (item.wheelStep !== undefined || item.inputMethodHints !== undefined))\n"
    "          return;\n"
    "      }\n"
    "      root.forceActiveFocus();\n"
    "    }\n"
    "  }\n"
    "  Keys.onPressed: event => {\n"
    "    if (!activeFocus || !interactive || !visible || event.modifiers !== Qt.NoModifier ||\n"
    "        (event.key !== Qt.Key_Up && event.key !== Qt.Key_Down))\n"
    "      return;\n"
    "    event.accepted = true;\n"
    "    if (event.isAutoRepeat || dragging)\n"
    "      return;\n"
    "    const horizontal = flickableDirection === Flickable.HorizontalFlick;\n"
    "    const step = Math.min(wheelStep, (horizontal ? width : height) / 3);\n"
    "    const delta = event.key === Qt.Key_Up ? step : -step;\n"
    "    scrollWheel(horizontal ? delta : 0, horizontal ? 0 : delta);\n"
    "  }\n"
#endif
    "  function stopWheel() {\n"
    "    wheelX.stop();\n"
    "    wheelY.stop();\n"
    "  }\n"
    "  onDraggingChanged: if (dragging) stopWheel()\n"
    "  Connections { target: root; function onInteractiveChanged() { if (!root.interactive) root.stopWheel(); } }\n"
    "  function scrollWheel(dx, dy) {\n"
    "      if (!interactive || dragging)\n"
    "        return false;\n"
    "      if (flicking) cancelFlick();\n"
    "      const maxX = root.originX + Math.max(0, root.contentWidth - root.width);\n"
    "      const maxY = root.originY + Math.max(0, root.contentHeight - root.height);\n"
    "      const fromX = wheelX.running ? root.wheelTargetX : root.contentX;\n"
    "      const fromY = wheelY.running ? root.wheelTargetY : root.contentY;\n"
    "      const toX = root.clampTo(fromX - dx, root.originX, maxX);\n"
    "      const toY = root.clampTo(fromY - dy, root.originY, maxY);\n"
    "      let moved = false;\n"
    "      if (toX !== fromX) { root.wheelTargetX = toX; wheelX.to = toX; wheelX.restart(); moved = true; }\n"
    "      if (toY !== fromY) { root.wheelTargetY = toY; wheelY.to = toY; wheelY.restart(); moved = true; }\n"
    "      return moved;\n"
    "  }\n"
    "  WheelHandler {\n"
    "    enabled: root.interactive\n"
    "    target: null\n"
    "    acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad\n"
    "    onWheel: (event) => {\n"
    "      let dx = event.pixelDelta.x !== 0 ? event.pixelDelta.x\n"
    "                                          : event.angleDelta.x / root.notchUnits * root.wheelStep;\n"
    "      let dy = event.pixelDelta.y !== 0 ? event.pixelDelta.y\n"
    "                                          : event.angleDelta.y / root.notchUnits * root.wheelStep;\n"
    "      if ((event.modifiers & Qt.ShiftModifier) && dx === 0) { dx = dy; dy = 0; }\n"
    "      event.accepted = root.scrollWheel(dx, dy);\n"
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
}  // namespace

void registerCoreViewTypes(views::QtQuickItemFactory& factory) {
  factory.registerType(QStringLiteral("View"), QByteArray(kViewSource));
  factory.registerType(QStringLiteral("Text"), QByteArray(kTextSource));
  factory.registerType(QStringLiteral("Image"), QByteArray(kImageSource));
  factory.registerType(QStringLiteral("ScrollView"), QByteArray(kScrollViewSource));
  factory.registerType(QStringLiteral("TextInput"), QByteArray(views::textInputQml()));
  factory.registerType(QStringLiteral("ActivityIndicatorView"), QByteArray(kActivityIndicatorSource));
  factory.registerType(QStringLiteral("Switch"), QByteArray(kSwitchSource));
}

void mapCoreComponents(fabric::ShadowViewMutationAdapter& adapter) {
  adapter.mapComponent(QStringLiteral("View"), QStringLiteral("View"));
  adapter.mapComponent(QStringLiteral("Paragraph"), QStringLiteral("Text"));
  adapter.mapComponent(QStringLiteral("Image"), QStringLiteral("Image"));
  adapter.mapComponent(QStringLiteral("ScrollView"), QStringLiteral("ScrollView"));
  // RN 0.89 registers ScrollContentView as a Fabric descriptor; it is the
  // scrollable content container inside the Flickable and renders as a view.
  adapter.mapComponent(QStringLiteral("ScrollContentView"), QStringLiteral("View"));
  adapter.mapComponent(QStringLiteral("TextInput"), QStringLiteral("TextInput"));
  adapter.mapComponent(QStringLiteral("ActivityIndicatorView"), QStringLiteral("ActivityIndicatorView"));
  adapter.mapComponent(QStringLiteral("Switch"), QStringLiteral("Switch"));
  adapter.mapComponent(QStringLiteral("SafeAreaView"), QStringLiteral("View"));
}

}  // namespace rnqnx::embed
