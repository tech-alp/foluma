import QtQuick

Rectangle {
    id: root
    required property KanbanDragLayer dragLayer
    required property string taskId
    required property string title
    property Item sourceItem
    property Item statusControl
    property color foreground: textPalette.text
    property color hoverColor: textPalette.button
    property alias font: grip.font
    implicitWidth: 36
    implicitHeight: 36
    radius: 6
    color: hover.hovered || activeFocus ? hoverColor : "transparent"
    border.width: activeFocus ? 2 : 0
    border.color: dragLayer.accentColor
    enabled: dragLayer.sourceModel && dragLayer.sourceModel.editable && !dragLayer.controller.pending
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Taşı: %1").arg(title)
    Accessible.description: qsTr("Başka sütuna sürükleyin. Boşluk veya Enter ile görev durumu alanına geçin.")
    Accessible.onPressAction: focusStatus()
    Keys.onSpacePressed: focusStatus()
    Keys.onReturnPressed: focusStatus()
    Keys.onEnterPressed: focusStatus()
    SystemPalette {
        id: textPalette
    }
    function focusStatus(): void {
        if (statusControl)
            statusControl.forceActiveFocus(Qt.TabFocusReason);
    }
    function cancelGesture(): void {
        if (pointer.token && dragLayer)
            dragLayer.cancel(pointer.token);
        pointer.token = 0;
    }
    Text {
        id: grip
        anchors.centerIn: parent
        text: "⋮⋮"
        color: root.foreground
        font.pixelSize: 20
    }
    TapHandler {
        onTapped: root.focusStatus()
    }
    HoverHandler {
        id: hover
    }
    DragHandler {
        id: pointer
        target: null
        cursorShape: active ? Qt.ClosedHandCursor : Qt.OpenHandCursor
        property int token: 0
        onActiveChanged: {
            if (active) {
                const point = root.mapToItem(root.dragLayer, centroid.position.x, centroid.position.y);
                const press = root.mapToItem(root.dragLayer, centroid.pressPosition.x, centroid.pressPosition.y);
                token = root.dragLayer.beginTask(root.taskId, point, root.sourceItem, root, press);
            } else {
                if (token && root.dragLayer)
                    root.dragLayer.release(token);
                token = 0;
            }
        }
        onCentroidChanged: {
            if (active && token) {
                const point = root.mapToItem(root.dragLayer, centroid.position.x, centroid.position.y);
                root.dragLayer.movePointer(token, point);
            }
        }
        onCanceled: root.cancelGesture()
    }
}
