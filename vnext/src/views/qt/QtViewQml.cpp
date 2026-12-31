// SPDX-License-Identifier: MIT
#include "react-native-qnx/views/QtViewQml.h"

namespace rnqnx::views {

const char* viewQml() {
  // One Rectangle draws both uniform and per-corner radii (Rectangle's
  // topLeftRadius and siblings, Qt 6.7+). The QtQuick.Shapes module this used
  // before is not on every target: the Rabbit R1 image ships Qt Quick without it,
  // so every View failed to load there. The Rectangle is decoration: a press on
  // it belongs to the View, so the touch dispatcher looks through it.
  return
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
}

}  // namespace rnqnx::views
