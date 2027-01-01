pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import Qt.labs.StyleKit as SK
import QtQuick.Layouts
import Foluma.Plan
import Foluma.Editor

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
    // Corner of a card, column or menu, and of the controls on it.
    property int radius: 12
    property int radiusSmall: 8
    property color columnSurface: palette.window
    property color outline: palette.mid
    // A board outside a document takes the look of its buttons from its own palette.
    property ViewTheme theme: ViewTheme {
        fontFamily: root.font.family
        radiusSmall: root.radiusSmall
        surfaceCanvas: root.palette.base
        surfaceContainer: root.columnSurface
        surfaceRaised: root.palette.alternateBase
        outlineSubtle: Qt.alpha(root.foreground, 0.16)
        contentPrimary: root.foreground
        contentBody: root.palette.text
        contentSecondary: root.palette.placeholderText
        actionPrimary: root.accent
        actionForeground: root.palette.highlightedText
        statusSuccess: root.accent
        // Without a host-supplied ViewTheme, use the palette's readable ink
        // on its own surfaces. Tint with the host accent, not light-theme defaults.
        statusSuccessContainer: Qt.tint(root.palette.base, Qt.alpha(root.accent, 0.14))
        statusSuccessContent: root.foreground
        statusActiveContainer: root.palette.alternateBase
        statusActiveContent: root.foreground
    }
    property bool fitContents: false
    // Too narrow for three columns of 200 px: the columns follow each other as groups.
    readonly property bool stacked: fitContents && width > 0 && width < 600 + 8 * actionSpacing
    implicitHeight: fitContents ? boardLayout.implicitHeight : 0
    property bool showColumnBorder: false
    property bool showProgress: false
    property bool visualExport: false
    property bool readOnly: false
    readonly property bool editable: sourceModel.editable && !readOnly && !visualExport
    onEditableChanged: if (!editable && addTaskDialog.opened)
        addTaskDialog.close()
    property var commentTask: null
    property var commentCounts: ({})
    signal selectTask(string id)
    signal columnBorderChangedByUser(bool value)
    signal progressChangedByUser(bool value)

    function openTaskDialog(status: string): void {
        if (!editable)
            return;
        addTaskDialog.targetStatus = status;
        addTaskDialog.saveFailed = false;
        taskTitle.clear();
        addTaskDialog.open();
        taskTitle.forceActiveFocus();
    }

    SK.Dialog {
        id: addTaskDialog
        property string targetStatus: "todo"
        property bool saveFailed: false

        function save(): void {
            if (!root.editable || !taskTitle.text.trim().length)
                return;
            if (root.sourceModel.addTask(taskTitle.text, targetStatus, root.sourceModel.revision)) {
                close();
            } else {
                saveFailed = true;
                taskTitle.forceActiveFocus();
            }
        }
        anchors.centerIn: Overlay.overlay
        width: Math.min(360, Overlay.overlay ? Overlay.overlay.width - 32 : 360)
        modal: true
        title: qsTr("Add task")
        onOpened: taskTitle.forceActiveFocus()
        footer: SK.DialogButtonBox {
            SK.Button {
                text: qsTr("Cancel")
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
                onClicked: addTaskDialog.reject()
            }
            SK.Button {
                objectName: "kanbanConfirmNewTask"
                text: qsTr("Add")
                enabled: root.editable && taskTitle.text.trim().length > 0
                DialogButtonBox.buttonRole: DialogButtonBox.ActionRole
                onClicked: addTaskDialog.save()
            }
        }
        contentItem: ColumnLayout {
            SK.TextField {
                id: taskTitle
                Layout.fillWidth: true
                objectName: "kanbanNewTaskTitle"
                placeholderText: qsTr("Task title")
                Accessible.name: qsTr("Task title")
                maximumLength: 160
                onTextChanged: addTaskDialog.saveFailed = false
                onAccepted: addTaskDialog.save()
            }
            SK.Label {
                Layout.fillWidth: true
                visible: addTaskDialog.saveFailed
                text: qsTr("The task was not added. Check the title and try again.")
                wrapMode: Text.Wrap
                color: palette.text
            }
        }
    }
    ColumnLayout {
        id: boardLayout
        anchors.fill: parent
        spacing: 8
        KanbanToolbar {
            visualExport: root.visualExport
            theme: root.theme
            Layout.fillWidth: true
            headingFont: root.headingFont
            foreground: root.foreground
            actionSpacing: root.actionSpacing
            editable: root.editable && !boardDrag.dragging
            readOnly: root.readOnly
            canEdit: root.sourceModel.editable
            onReadOnlyRequested: value => root.readOnly = value
            stacked: root.stacked
            showColumnBorder: root.showColumnBorder
            showProgress: root.showProgress
            onAddRequested: status => Qt.callLater(root.openTaskDialog, status)
            onColumnBorderRequested: value => root.columnBorderChangedByUser(value)
            onProgressRequested: value => root.progressChangedByUser(value)
        }
        GridLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            // The text of a group stands in line with the text of the page.
            Layout.leftMargin: root.stacked ? -12 : 0
            Layout.rightMargin: Layout.leftMargin
            columns: root.stacked ? 1 : 3
            columnSpacing: root.actionSpacing * 4
            rowSpacing: 6
            Repeater {
                model: 3
                KanbanColumn {
                    required property int index
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    fitContents: root.fitContents
                    stacked: root.stacked
                    title: [qsTr("To do"), qsTr("In progress"), qsTr("Done")][index]
                    showBorder: root.showColumnBorder
                    showProgress: root.showProgress
                    outline: root.outline
                    inset: root.actionSpacing * 2
                    status: ["todo", "doing", "done"][index]
                    tasks: [root.sourceModel.todo, root.sourceModel.doing, root.sourceModel.done][index]
                    dragLayer: boardDrag
                    theme: root.theme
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
            text: !root.sourceModel.editable ? qsTr("This document is read-only.") : root.readOnly ? qsTr("This board is read-only.") : boardDrag.dragging ? qsTr("Drop on a column, or press Esc to cancel") : boardDrag.message || ""
            visible: !root.visualExport && text.length > 0
            textFormat: Text.PlainText
        }
    }
    KanbanDragLayer {
        id: boardDrag
        visualExport: root.visualExport
        commentTask: root.commentTask
        commentCounts: root.commentCounts
        theme: root.theme
        anchors.fill: parent
        sourceModel: root.sourceModel
        editable: root.editable
        foreground: root.foreground
        accentColor: root.accent
        fontFamily: root.font.family
        radius: root.radius
        radiusSmall: root.radiusSmall
        stacked: root.stacked
    }
}
