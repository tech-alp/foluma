pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import Qt.labs.StyleKit as SK
import QtQuick.Layouts
import QtQuick.Shapes

// A compact card: done checkbox, title and a delete button that appears on hover.
// The drag handle and status box stay in the tab order for keyboard users and
// only take space while one of them has focus.
SK.Frame {
    id: root
    required property string taskId
    required property string title
    required property string status
    required property KanbanDragLayer dragLayer
    property bool replica: false
    readonly property var statusValues: ["todo", "doing", "done"]
    readonly property bool beingDragged: dragLayer.dragging && dragLayer.controller.taskId === taskId
    readonly property bool done: status === "done"
    readonly property bool editable: !replica && dragLayer.editable
    property bool restoringDropFocus: false
    readonly property bool keyboard: (dragHandle.activeFocus && !restoringDropFocus) || statusCombo.activeFocus || statusCombo.popup.visible

    signal selected
    signal statusRequested(string value)
    signal deleteRequested

    horizontalPadding: 8
    verticalPadding: 4
    background: Rectangle {
        radius: 8
        color: root.palette.base
        border.width: 1
        border.color: hoverState.hovered && !root.replica ? root.dragLayer.accentColor : Qt.rgba(root.palette.text.r, root.palette.text.g, root.palette.text.b, root.done ? 0.12 : 0.28)
    }
    objectName: "kanban-card-" + taskId
    opacity: beingDragged && !replica ? 0 : 1

    function focusTask(): void {
        restoringDropFocus = true;
        dragHandle.forceActiveFocus(Qt.OtherFocusReason);
    }

    HoverHandler {
        id: hoverState
        cursorShape: cardDrag.active ? Qt.ClosedHandCursor : Qt.PointingHandCursor
        enabled: !root.replica
    }
    KanbanCardDrag {
        id: cardDrag
        enabled: root.editable && dragHandle.enabled
        card: root
        focusItem: dragHandle
        dragLayer: root.dragLayer
        taskId: root.taskId
    }

    contentItem: RowLayout {
        spacing: 0
        SK.CheckBox {
            objectName: "kanban-done-" + root.taskId
            Layout.minimumWidth: 24
            Layout.preferredHeight: 30
            enabled: root.editable
            checked: root.done
            Accessible.name: qsTr("Tamamlandı: %1").arg(root.title)
            onClicked: root.statusRequested(checked ? "done" : "todo")
        }
        TaskButton {
            objectName: root.replica ? "dragGhostTitle" : "kanban-title-" + root.taskId
            dragReplica: root.replica
            Layout.fillWidth: true
            Layout.leftMargin: 4
            text: root.title
            background: null
            leftPadding: 0
            rightPadding: 0
            topPadding: 4
            bottomPadding: 4
            Layout.preferredHeight: Math.max(30, contentItem.implicitHeight + topPadding + bottomPadding)
            opacity: root.done ? 0.55 : 1
            palette.text: root.palette.text
            onClicked: root.selected()
            Accessible.name: root.title
        }
        SK.Button {
            objectName: "kanban-delete-" + root.taskId
            flat: true
            // Keeps its place so the title does not reflow on hover.
            visible: root.editable
            enabled: hoverState.hovered
            opacity: enabled ? 1 : 0
            Layout.preferredWidth: 24
            Layout.preferredHeight: 30
            display: AbstractButton.IconOnly
            // Material Symbols "delete", drawn here so the plugin needs no icon font.
            padding: 0
            contentItem: Item {
                Shape {
                    anchors.centerIn: parent
                    width: 18
                    height: 18
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeWidth: -1
                        fillColor: root.palette.text
                        scale: Qt.size(0.75, 0.75)
                        PathSvg {
                            path: "M6 19c0 1.1.9 2 2 2h8c1.1 0 2-.9 2-2V7H6v12zM19 4h-3.5l-1-1h-5l-1 1H5v2h14V4z"
                        }
                    }
                }
            }
            text: qsTr("Görevi sil")
            Accessible.name: qsTr("Sil: %1").arg(root.title)
            ToolTip.text: text
            ToolTip.visible: hovered
            onClicked: root.deleteRequested()
        }
        KanbanDragHandle {
            id: dragHandle
            objectName: "drag-handle-" + root.taskId
            enabled: root.editable
            Layout.preferredWidth: root.keyboard ? 30 : 0
            Layout.preferredHeight: 30
            opacity: root.keyboard ? 1 : 0
            dragLayer: root.dragLayer
            taskId: root.taskId
            title: root.title
            foreground: root.palette.text
            hoverColor: root.palette.button
            statusControl: statusCombo
            onActiveFocusChanged: if (!activeFocus)
                root.restoringDropFocus = false
        }
        SK.ComboBox {
            id: statusCombo
            objectName: "kanban-status-" + root.taskId
            Layout.preferredWidth: root.keyboard ? 34 : 0
            Layout.preferredHeight: 27
            opacity: root.keyboard ? 1 : 0
            background: Rectangle {
                radius: 5
                color: statusCombo.hovered ? root.palette.button : "transparent"
                border.width: statusCombo.activeFocus ? 1 : 0
                border.color: root.palette.highlight
            }
            enabled: root.editable
            model: root.statusValues.map(value => root.dragLayer.statusLabel(value))
            currentIndex: root.statusValues.indexOf(root.status)
            displayText: "⋯"
            popup.width: Math.max(width, 150)
            onActivated: index => root.statusRequested(root.statusValues[index])
            Accessible.name: qsTr("Görev durumu: %1").arg(root.title)
        }
    }
}
