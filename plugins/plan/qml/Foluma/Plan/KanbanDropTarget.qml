import QtQuick

DropArea {
    id: root
    required property KanbanDragLayer dragLayer
    required property string status
    property color accentColor: textPalette.highlight
    objectName: "drop-" + status
    enabled: dragLayer.dragging
    keys: ["foluma-plan-task"]
    SystemPalette {
        id: textPalette
    }
    onEntered: event => {
        event.accepted = event.source === dragLayer && dragLayer.controller.canDrop(dragLayer.controller.token, status);
        if (event.accepted)
            dragLayer.hoverStatus = status;
    }
    onExited: if (dragLayer.hoverStatus === status)
        dragLayer.hoverStatus = ""
    onDropped: event => {
        if (event.source === dragLayer && dragLayer.acceptDrop(status))
            event.acceptProposedAction();
    }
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
