import QtQuick

Rectangle {
    id: root
    required property KanbanDragLayer dragLayer
    required property string columnStatus
    objectName: "drop-placeholder-" + columnStatus
    radius: root.dragLayer.radius
    color: "transparent"
    border.color: root.dragLayer.accentColor
    Accessible.ignored: true
}
