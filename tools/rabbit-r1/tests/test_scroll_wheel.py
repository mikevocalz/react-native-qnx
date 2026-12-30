# SPDX-License-Identifier: MIT
"""Replay wheel input against the embedded production Qt Quick ScrollView."""
import ast
import os
from pathlib import Path
import re

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
os.environ.setdefault("QT_QUICK_BACKEND", "software")

from PySide6.QtCore import QEvent, QPoint, Qt, QUrl
from PySide6.QtGui import QGuiApplication, QKeyEvent
from PySide6.QtQml import QQmlComponent, QQmlEngine
from PySide6.QtQuick import QQuickWindow
from PySide6.QtTest import QTest


def source(keys):
    path = Path(__file__).resolve().parents[3] / "vnext/src/embed/CoreViewTypes.cpp"
    data = path.read_text().split("char* kScrollViewSource =", 1)[1].split("constexpr", 1)[0]
    if not keys:
        data = re.sub(r"#ifdef RNQNX_ENABLE_WHEEL_KEYS.*?#endif", "", data, flags=re.S)
    return "".join(ast.literal_eval(line.strip().rstrip(";")) for line in data.splitlines()
                   if line.strip().startswith('"')).encode()


def main():
    app = QGuiApplication([])
    engine = QQmlEngine()
    window = QQuickWindow()
    window.resize(480, 640)
    window.show()
    window.requestActivate()
    app.processEvents()
    items = []

    def mount(parent, keys=True):
        component = QQmlComponent(engine)
        component.setData(source(keys), QUrl())
        assert component.isReady(), component.errorString()
        view = component.create()
        items.extend([parent, component, view])
        view.setParent(parent)
        view.setParentItem(parent)
        view.setWidth(360)
        view.setHeight(360)
        view.setProperty("contentHeight", 650)
        view.setProperty("contentWidth", 360)
        view.setProperty("flickableDirection", 2)
        QTest.qWait(30)
        return view

    def check(view, y, x=0):
        QTest.qWait(210)
        assert (view.property("contentY"), view.property("contentX")) == (y, x), (
            view.property("contentY"), view.property("contentX"))

    def down():
        QTest.keyClick(window, Qt.Key_Down)

    default = mount(window.contentItem(), False)
    default.forceActiveFocus()
    down()
    check(default, 0)
    default.setVisible(False)
    default.setFocus(False)
    outer = mount(window.contentItem())
    assert outer.hasActiveFocus()
    down()
    down()
    QTest.keyClick(window, Qt.Key_Up)
    check(outer, 100)
    QTest.keyClick(window, Qt.Key_Up)
    check(outer, 0)
    inner = mount(outer.property("contentItem"))
    inner.setWidth(320)
    QTest.mouseClick(window, Qt.LeftButton, Qt.NoModifier, QPoint(50, 50))
    assert inner.hasActiveFocus()
    down()
    app.sendEvent(window, QKeyEvent(QEvent.KeyPress, Qt.Key_Down, Qt.NoModifier, "", True))
    QTest.keyClick(window, Qt.Key_Down, Qt.ShiftModifier)
    check(inner, 100)
    down()
    down()
    down()
    check(inner, 290)
    check(outer, 0)
    inner.setProperty("interactive", False)
    QTest.keyClick(window, Qt.Key_Up)
    check(inner, 290)
    check(outer, 0)
    inner.setProperty("interactive", True)
    inner.setProperty("flickableDirection", 1)
    inner.setProperty("contentWidth", 900)
    inner.setProperty("contentY", 0)
    window.resize(640, 480)
    down()
    check(inner, 0, 100)
    QTest.mouseClick(window, Qt.LeftButton, Qt.NoModifier, QPoint(345, 50))
    assert outer.hasActiveFocus()
    down()
    check(outer, 100)
    check(inner, 0, 100)
    editor_component = QQmlComponent(engine)
    editor_component.setData(b"import QtQuick\nTextInput { width: 120; height: 40 }", QUrl())
    editor = editor_component.create()
    editor.setParentItem(inner.property("contentItem"))
    editor.setX(110)
    editor.setY(120)
    editor.forceActiveFocus()
    QTest.mouseClick(window, Qt.LeftButton, Qt.NoModifier, QPoint(30, 30))
    assert editor.hasActiveFocus()
    down()
    check(outer, 100)
    check(inner, 0, 100)
    print("ScrollView wheel replay passed")


if __name__ == "__main__":
    main()
