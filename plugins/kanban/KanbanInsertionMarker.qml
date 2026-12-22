import QtQuick

Rectangle {
    id: root
    required property KanbanDragLayer dragLayer
    required property string columnStatus
    objectName: "drop-placeholder-" + columnStatus
    radius: 8
    color: "transparent"
    border.color: root.dragLayer.accentColor
    Accessible.ignored: true
}
