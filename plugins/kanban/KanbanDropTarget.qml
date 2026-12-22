import QtQuick

// The area that accepts a card. The insertion marker in the list shows where it lands.
Item {
    id: root
    required property KanbanDragLayer dragLayer
    required property string status
    objectName: "drop-" + status
    readonly property bool containsDrag: dragLayer.dragging && dragLayer.hoverStatus === status
    enabled: dragLayer.dragging
}
