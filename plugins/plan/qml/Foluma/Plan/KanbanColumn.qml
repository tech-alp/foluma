pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import Qt.labs.StyleKit as SK
import QtQuick.Layouts
import QtQml.Models

Item {
    id: root
    required property string title
    required property string status
    required property AbstractItemModel tasks
    required property KanbanDragLayer dragLayer

    signal addRequested(string status)
    readonly property alias taskList: list
    property bool fitContents: false
    implicitHeight: columnLayout.implicitHeight + 2 * inset
    property bool showBorder: false
    property bool showProgress: false
    readonly property int completedCount: status === "done" ? list.count : 0
    required property color outline
    required property real inset
    Rectangle {
        anchors.fill: parent
        radius: 12
        color: "transparent"
        border.width: root.showBorder ? 1 : 0
        border.color: root.outline
    }

    signal taskSelected(string id)
    signal statusRequested(string id, string status)
    signal deleteRequested(string id)

    KanbanDropTarget {
        anchors.fill: parent
        dragLayer: root.dragLayer
        status: root.status
    }

    ColumnLayout {
        id: columnLayout
        anchors.fill: parent
        anchors.margins: root.inset
        spacing: 8

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4
            SK.Label {
                objectName: "kanbanColumnTitle-" + root.status
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: root.title
                color: root.dragLayer.foreground
                font.weight: Font.Bold
                elide: Text.ElideRight
            }
            SK.Label {
                objectName: "kanbanColumnCount-" + root.status
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("%n görev", "", list.count)
                color: palette.placeholderText
            }
        }
        RowLayout {
            visible: root.showProgress
            Layout.fillWidth: true
            spacing: 8
            SK.Label {
                text: qsTr("%1 / %2").arg(root.completedCount).arg(list.count)
                color: root.dragLayer.foreground
            }
            SK.ProgressBar {
                objectName: "kanbanProgress-" + root.status
                Layout.fillWidth: true
                from: 0
                to: Math.max(1, list.count)
                value: root.completedCount
                Accessible.name: qsTr("%1 sütununun ilerlemesi").arg(root.title)
            }
        }
        KanbanTaskList {
            id: list
            Layout.fillWidth: true
            // Fills the column only as far as its cards, so "Add task" sits right below them.
            Layout.fillHeight: true
            Layout.preferredHeight: root.fitContents ? contentHeight : -1
            Layout.maximumHeight: contentHeight
            interactive: !root.fitContents
            edgeScrollEnabled: !root.fitContents
            // Takes nearly all spare height; the spacer below keeps the rest so the header stays on top.
            Layout.verticalStretchFactor: 1000
            spacing: 8
            columnStatus: root.status
            dragLayer: root.dragLayer
            model: root.tasks

            delegate: Item {
                id: slot
                required property int index
                required property string taskId
                required property string title
                required property string status
                required property string note
                required property string description
                required property bool reviewed
                readonly property real insertionGap: list.gapBefore(index)
                width: list.width
                height: (isSource ? 0 : card.implicitHeight) + insertionGap
                readonly property bool isSource: root.dragLayer.dragging && taskId === root.dragLayer.controller.taskId

                function focusTask(): void {
                    card.focusTask();
                }

                KanbanCard {
                    id: card
                    width: slot.width
                    y: slot.insertionGap
                    Behavior on y {
                        NumberAnimation {
                            duration: list.motionDuration
                            easing.type: Easing.OutCubic
                        }
                    }
                    taskId: slot.taskId
                    title: slot.title
                    description: slot.description
                    status: slot.status
                    dragLayer: root.dragLayer
                    onSelected: root.taskSelected(taskId)
                    onStatusRequested: value => root.statusRequested(taskId, value)
                    onDeleteRequested: root.deleteRequested(taskId)
                }
            }
        }
        SK.Button {
            Layout.alignment: Qt.AlignHCenter
            flat: true
            SK.StyleVariation.variations: ["buttonSmall", "ghost"]
            enabled: root.dragLayer.editable && !root.dragLayer.dragging
            objectName: "kanbanAdd-" + root.status
            text: qsTr("＋ Görev ekle")
            onClicked: root.addRequested(root.status)
        }
        Item {
            Layout.fillHeight: true
            Layout.verticalStretchFactor: 1
        }
    }
}
