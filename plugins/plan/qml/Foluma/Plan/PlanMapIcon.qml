import QtQuick
import QtQuick.Shapes

Item {
    id: root
    property string name: "document"
    property color color: "#56647a"
    implicitWidth: 24
    implicitHeight: 24
    Accessible.ignored: true
    readonly property var paths: ({
            document: "M5 3h14v18H5z M8 7h8 M8 11h8 M8 15h5",
            card: "M3 4h18v16H3z M3 9h18 M9 9v11 M5 12h2 M5 15h2",
            drag: "M8 6l-6 6 6 6 M2 12h20 M16 6l6 6-6 6",
            keyboard: "M3 5h18v14H3z M6 9h.1 M10 9h.1 M14 9h.1 M18 9h.1 M6 12h.1 M10 12h.1 M14 12h.1 M18 12h.1 M7 16h10",
            tests: "M8 3h8 M10 3v7L4 20q-1 1 1 1h14q2 0 1-1l-6-10V3 M8 15h8",
            handoff: "M4 12v9h16v-9 M12 3v13 M7 8l5-5 5 5",
            more: "M12 4v.1 M12 12v.1 M12 20v.1",
            stages: "M3 5h.1 M7 5h14 M3 12h.1 M7 12h14 M3 19h.1 M7 19h14",
            focus: "M5 3h14l3 9-3 9H5l-3-9z M9 9h6v6H9z",
            map: "M12 3v7 M5 16v-4h14v4 M9 3h6v5H9z M2 16h6v5H2z M16 16h6v5h-6z",
            book: "M12 5q-5-3-10-1v16q5-2 10 1 5-3 10-1V4q-5-2-10 1v16",
            leaf: "M4 21q1-11 16-18-1 15-13 15 M4 21l12-12"
        })
    Shape {
        width: 24
        height: 24
        scale: Math.min(root.width, root.height) / 24
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: root.color
            strokeWidth: root.name === "more" ? 3 : 1.7
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            fillColor: "transparent"
            PathSvg {
                path: root.paths[root.name] || root.paths.document
            }
        }
    }
}
