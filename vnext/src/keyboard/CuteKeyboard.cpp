#include "CuteKeyboard.h"

#include <QDebug>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QUrl>

namespace rnqnx::keyboard {

bool prepare() {
  const auto existing = qgetenv("QT_IM_MODULE");
  if ((!existing.isEmpty() && existing != "cutekeyboard") ||
      !qgetenv("QT_IM_MODULES").isEmpty()) {
    qCritical("CuteKeyboard cannot replace another configured input method");
    return false;
  }
  if (!qEnvironmentVariableIsSet("QT_QUICK_CONTROLS_STYLE") &&
      !qputenv("QT_QUICK_CONTROLS_STYLE", "Basic")) return false;
  return qputenv("QT_IM_MODULE", "cutekeyboard");
}

std::unique_ptr<QQuickItem> attach(QQmlEngine& engine, QQuickWindow& window) {
  // The plugin registers its singleton types when Qt loads the input context.
  // Fail before exposing a nonfunctional keyboard when QPA cannot load it.
  if (qmlTypeId("CuteKeyboard", 1, 0, "InputEngine") < 0) {
    qCritical("CuteKeyboard input context unavailable. Check QT_PLUGIN_PATH and the target Qt ABI.");
    return {};
  }
  // Import the embedded QML directory directly. QPA already loaded the plugin.
  QQmlComponent component(&engine);
  component.setData(R"QML(
import QtQuick
import "qrc:/QtQuick/CuteKeyboard/qml" as Cute
Cute.InputPanel {
    visible: Qt.inputMethod.visible
    width: parent ? parent.width : 0
    height: parent ? Math.min(parent.height * 0.5, Math.max(width / 4, 200)) : 0
    y: parent ? parent.height - (visible ? height : 0) : 0
    z: 1000000
    availableLanguageLayouts: ["En", "Es"]
    languageLayout: Qt.locale().name.split("_")[0] === "es" ? "Es" : "En"
}
)QML", QUrl(QStringLiteral("qrc:/rnqnx/StandaloneKeyboard.qml")));
  std::unique_ptr<QObject> object(component.create());
  auto* panel = qobject_cast<QQuickItem*>(object.get());
  if (!panel) {
    qCritical().noquote() << "Cannot create CuteKeyboard panel:" << component.errorString();
    return {};
  }
  panel->setParentItem(window.contentItem());
  object.release();
  return std::unique_ptr<QQuickItem>(panel);
}

}  // namespace rnqnx::keyboard
