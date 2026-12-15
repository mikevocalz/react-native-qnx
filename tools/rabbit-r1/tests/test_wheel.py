"""Replay R1 wheel key events through the production Qt Quick tab bar on a host."""
import os
from pathlib import Path

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
os.environ.setdefault("QT_QUICK_BACKEND", "software")

from PySide6.QtCore import Qt, QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlComponent, QQmlEngine
from PySide6.QtQuick import QQuickWindow
from PySide6.QtTest import QTest


def main():
    app = QGuiApplication([])
    component = Path(__file__).resolve().parents[3] / "native/qt/nativeui/QtTabBar.qml"
    engine = QQmlEngine()
    qml = QQmlComponent(engine, QUrl.fromLocalFile(str(component)))
    if qml.isError():
        raise RuntimeError([error.toString() for error in qml.errors()])
    view = QQuickWindow()
    bar = qml.create()
    bar.setParentItem(view.contentItem())
    assert bar.setProperty("tabs", [{"key": name, "title": name} for name in ("Home", "List", "Settings")])
    assert bar.setProperty("activeKey", "Home")
    for width, height in ((480, 640), (640, 480)):
        view.resize(width, height)
        bar.setWidth(width)
        bar.setHeight(bar.property("barHeight"))
        bar.setY(height - bar.height())
        view.show()
        view.requestActivate()
        app.processEvents()
        bar.forceActiveFocus()
        assert bar.hasActiveFocus() and bar.property("mode") == "bottom"
        assert bar.property("width") == width and bar.y() + bar.height() == height
        # Linux OCH1970 reports EV_KEY down/up for each direction, without repeat.
        for key, expected in ((Qt.Key_Down, 1), (Qt.Key_Up, 0), (Qt.Key_Up, 2), (Qt.Key_Down, 0)):
            QTest.keyPress(view, key)
            assert bar.property("focusedIndex") == expected
            QTest.keyRelease(view, key)
            assert bar.property("focusedIndex") == expected
            assert bar.property("activeKey") == "Home"
    print("Qt wheel replay passed in both orientations: one focus move per key pair")


if __name__ == "__main__":
    main()
