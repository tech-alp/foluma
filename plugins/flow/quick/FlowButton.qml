import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Shapes
import Foluma.Editor

// A round player button; `path` is its symbol in a 24 px box.
Controls.Button {
    id: root
    required property ViewTheme theme
    required property string path
    property bool filled: false
    implicitWidth: 36
    implicitHeight: 36
    padding: 0
    Accessible.name: text
    contentItem: Item {
        Shape {
            anchors.centerIn: parent
            width: 24
            height: 24
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeWidth: -1
                fillColor: root.filled ? root.theme.actionForeground : root.enabled ? root.theme.contentSecondary : root.theme.outlineSubtle
                PathSvg {
                    path: root.path
                }
            }
        }
    }
    background: Rectangle {
        radius: height / 2
        color: root.filled ? root.theme.actionPrimary : root.hovered || root.down ? root.theme.surfaceContainer : "transparent"
        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            visible: root.visualFocus
            radius: height / 2
            color: "transparent"
            border.width: 2
            border.color: root.theme.actionPrimary
        }
    }
}
