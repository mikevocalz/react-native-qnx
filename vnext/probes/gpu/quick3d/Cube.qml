import QtQuick
import QtQuick3D

View3D {
    width: 320
    height: 240
    renderMode: View3D.Offscreen
    environment: SceneEnvironment {
        backgroundMode: SceneEnvironment.Color
        clearColor: "#101820"
        tonemapMode: SceneEnvironment.TonemapModeNone
    }

    camera: lens
    PerspectiveCamera {
        id: lens
        z: 350
        clipNear: 1
        clipFar: 1000
    }

    Model {
        objectName: "diagnosticCube"
        source: "#Cube"
        eulerRotation: Qt.vector3d(22, 32, 0)
        materials: PrincipledMaterial {
            lighting: PrincipledMaterial.NoLighting
            baseColor: "#00ff00"
        }
    }
}
