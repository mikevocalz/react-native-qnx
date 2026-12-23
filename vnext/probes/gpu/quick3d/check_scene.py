"""Load the exact embedded QML source without starting a rendering backend."""

import os
from pathlib import Path

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")

from PySide6.QtCore import QObject, QUrl, qVersion
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlComponent, QQmlEngine
from PySide6 import QtQuick, QtQuick3D

app = QGuiApplication([])
engine = QQmlEngine()
scene = QQmlComponent(engine, QUrl.fromLocalFile(str(Path(__file__).with_name("Cube.qml").resolve())))
if not scene.isReady():
    raise SystemExit(scene.errorString())
view = scene.create()
if not isinstance(view, QtQuick.QQuickItem):
    raise SystemExit(scene.errorString() or "Missing scene root")
model = view.findChild(QObject, "diagnosticCube")
if not model or model.property("source").toString().split("#")[-1] != "Cube":
    raise SystemExit("Missing built-in cube mesh")
if view.width() != 320 or view.height() != 240:
    raise SystemExit("Unexpected initial view dimensions")
print(f"Qt {qVersion()} QML scene construction passed. No GPU or display tested.")
