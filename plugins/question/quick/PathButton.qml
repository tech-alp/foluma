import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Shapes
import Foluma.Editor

// A quiet button with a drawn symbol; `path` is its outline in a 24 px box.
Controls.Button {
    id: root
    required property ViewTheme theme
    required property string path
    implicitWidth: 40
    implicitHeight: 40
    padding: 0
    Accessible.name: text
    contentItem: Item {
        Shape {
            anchors.centerIn: parent
            width: 24
            height: 24
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeWidth: 2
                strokeColor: root.theme.contentPrimary
                fillColor: "transparent"
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                PathSvg {
                    path: root.path
                }
            }
        }
    }
    background: Rectangle {
        radius: root.theme.radiusSmall
        color: root.hovered || root.down ? root.theme.surfaceRaised : root.theme.surfaceContainer
        border.width: root.visualFocus ? 2 : 0
        border.color: root.theme.actionPrimary
    }
}
