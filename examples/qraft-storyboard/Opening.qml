pragma ComponentBehavior: Bound
import QtQuick
import QtQuick3D
import QtQuick3D.Helpers

Rectangle {
    id: scene

    required property int frame
    required property int fps
    readonly property real time: frame / fps

    color: "#110e0d"

    View3D {
        anchors.fill: parent

        SceneEnvironment {
            id: studio
            backgroundMode: SceneEnvironment.Transparent
        }
        environment: studio

        PerspectiveCamera {
            position: Qt.vector3d(0, 0, 550)
            fieldOfView: 47
        }
        DirectionalLight {
            eulerRotation: Qt.vector3d(-32, 36, 25)
            color: "#fff0d1"
            brightness: 2.4
            ambientColor: "#332216"
        }
        DirectionalLight {
            eulerRotation: Qt.vector3d(63, -46, 8)
            color: "#eab561"
            brightness: 1.8
        }
        Model {
            position: Qt.vector3d(125, -8, 28)
            eulerRotation: Qt.vector3d(53 + 10 * Math.sin(scene.time), 10 + scene.time * 8, 32)
            geometry: TorusGeometry {
                radius: 124
                tubeRadius: 24
                rings: 96
                segments: 64
                asynchronous: false
            }
            materials: PrincipledMaterial {
                baseColor: "#c78e48"
                metalness: 0.72
                roughness: 0.23
            }
        }
    }

    Column {
        x: scene.width * 0.10
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8

        Text {
            text: "Qraft"
            textFormat: Text.PlainText
            color: "#fff7e8"
            font.pixelSize: Math.round(scene.height * 0.14)
            font.weight: Font.DemiBold
        }
        Text {
            text: "SCENE 01    /    NATIVE 3D"
            textFormat: Text.PlainText
            color: "#e2b57e"
            font.pixelSize: Math.round(scene.height * 0.029)
            font.letterSpacing: 2
        }
    }
}
