import QtQuick

ListView {
    id: root
    required property KanbanDragLayer dragLayer
    required property string columnStatus
    readonly property bool showPlaceholder: dragLayer.dragging && dragLayer.hoverStatus === columnStatus && dragLayer.controller.fromStatus !== columnStatus
    readonly property int placeholderIndex: showPlaceholder ? dragLayer.sourceModel.statusIndexOfTask(dragLayer.controller.taskId, columnStatus) : -1
    readonly property real placeholderHeight: dragLayer.previewSize.height
    readonly property int motionDuration: dragLayer.motionEnabled ? 160 : 0
    property real edgeScrollVelocity: 0
    objectName: "kanban-list-" + columnStatus
    clip: true
    reuseItems: true
    boundsBehavior: Flickable.StopAtBounds
    acceptedButtons: Qt.NoButton
    function gapBefore(row: int): real {
        return showPlaceholder && placeholderIndex === row ? placeholderHeight + spacing : 0;
    }
    function focusTask(id: string): void {
        const row = dragLayer.sourceModel.statusIndexOfTask(id, columnStatus);
        if (row < 0 || row >= count)
            return;
        positionViewAtIndex(row, ListView.Contain);
        forceLayout();
        Qt.callLater(function () {
            const item = root.itemAtIndex(row);
            if (item && item.taskId === id)
                item.focusTask();
        });
    }
    function advanceScroll(seconds: real): void {
        const point = dragLayer.mapToItem(root, dragLayer.pointerPosition.x, dragLayer.pointerPosition.y);
        const band = Math.min(48, height / 4);
        let proximity = 0;
        if (point.x >= 0 && point.x <= width && point.y >= 0 && point.y <= height && band > 0) {
            if (point.y < band)
                proximity = -(band - point.y) / band;
            else if (point.y > height - band)
                proximity = (point.y - height + band) / band;
        }
        edgeScrollVelocity = proximity * Math.abs(proximity) * 650;
        const end = originY + Math.max(0, contentHeight - height);
        contentY = Math.max(originY, Math.min(end, contentY + edgeScrollVelocity * Math.min(seconds, 0.05)));
    }
    Connections {
        target: root.dragLayer
        function onTaskFocusRequested(id: string, status: string) {
            if (root.visible && status === root.columnStatus)
                root.focusTask(id);
        }
    }
    FrameAnimation {
        id: scrollDriver
        running: root.visible && root.dragLayer.dragging && root.dragLayer.hoverStatus === root.columnStatus
        onTriggered: root.advanceScroll(frameTime)
        onRunningChanged: if (!running) {
            root.edgeScrollVelocity = 0;
            root.forceLayout();
            root.contentY = Math.round(root.contentY);
        }
    }
    add: Transition {
        NumberAnimation {
            property: "opacity"
            from: 0
            to: 1
            duration: root.motionDuration
        }
    }
    remove: Transition {
        NumberAnimation {
            property: "opacity"
            to: 0
            duration: root.motionDuration
        }
    }
    displaced: Transition {
        NumberAnimation {
            properties: "x,y"
            duration: root.motionDuration
            easing.type: Easing.OutQuad
        }
    }
    footer: Item {
        width: root.width
        height: root.showPlaceholder && root.placeholderIndex === root.count ? root.placeholderHeight + root.spacing : 0
    }
    Rectangle {
        id: placeholder
        parent: root.contentItem
        objectName: "drop-placeholder-" + root.columnStatus
        readonly property Item nextItem: {
            const scrollPosition = root.contentY;
            return root.itemAtIndex(root.placeholderIndex);
        }
        x: 0
        y: nextItem ? nextItem.y : root.placeholderIndex === root.count ? root.contentHeight - root.footerItem.height : -height * 2
        width: root.width
        height: root.placeholderHeight
        visible: root.showPlaceholder
        radius: 8
        color: Qt.rgba(root.dragLayer.accentColor.r, root.dragLayer.accentColor.g, root.dragLayer.accentColor.b, 0.08)
        border.width: 2
        border.color: root.dragLayer.accentColor
        Accessible.ignored: true
        Text {
            anchors.centerIn: parent
            width: parent.width - 24
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            text: qsTr("+ %1 sütununa taşı").arg(root.dragLayer.statusLabel(root.columnStatus))
            textFormat: Text.PlainText
            color: root.dragLayer.foreground
            Accessible.ignored: true
        }
    }
}
