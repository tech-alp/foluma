import QtQuick

DragHandler {
    id: pointer
    required property KanbanDragLayer dragLayer
    required property Item card
    required property Item focusItem
    required property string taskId
    enabled: focusItem.enabled
    target: null
    cursorShape: active ? Qt.ClosedHandCursor : Qt.OpenHandCursor
    onActiveChanged: {
        if (!active)
            return;
        const point = parent.mapToItem(dragLayer, centroid.position.x, centroid.position.y);
        const press = parent.mapToItem(dragLayer, centroid.pressPosition.x, centroid.pressPosition.y);
        dragLayer.beginTask(taskId, point, card, press);
    }
}
