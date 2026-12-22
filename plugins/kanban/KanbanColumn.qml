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

    onTaskListChanged: if (taskList)
        dragLayer.columns[status] = taskList
    Component.onDestruction: delete dragLayer.columns[status]

    signal addRequested(string status)
    readonly property Item taskList: list.item
    property bool fitContents: false
    implicitHeight: columnLayout.implicitHeight + 2 * inset
    property bool showBorder: false
    property bool showProgress: false
    readonly property int taskCount: taskList ? taskList.count : 0
    readonly property int completedCount: status === "done" ? taskCount : 0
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
                text: qsTr("%n görev", "", root.taskCount)
                color: palette.placeholderText
            }
        }
        RowLayout {
            visible: root.showProgress
            Layout.fillWidth: true
            spacing: 8
            SK.Label {
                text: qsTr("%1 / %2").arg(root.completedCount).arg(root.taskCount)
                color: root.dragLayer.foreground
            }
            SK.ProgressBar {
                objectName: "kanbanProgress-" + root.status
                Layout.fillWidth: true
                from: 0
                to: Math.max(1, root.taskCount)
                value: root.completedCount
                Accessible.name: qsTr("%1 sütununun ilerlemesi").arg(root.title)
            }
        }
        Loader {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: !root.fitContents
            Layout.preferredHeight: root.taskList ? root.taskList.implicitHeight : 0
            Layout.maximumHeight: root.fitContents ? Layout.preferredHeight : root.taskList ? root.taskList.contentHeight : 0
            Layout.verticalStretchFactor: root.fitContents ? -1 : 1000
            sourceComponent: root.fitContents ? embeddedList : scrollingList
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

    Component {
        id: embeddedList
        KanbanEmbeddedTaskList {
            dragLayer: root.dragLayer
            dropArea: root
            columnStatus: root.status
            model: root.tasks
            delegate: taskSlot
        }
    }

    Component {
        id: scrollingList
        KanbanTaskList {
            dragLayer: root.dragLayer
            dropArea: root
            columnStatus: root.status
            spacing: 8
            model: root.tasks
            delegate: taskSlot
        }
    }

    Component {
        id: taskSlot
        Item {
            id: slot
            required property int index
            required property string taskId
            required property string title
            required property string status
            required property string description
            readonly property real insertionGap: root.taskList ? root.taskList.gapBefore(index) : 0
            readonly property bool isSource: root.dragLayer.dragging && taskId === root.dragLayer.controller.taskId
            width: list.width
            height: isSource ? 0 : card.implicitHeight + insertionGap

            function focusTask(): void {
                card.focusTask();
            }

            KanbanCard {
                id: card
                width: slot.width
                y: slot.insertionGap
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
}
