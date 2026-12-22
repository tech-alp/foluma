pragma ComponentBehavior: Bound
import QtQuick
import QtQml.Models

// The document is the only vertical viewport. An eager Column owns every
// card position and supplies the natural height; a drag replica lives elsewhere.
Item {
    id: root
    required property KanbanDragLayer dragLayer
    required property Item dropArea
    required property string columnStatus
    required property AbstractItemModel model
    required property Component delegate
    readonly property int count: cards.count
    readonly property bool interactive: false
    readonly property real contentHeight: stack.implicitHeight
    readonly property bool showPlaceholder: dragLayer.dragging && dragLayer.hoverStatus === columnStatus
    readonly property real spacing: 8
    property int placeholderIndex: -1
    property string placeholderBeforeId: ""
    objectName: "kanban-list-" + columnStatus
    implicitHeight: contentHeight

    function gapBefore(row: int): real {
        return showPlaceholder && placeholderIndex === row ? dragLayer.previewSize.height + spacing : 0;
    }

    function insertionAt(position: point): var {
        const y = mapFromItem(dragLayer, position.x, position.y).y;
        if (placeholder.visible && y >= placeholder.y - spacing / 2 && y < placeholder.y + placeholder.height + spacing / 2)
            return {
                index: placeholderIndex,
                beforeId: placeholderBeforeId
            };
        for (let i = 0; i < count; ++i) {
            const slot = cards.itemAt(i);
            if (!slot || slot.taskId === dragLayer.controller.taskId)
                continue;
            if (y < slot.y + slot.insertionGap + (slot.height - slot.insertionGap) / 2)
                return {
                    index: i,
                    beforeId: slot.taskId
                };
        }
        return {
            index: count,
            beforeId: ""
        };
    }

    function updatePlaceholder(): void {
        if (!showPlaceholder) {
            placeholderIndex = -1;
            placeholderBeforeId = "";
            return;
        }
        const target = insertionAt(dragLayer.pointerPosition);
        placeholderBeforeId = target.beforeId;
        placeholderIndex = target.index;
    }
    onShowPlaceholderChanged: updatePlaceholder()

    Connections {
        target: root.dragLayer
        function onPointerPositionChanged() {
            if (root.showPlaceholder)
                root.updatePlaceholder();
        }
        function onTaskFocusRequested(id: string, status: string) {
            if (!root.visible || status !== root.columnStatus)
                return;
            const row = root.dragLayer.sourceModel.statusIndexOfTask(id, status);
            const slot = cards.itemAt(row);
            if (slot && slot.taskId === id)
                slot.focusTask();
        }
    }

    Column {
        id: stack
        width: root.width
        spacing: root.spacing
        Repeater {
            id: cards
            model: root.model
            delegate: root.delegate
        }
        Item {
            id: tail
            width: stack.width
            height: root.showPlaceholder && root.placeholderIndex === root.count ? root.dragLayer.previewSize.height : 0
        }
    }
    KanbanInsertionMarker {
        id: placeholder
        dragLayer: root.dragLayer
        columnStatus: root.columnStatus
        readonly property Item nextSlot: root.placeholderIndex >= 0 && root.placeholderIndex < root.count ? cards.itemAt(root.placeholderIndex) : null
        y: nextSlot ? nextSlot.y : tail.y
        width: root.width
        height: root.dragLayer.previewSize.height
        visible: root.showPlaceholder && root.placeholderIndex >= 0
    }
}
