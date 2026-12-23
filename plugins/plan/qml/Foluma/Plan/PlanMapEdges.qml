import QtQuick
import QtQuick.Shapes
import Foluma.Editor

Item {
    id: root
    required property var edges
    required property ViewTheme mapTheme
    property string selectedId: ""
    Accessible.ignored: true
    Repeater {
        model: root.edges
        Shape {
            id: edge
            required property var modelData
            readonly property color lineColor: modelData.to === root.selectedId ? root.mapTheme.actionPrimary : modelData.done ? root.mapTheme.statusSuccess : root.mapTheme.connector
            width: root.width
            height: root.height
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: edge.lineColor
                strokeWidth: 1.8
                fillColor: "transparent"
                startX: edge.modelData.x1
                startY: edge.modelData.y1
                PathCubic {
                    x: edge.modelData.x2
                    y: edge.modelData.y2 - 8
                    control1X: edge.modelData.x1
                    control1Y: (edge.modelData.y1 + edge.modelData.y2) / 2
                    control2X: edge.modelData.x2
                    control2Y: (edge.modelData.y1 + edge.modelData.y2) / 2
                }
            }
            ShapePath {
                strokeWidth: 0
                fillColor: edge.lineColor
                startX: edge.modelData.x2 - 5
                startY: edge.modelData.y2 - 9
                PathLine {
                    x: edge.modelData.x2 + 5
                    y: edge.modelData.y2 - 9
                }
                PathLine {
                    x: edge.modelData.x2
                    y: edge.modelData.y2
                }
                PathLine {
                    x: edge.modelData.x2 - 5
                    y: edge.modelData.y2 - 9
                }
            }
        }
    }
}
