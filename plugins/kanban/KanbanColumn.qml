pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import Qt.labs.StyleKit as SK
import QtQuick.Layouts
import QtQml.Models
import Foluma.Editor

Control {
    id: root
    required property string title
    required property string status
    required property AbstractItemModel tasks
    required property KanbanDragLayer dragLayer
    required property ViewTheme theme

    onTaskListChanged: if (taskList)
        dragLayer.columns[status] = taskList
    Component.onDestruction: delete dragLayer.columns[status]

    signal addRequested(string status)
    readonly property Item taskList: list.item
    property bool fitContents: false
    implicitHeight: columnLayout.implicitHeight + 2 * columnLayout.anchors.margins
    property bool stacked: false
    property bool showBorder: false
    property bool showProgress: false
    readonly property int taskCount: taskList ? taskList.count : 0
    readonly property int completedCount: status === "done" ? taskCount : 0
    readonly property string taskCountText: taskCount === 1 ? qsTr("1 task") : qsTr("%1 tasks").arg(taskCount)
    required property color outline
    required property real inset
    Rectangle {
        anchors.fill: parent
        visible: !root.stacked
        radius: root.dragLayer.radius
        color: root.theme.surfaceContainer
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
        anchors.margins: root.stacked ? 0 : root.inset
        spacing: root.stacked ? 3 : 8

        Rectangle {
            objectName: root.stacked ? "kanbanGroup-" + root.status : "kanbanHeader-" + root.status
            Layout.fillWidth: true
            implicitHeight: 32
            radius: root.theme.radiusSmall
            color: root.stacked ? root.theme.surfaceContainer : "transparent"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 4
                spacing: 8
                ViewIcon {
                    objectName: "kanbanColumnStatus-" + root.status
                    theme: root.theme
                    symbol: root.status === "done" ? "check-circle-fill" : root.status === "doing" ? "circle-half-fill" : "circle"
                    size: 16
                    color: root.theme.contentPrimary
                }
                SK.Label {
                    objectName: "kanbanColumnTitle-" + root.status
                    text: root.title
                    color: root.theme.contentPrimary
                    font.family: root.theme.fontFamily
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    Layout.minimumWidth: 0
                    Accessible.role: Accessible.Heading
                    Accessible.name: root.title + ", " + root.taskCountText
                }
                Rectangle {
                    implicitWidth: Math.max(20, countLabel.implicitWidth + 8)
                    implicitHeight: 20
                    color: root.theme.surfaceCanvas
                    radius: root.theme.radiusExtraSmall
                    border.width: 1
                    border.color: root.theme.outlineSubtle
                    Accessible.ignored: true
                    SK.Label {
                        id: countLabel
                        objectName: "kanbanColumnCount-" + root.status
                        anchors.centerIn: parent
                        text: root.taskCount.toLocaleString(Qt.locale(), "f", 0)
                        color: root.theme.contentSecondary
                        font.family: root.theme.fontFamily
                        font.pixelSize: 12
                        Accessible.ignored: true
                    }
                }
                Item {
                    Layout.fillWidth: true
                }
                ViewIconButton {
                    theme: root.theme
                    objectName: root.stacked ? "kanbanAdd-" + root.status : ""
                    visible: !root.dragLayer.visualExport && root.stacked
                    size: 24
                    symbol: "plus"
                    iconSize: 14
                    enabled: root.dragLayer.editable && !root.dragLayer.dragging
                    Accessible.name: qsTr("Add a task to %1").arg(root.title)
                    onClicked: root.addRequested(root.status)
                }
            }
        }
        RowLayout {
            visible: root.showProgress
            Layout.fillWidth: true
            spacing: 8
            SK.Label {
                text: qsTr("%1 / %2").arg(root.completedCount).arg(root.taskCount)
                color: root.dragLayer.foreground
                font.family: root.font.family
            }
            SK.ProgressBar {
                objectName: "kanbanProgress-" + root.status
                Layout.fillWidth: true
                from: 0
                to: Math.max(1, root.taskCount)
                value: root.completedCount
                Accessible.name: qsTr("Progress of %1").arg(root.title)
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
        ViewButton {
            visible: !root.dragLayer.visualExport && !root.stacked
            Layout.alignment: Qt.AlignHCenter
            theme: root.theme
            role: ViewButton.Quiet
            enabled: root.dragLayer.editable && !root.dragLayer.dragging
            objectName: root.stacked ? "" : "kanbanAdd-" + root.status
            text: qsTr("＋ Add task")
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
            spacing: root.stacked ? 0 : 8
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
