import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Shapes
import Foluma.Editor

// An arrow between two steps, with its label.
Item {
    id: root
    required property ViewTheme theme
    // The cubic curve {x1, y1, cx1, cy1, cx2, cy2, x2, y2}; (dx, dy) is the direction of its end.
    required property var curve
    // Where the label goes.
    required property point middle
    property string label
    readonly property real labelWidth: caption.width
    // The label stays right of this.
    property real leftEdge: 0
    // The label can be clicked to take this arrow.
    property bool open: false
    signal clicked
    property bool passed: false
    property bool back: false
    readonly property color lineColor: passed ? theme.actionPrimary : theme.connector
    Shape {
        Accessible.ignored: true
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: root.lineColor
            strokeWidth: root.passed ? 2.5 : 1.5
            strokeStyle: root.back ? ShapePath.DashLine : ShapePath.SolidLine
            dashPattern: [3.5, 3.5]
            capStyle: ShapePath.FlatCap
            fillColor: "transparent"
            startX: root.curve.x1
            startY: root.curve.y1
            PathCubic {
                // The line ends inside the head, so its blunt end does not show at the tip.
                x: root.curve.x2 - root.curve.dx * 6
                y: root.curve.y2 - root.curve.dy * 6
                control1X: root.curve.cx1
                control1Y: root.curve.cy1
                control2X: root.curve.cx2
                control2Y: root.curve.cy2
            }
        }
        ShapePath {
            strokeWidth: -1
            fillColor: root.lineColor
            startX: root.curve.x2
            startY: root.curve.y2
            PathLine {
                x: root.curve.x2 - root.curve.dx * 9 - root.curve.dy * 5
                y: root.curve.y2 - root.curve.dy * 9 - root.curve.dx * 5
            }
            PathLine {
                x: root.curve.x2 - root.curve.dx * 9 + root.curve.dy * 5
                y: root.curve.y2 - root.curve.dy * 9 + root.curve.dx * 5
            }
        }
    }
    Controls.AbstractButton {
        id: caption
        visible: !!root.label
        enabled: root.open
        x: Math.max(root.leftEdge, root.middle.x - width / 2)
        y: root.middle.y - height / 2
        width: Math.min(implicitWidth, 150)
        height: 24
        leftPadding: 6
        rightPadding: 6
        text: root.label
        Accessible.name: qsTr("Take the way %1").arg(text)
        onClicked: root.clicked()
        Keys.onReturnPressed: click()
        Keys.onEnterPressed: click()
        contentItem: Text {
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: caption.text
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font.family: root.theme.fontFamily
            font.pixelSize: 12
            font.weight: Font.DemiBold
            color: root.open ? root.theme.currentContent : root.theme.contentBody
        }
        background: Rectangle {
            radius: root.theme.radiusSmall
            color: root.open ? root.theme.currentContainer : root.theme.surfaceContainer
            border.width: caption.visualFocus ? 2 : caption.hovered ? 1 : 0
            border.color: root.theme.actionPrimary
        }
    }
}
