import QtQuick
import QtQuick.Templates as T

T.Control {
    id: root
    required property KanbanDragLayer dragLayer
    required property string taskId
    required property string title
    property Item sourceItem
    property Item statusControl
    property color foreground: textPalette.text
    property color hoverColor: textPalette.button
    implicitWidth: 36
    implicitHeight: 36
    background: Rectangle {
        radius: root.dragLayer.radiusSmall
        color: root.visualFocus ? root.hoverColor : "transparent"
        border.width: root.visualFocus ? 2 : 0
        border.color: root.dragLayer.accentColor
    }
    enabled: dragLayer.sourceModel && dragLayer.sourceModel.editable && !dragLayer.controller.pending
    focusPolicy: Qt.TabFocus
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Move: %1").arg(title)
    Accessible.description: qsTr("Drag to another column. Space or Enter goes to the task status.")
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
    Text {
        id: grip
        anchors.centerIn: parent
        text: "⋮⋮"
        color: root.foreground
        font.pixelSize: 20
    }
}
