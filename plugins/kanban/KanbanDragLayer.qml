import QtQuick
import QtQuick.Effects
import QtQuick.Layouts
import Foluma.Plan

Item {
    id: root
    required property PlanListModel sourceModel
    property bool editable: sourceModel.editable
    onEditableChanged: if (!editable && dragging)
        cancel(moveController.token)
    property color foreground: textPalette.text
    property color accentColor: textPalette.highlight
    property bool motionEnabled: true
    // The columns lie below each other, and their cards have no frame.
    property bool stacked: false
    readonly property alias controller: moveController
    readonly property bool dragging: moveController.active
    readonly property string message: moveController.message
    property string hoverStatus: ""
    property point pointerPosition
    property size previewSize: Qt.size(280, 160)
    property point previewOffset: Qt.point(16, 16)
    property string previewStatus: "todo"
    property var columns: ({})
    property string announcement: ""
    property string gestureTaskId: ""
    property PlanListModel gestureModel
    signal taskFocusRequested(string taskId, string status)
    signal announced(string text)
    objectName: "kanbanDrag"
    z: 100
    SystemPalette {
        id: textPalette
    }
    function statusLabel(status: string): string {
        if (status === "todo")
            return qsTr("To do");
        if (status === "doing")
            return qsTr("In progress");
        if (status === "done")
            return qsTr("Done");
        return "";
    }
    function announce(text: string): void {
        if (!text.length)
            return;
        announcement = text;
        Accessible.announce(text);
        announced(text);
    }
    function beginTask(id: string, point: point, card: Item, press: point): int {
        const task = sourceModel.task(id);
        if (!task.id || dragging || controller.pending)
            return 0;
        gestureTaskId = id;
        gestureModel = sourceModel;
        previewSize = card ? Qt.size(card.width, card.height) : Qt.size(280, 160);
        const origin = card ? card.mapToItem(root, 0, 0) : Qt.point(press.x - 16, press.y - 16);
        previewOffset = Qt.point(press.x - origin.x, press.y - origin.y);
        previewStatus = task.status;
        pointerPosition = point;
        hoverStatus = "";
        const token = moveController.begin(id);
        if (token) {
            hoverStatus = columnAt(point);
            forceActiveFocus(Qt.MouseFocusReason);
            announce(qsTr("Moving %1. Drop it on a column, or press Esc to cancel.").arg(task.title));
        } else {
            gestureTaskId = "";
            gestureModel = null;
        }
        return token;
    }
    function movePointer(token: int, point: point): void {
        if (dragging && token === moveController.token) {
            pointerPosition = point;
            hoverStatus = columnAt(point);
        }
    }
    function columnAt(position: point): string {
        for (const status of Object.keys(columns)) {
            const list = columns[status];
            if (!list || !list.visible)
                continue;
            const target = list.dropArea;
            const point = target.mapFromItem(root, position.x, position.y);
            if (point.x >= 0 && point.y >= 0 && point.x < target.width && point.y < target.height)
                return status;
        }
        return "";
    }
    function release(token: int): void {
        if (!dragging || token !== moveController.token)
            return;
        const status = columnAt(pointerPosition);
        if (status.length) {
            const slot = columns[status].insertionAt(pointerPosition);
            moveController.finishAt(token, status, slot.beforeId);
        } else {
            moveController.cancel(token, qsTr("Move cancelled."));
        }
    }
    function cancel(token: int): void {
        moveController.cancel(token, qsTr("Move cancelled."));
    }
    function changeStatus(id: string, status: string): void {
        if (!editable)
            return;
        if (sourceModel.setStatus(id, status, sourceModel.revision)) {
            taskFocusRequested(id, status);
            announce(qsTr("Task moved to %1.").arg(statusLabel(status)));
        }
    }
    function completeGesture(): void {
        if (dragging || controller.pending || !gestureTaskId.length)
            return;
        const id = gestureTaskId;
        const model = gestureModel;
        const token = controller.token;
        const result = controller.message;
        gestureTaskId = "";
        gestureModel = null;
        Qt.callLater(function () {
            if (controller.token !== token || !root.visible || !root.sourceModel || root.sourceModel !== model)
                return;
            const task = root.sourceModel.task(id);
            if (!task.id)
                return;
            root.taskFocusRequested(id, task.status);
            root.announce(result + " " + qsTr("%1: %2.").arg(task.title).arg(root.statusLabel(task.status)));
        });
    }
    onHoverStatusChanged: {
        if (dragging && hoverStatus.length)
            announce(hoverStatus === controller.fromStatus ? qsTr("The status stays the same.") : qsTr("Target: %1.").arg(statusLabel(hoverStatus)));
    }
    onDraggingChanged: if (!dragging)
        hoverStatus = ""
    onVisibleChanged: if (!visible && dragging)
        cancel(moveController.token)
    Keys.onEscapePressed: event => {
        if (dragging) {
            cancel(moveController.token);
            event.accepted = true;
        }
    }
    Connections {
        target: moveController
        function onChanged() {
            root.completeGesture();
        }
    }
    KanbanMove {
        id: moveController
        objectName: "kanbanMove"
        sourceModel: root.sourceModel
    }
    PointHandler {
        id: boardPointer
        acceptedButtons: Qt.LeftButton
        target: null
        onPointChanged: {
            if (root.dragging && active)
                root.movePointer(moveController.token, point.position);
        }
        onActiveChanged: {
            if (!active && root.dragging)
                root.release(moveController.token);
        }
    }
    Item {
        id: ghost
        objectName: "dragGhost"
        visible: root.dragging
        x: Math.max(0, Math.min(root.pointerPosition.x - root.previewOffset.x, root.width - width))
        y: Math.max(0, Math.min(root.pointerPosition.y - root.previewOffset.y, root.height - height))
        width: Math.min(root.previewSize.width, root.width)
        height: Math.min(root.previewSize.height, root.height)
        Accessible.ignored: true

        RectangularShadow {
            anchors.fill: parent
            radius: 8
            blur: 24
            offset.y: 8
            color: Qt.rgba(0, 0, 0, 0.4)
        }
        KanbanCard {
            anchors.fill: parent
            clip: true
            taskId: moveController.taskId
            title: moveController.title
            description: root.gestureTaskId.length ? root.sourceModel.task(root.gestureTaskId).description || "" : ""
            status: root.previewStatus
            dragLayer: root
            replica: true
        }
        Rectangle {
            anchors.fill: parent
            radius: 8
            color: "transparent"
            border.color: root.accentColor
        }
    }
}
