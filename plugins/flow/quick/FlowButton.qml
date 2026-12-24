import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Shapes
import Foluma.Editor

// A player button; `path` is its symbol in a 24 px box.
Controls.Button {
    id: root
    required property ViewTheme theme
    required property string path
    property bool filled: false
    implicitWidth: 32
    implicitHeight: 32
    padding: 0
    Accessible.name: text
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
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
        radius: root.theme.radiusSmall
        color: root.filled ? root.theme.actionPrimary : root.hovered || root.down ? root.theme.surfaceContainer : "transparent"
        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            visible: root.visualFocus
            radius: root.theme.radiusSmall + 3
            color: "transparent"
            border.width: 2
            border.color: root.theme.actionPrimary
        }
    }
}
