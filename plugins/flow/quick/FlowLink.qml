import QtQuick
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
    property bool passed: false
    property bool back: false
    readonly property color lineColor: passed ? theme.actionPrimary : theme.connector
    Accessible.ignored: true
    Shape {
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
    Rectangle {
        visible: !!root.label
        x: root.middle.x - width / 2
        y: root.middle.y - height / 2
        width: Math.min(caption.implicitWidth, 150) + 12
        height: 18
        color: root.theme.surfaceCanvas
        Text {
            id: caption
            anchors.fill: parent
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: root.label
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font.family: root.theme.fontFamily
            font.pixelSize: 12
            color: root.theme.contentSecondary
        }
    }
}
