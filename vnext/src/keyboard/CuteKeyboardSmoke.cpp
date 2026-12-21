#include "CuteKeyboard.h"

#include <QGuiApplication>
#include <QInputMethod>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QTest>

int main(int argc, char** argv) {
  if (!rnqnx::keyboard::prepare()) return 1;
  QGuiApplication app(argc, argv);
  QQuickWindow window;
  window.resize(720, 440);
  QQmlEngine engine;
  auto keyboard = rnqnx::keyboard::attach(engine, window);
  if (!keyboard || keyboard->isVisible()) return 2;

  QQmlComponent component(&engine);
  component.setData("import QtQuick\nTextInput { width: 300; height: 40 }", QUrl());
  std::unique_ptr<QObject> object(component.create());
  auto* input = qobject_cast<QQuickItem*>(object.get());
  if (!input) return 3;
  input->setParentItem(window.contentItem());
  window.show();
  if (!QTest::qWaitForWindowActive(&window)) return 4;
  input->forceActiveFocus();
  QGuiApplication::inputMethod()->show();
  if (!QTest::qWaitFor([&] { return keyboard->isVisible(); })) return 5;
  auto* key = keyboard->findChild<QQuickItem*>(QStringLiteral("inputPanelKey_q"));
  if (!key || !key->isVisible()) return 6;
  QTest::mouseClick(&window, Qt::LeftButton, Qt::NoModifier,
                    key->mapToScene(key->boundingRect().center()).toPoint());
  if (input->property("text").toString().toLower() != QStringLiteral("q")) return 7;

  QGuiApplication::inputMethod()->hide();
  return QTest::qWaitFor([&] { return !keyboard->isVisible(); }) ? 0 : 8;
}
