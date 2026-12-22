import QtQuick

Item {
    id: root
    required property KanbanDragLayer dragLayer
    required property string status
    property color accentColor: dragLayer.accentColor
    objectName: "drop-" + status
    readonly property bool containsDrag: dragLayer.dragging && dragLayer.hoverStatus === status
    enabled: dragLayer.dragging
    Rectangle {
        objectName: "drop-highlight-" + root.status
        anchors.fill: parent
        visible: root.containsDrag && root.dragLayer.dragging
        radius: 8
        color: Qt.rgba(root.accentColor.r, root.accentColor.g, root.accentColor.b, 0.1)
        border.color: root.accentColor
        border.width: 2
        Accessible.ignored: true
    }
}
