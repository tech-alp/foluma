import QtQuick
import QtQuick.Layouts

Item {
    id: root
    required property PlanListModel sourceModel
    property color foreground: textPalette.text
    property color ghostColor: textPalette.base
    property color accentColor: textPalette.highlight
    property alias font: ghostTitle.font
    property bool motionEnabled: true
    readonly property alias controller: moveController
    readonly property bool dragging: moveController.active
    readonly property string message: moveController.message
    property string hoverStatus: ""
    property string droppedStatus: ""
    property point pointerPosition
    property size previewSize: Qt.size(280, 160)
    property point previewOffset: Qt.point(16, 16)
    property string previewNote: ""
    property bool previewReviewed: false
    property string announcement: ""
    property string gestureTaskId: ""
    property PlanListModel gestureModel
    property Item returnFocusItem
    signal taskFocusRequested(string taskId, string status)
    signal announced(string text)
    objectName: "kanbanDrag"
    z: 100
    SystemPalette {
        id: textPalette
    }
    function statusLabel(status: string): string {
        if (status === "todo")
            return qsTr("Açık");
        if (status === "doing")
            return qsTr("Yapılıyor");
        if (status === "done")
            return qsTr("Tamamlandı");
        return "";
    }
    function announce(text: string): void {
        if (!text.length)
            return;
        announcement = text;
        Accessible.announce(text);
        announced(text);
    }
    function beginTask(id: string, point: point, card: Item, focusItem: Item, press: point): int {
        const task = sourceModel.task(id);
        if (!task.id || dragging || controller.pending)
            return 0;
        gestureTaskId = id;
        gestureModel = sourceModel;
        returnFocusItem = focusItem;
        previewSize = card ? Qt.size(card.width, card.height) : Qt.size(280, 160);
        const origin = card ? card.mapToItem(root, 0, 0) : Qt.point(press.x - 16, press.y - 16);
        previewOffset = Qt.point(press.x - origin.x, press.y - origin.y);
        previewNote = task.note;
        previewReviewed = task.reviewed;
        pointerPosition = point;
        hoverStatus = "";
        droppedStatus = "";
        const token = moveController.begin(id);
        if (token) {
            forceActiveFocus(Qt.MouseFocusReason);
            announce(qsTr("%1 taşınıyor. Sütuna bırakın; Esc ile iptal edin.").arg(task.title));
        } else {
            gestureTaskId = "";
            gestureModel = null;
            returnFocusItem = null;
        }
        return token;
    }
    function movePointer(token: int, point: point): void {
        if (dragging && token === moveController.token)
            pointerPosition = point;
    }
    function acceptDrop(status: string): bool {
        if (!moveController.canDrop(moveController.token, status))
            return false;
        droppedStatus = status;
        return true;
    }
    function release(token: int): void {
        if (!dragging || token !== moveController.token)
            return;
        droppedStatus = "";
        const action = ghost.Drag.drop();
        const status = droppedStatus;
        if (action === Qt.MoveAction && status.length)
            moveController.finish(token, status);
        else
            moveController.cancel(token, qsTr("Taşıma iptal edildi."));
    }
    function cancel(token: int): void {
        moveController.cancel(token, qsTr("Taşıma iptal edildi."));
    }
    function changeStatus(id: string, status: string): void {
        if (sourceModel.setStatus(id, status, sourceModel.revision)) {
            taskFocusRequested(id, status);
            announce(qsTr("Görev %1 sütununa taşındı.").arg(statusLabel(status)));
        }
    }
    function completeGesture(): void {
        if (dragging || controller.pending || !gestureTaskId.length)
            return;
        const id = gestureTaskId;
        const model = gestureModel;
        const previousFocus = returnFocusItem;
        const token = controller.token;
        const result = controller.message;
        gestureTaskId = "";
        gestureModel = null;
        returnFocusItem = null;
        Qt.callLater(function () {
            if (controller.token !== token || !root.visible || !root.sourceModel || root.sourceModel !== model)
                return;
            const task = root.sourceModel.task(id);
            if (!task.id)
                return;
            if (previousFocus && previousFocus.visible && previousFocus.taskId === id && task.status === controller.fromStatus)
                previousFocus.forceActiveFocus(Qt.OtherFocusReason);
            else
                root.taskFocusRequested(id, task.status);
            root.announce(result + " " + qsTr("%1: %2.").arg(task.title).arg(root.statusLabel(task.status)));
        });
    }
    onHoverStatusChanged: {
        if (dragging && hoverStatus.length)
            announce(hoverStatus === controller.fromStatus ? qsTr("Durum değişmez.") : qsTr("Hedef: %1.").arg(statusLabel(hoverStatus)));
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
    Rectangle {
        id: ghost
        objectName: "dragGhost"
        visible: root.dragging
        x: Math.max(0, Math.min(root.pointerPosition.x - root.previewOffset.x, root.width - width))
        y: Math.max(0, Math.min(root.pointerPosition.y - root.previewOffset.y, root.height - height))
        width: Math.min(root.previewSize.width, root.width)
        height: Math.min(root.previewSize.height, root.height)
        radius: 8
        color: root.ghostColor
        border.color: root.accentColor
        border.width: 2
        Accessible.ignored: true
        scale: visible ? 1.02 : 1
        Behavior on scale {
            NumberAnimation {
                duration: root.motionEnabled ? 120 : 0
                easing.type: Easing.OutQuad
            }
        }
        Drag.active: moveController.active
        Drag.dragType: Drag.Internal
        Drag.source: root
        Drag.keys: ["foluma-plan-task"]
        Drag.supportedActions: Qt.MoveAction
        Drag.proposedAction: Qt.MoveAction
        Drag.hotSpot: Qt.point((root.pointerPosition.x - x - width / 2) / scale + width / 2, (root.pointerPosition.y - y - height / 2) / scale + height / 2)
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 12
            spacing: 8
            Text {
                id: ghostTitle
                objectName: "dragGhostTitle"
                Layout.fillWidth: true
                text: moveController.title
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                font.bold: true
                color: root.foreground
                Accessible.ignored: true
            }
            Text {
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: root.previewNote.length > 0
                text: root.previewNote
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
                color: root.foreground
                font.family: ghostTitle.font.family
                font.pixelSize: ghostTitle.font.pixelSize
                Accessible.ignored: true
            }
            Text {
                Layout.fillWidth: true
                text: root.previewReviewed ? qsTr("✓ İncelendi") : qsTr("○ İncelenmedi")
                textFormat: Text.PlainText
                color: root.foreground
                font.family: ghostTitle.font.family
                font.pixelSize: ghostTitle.font.pixelSize
                Accessible.ignored: true
            }
            Text {
                id: hint
                Layout.fillWidth: true
                text: root.hoverStatus === moveController.fromStatus ? qsTr("Durum değişmez · Esc iptal") : root.hoverStatus.length ? qsTr("%1 sütununa taşı · Esc iptal").arg(root.statusLabel(root.hoverStatus)) : qsTr("Sütuna bırakın · Esc iptal")
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: root.foreground
                font.family: ghostTitle.font.family
                font.pixelSize: ghostTitle.font.pixelSize
                Accessible.ignored: true
            }
        }
    }
}
