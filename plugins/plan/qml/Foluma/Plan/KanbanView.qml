pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import Qt.labs.StyleKit as SK
import QtQuick.Layouts

Control {
    id: root
    required property PlanListModel sourceModel
    property color foreground: palette.text
    property color accent: palette.highlight
    property bool showColumnBorder: false
    property bool showProgress: false
    signal selectTask(string id)
    signal columnBorderChangedByUser(bool value)
    signal progressChangedByUser(bool value)

    function openTaskDialog(status: string): void {
        addTaskDialog.targetStatus = status;
        taskTitle.clear();
        addTaskDialog.open();
        taskTitle.forceActiveFocus();
    }

    SK.Dialog {
        id: addTaskDialog
        property string targetStatus: "todo"
        anchors.centerIn: Overlay.overlay
        modal: true
        title: qsTr("Görev ekle")
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: standardButton(Dialog.Ok).enabled = false
        onAccepted: root.sourceModel.addTask(taskTitle.text, targetStatus, root.sourceModel.revision)
        SK.TextField {
            id: taskTitle
            objectName: "kanbanNewTaskTitle"
            placeholderText: qsTr("Görev başlığı")
            Accessible.name: qsTr("Görev başlığı")
            maximumLength: 160
            onTextChanged: {
                if (addTaskDialog.opened)
                    addTaskDialog.standardButton(Dialog.Ok).enabled = text.trim().length > 0;
            }
            onAccepted: if (text.trim().length > 0)
                addTaskDialog.accept()
        }
    }
    ColumnLayout {
        anchors.fill: parent
        spacing: 8
        KanbanToolbar {
            Layout.fillWidth: true
            editable: root.sourceModel.editable && !boardDrag.dragging
            showColumnBorder: root.showColumnBorder
            showProgress: root.showProgress
            onAddRequested: root.openTaskDialog("todo")
            onColumnBorderRequested: value => root.columnBorderChangedByUser(value)
            onProgressRequested: value => root.progressChangedByUser(value)
        }
        SK.ProgressBar {
            Layout.fillWidth: true
            visible: root.showProgress
            from: 0
            to: Math.max(1, root.sourceModel.taskCount)
            value: root.sourceModel.completedTaskCount
            Accessible.name: qsTr("Pano ilerlemesi")
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12
            Repeater {
                model: [qsTr("Açık"), qsTr("Yapılıyor"), qsTr("Tamamlandı")]
                KanbanColumn {
                    required property int index
                    required property string modelData
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    title: modelData
                    showBorder: root.showColumnBorder
                    status: ["todo", "doing", "done"][index]
                    tasks: [root.sourceModel.todo, root.sourceModel.doing, root.sourceModel.done][index]
                    dragLayer: boardDrag
                    Component.onCompleted: boardDrag.columns[status] = taskList
                    Component.onDestruction: delete boardDrag.columns[status]
                    onAddRequested: column => root.openTaskDialog(column)
                    onTaskSelected: id => root.selectTask(id)
                    onStatusRequested: (id, status) => boardDrag.changeStatus(id, status)
                    onDeleteRequested: id => root.sourceModel.removeTask(id, root.sourceModel.revision)
                }
            }
        }
        SK.Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: !root.sourceModel.editable ? qsTr("Bu belge salt okunur.") : boardDrag.dragging ? qsTr("Sütuna bırakın · Esc ile iptal") : boardDrag.message || ""
            visible: text.length > 0
            textFormat: Text.PlainText
        }
    }
    KanbanDragLayer {
        id: boardDrag
        anchors.fill: parent
        sourceModel: root.sourceModel
        foreground: root.foreground
        accentColor: root.accent
        ghostColor: root.palette.base
        cardPalette: root.palette
    }
}
