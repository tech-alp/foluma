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
    property font headingFont: Qt.font({
        family: font.family,
        pixelSize: 18,
        weight: Font.DemiBold
    })
    property real actionSpacing: 4
    property color columnSurface: palette.window
    property color outline: palette.mid
    property bool showColumnBorder: false
    property bool showProgress: false
    property bool readOnly: false
    readonly property bool editable: sourceModel.editable && !readOnly
    onEditableChanged: if (!editable && addTaskDialog.opened)
        addTaskDialog.close()
    signal selectTask(string id)
    signal columnBorderChangedByUser(bool value)
    signal progressChangedByUser(bool value)

    function openTaskDialog(status: string): void {
        if (!editable)
            return;
        addTaskDialog.targetStatus = status;
        taskTitle.clear();
        addTaskDialog.open();
        taskTitle.forceActiveFocus();
    }

    SK.Dialog {
        id: addTaskDialog
        property string targetStatus: "todo"
        anchors.centerIn: Overlay.overlay
        width: Math.min(360, Overlay.overlay ? Overlay.overlay.width - 32 : 360)
        modal: true
        title: qsTr("Görev ekle")
        standardButtons: Dialog.Ok | Dialog.Cancel
        onOpened: {
            standardButton(Dialog.Ok).text = qsTr("Ekle");
            standardButton(Dialog.Cancel).text = qsTr("Vazgeç");
            standardButton(Dialog.Ok).enabled = false;
            taskTitle.forceActiveFocus();
        }
        onAccepted: if (root.editable)
            root.sourceModel.addTask(taskTitle.text, targetStatus, root.sourceModel.revision)
        SK.TextField {
            id: taskTitle
            width: addTaskDialog.availableWidth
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
            headingFont: root.headingFont
            foreground: root.foreground
            menuSurface: root.columnSurface
            menuOutline: root.outline
            selectedSurface: root.palette.highlight
            selectedForeground: root.palette.highlightedText
            actionSpacing: root.actionSpacing
            editable: root.editable && !boardDrag.dragging
            readOnly: root.readOnly
            canEdit: root.sourceModel.editable
            onReadOnlyRequested: value => root.readOnly = value
            showColumnBorder: root.showColumnBorder
            showProgress: root.showProgress
            onAddRequested: status => Qt.callLater(root.openTaskDialog, status)
            onColumnBorderRequested: value => root.columnBorderChangedByUser(value)
            onProgressRequested: value => root.progressChangedByUser(value)
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: root.actionSpacing * 4
            Repeater {
                model: [qsTr("Açık"), qsTr("Yapılıyor"), qsTr("Tamamlandı")]
                KanbanColumn {
                    required property int index
                    required property string modelData
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    title: modelData
                    showBorder: root.showColumnBorder
                    showProgress: root.showProgress
                    outline: root.outline
                    inset: root.actionSpacing * 3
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
            text: !root.sourceModel.editable ? qsTr("Bu belge salt okunur.") : root.readOnly ? qsTr("Bu pano salt okunur.") : boardDrag.dragging ? qsTr("Sütuna bırakın · Esc ile iptal") : boardDrag.message || ""
            visible: text.length > 0
            textFormat: Text.PlainText
        }
    }
    KanbanDragLayer {
        id: boardDrag
        anchors.fill: parent
        sourceModel: root.sourceModel
        editable: root.editable
        foreground: root.foreground
        accentColor: root.accent
        ghostColor: root.palette.base
        cardPalette: root.palette
    }
}
