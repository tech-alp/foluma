import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Shapes

// A round player button; `path` is its symbol in a 24 px box.
Controls.Button {
    id: root
    required property FlowPalette colors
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
                fillColor: root.filled ? root.colors.activeText : root.enabled ? root.colors.mutedText : root.colors.outline
                PathSvg {
                    path: root.path
                }
            }
        }
    }
    background: Rectangle {
        radius: height / 2
        color: root.filled ? root.colors.active : root.hovered || root.down ? root.colors.hover : "transparent"
        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            visible: root.visualFocus
            radius: height / 2
            color: "transparent"
            border.width: 2
            border.color: root.colors.active
        }
    }
}
