pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import Qt.labs.StyleKit as SK
import QtQuick.Layouts
import Foluma.Text as Rich
import Foluma.Plan
import Foluma.Editor

// A compact card: done checkbox, title and a delete button that appears on hover.
// The drag handle and status box stay in the tab order for keyboard users and
// only take space while one of them has focus.
SK.Frame {
    id: root
    required property string taskId
    required property string title
    property string description: ""
    required property string status
    required property KanbanDragLayer dragLayer
    property bool replica: false
    readonly property var statusValues: ["todo", "doing", "done"]
    readonly property bool beingDragged: dragLayer.dragging && dragLayer.controller.taskId === taskId
    readonly property bool done: status === "done"
    readonly property bool doing: status === "doing"
    readonly property bool editable: !replica && dragLayer.editable
    readonly property bool keyboard: !editingTitle && (dragHandle.visualFocus || statusCombo.visualFocus || statusCombo.popup.visible)

    property bool editingTitle: false
    property var titleRevision

    onEditableChanged: if (!editable) {
        singleClick.stop();
        editingTitle = false;
    }
    onBeingDraggedChanged: if (beingDragged)
        singleClick.stop()

    Timer {
        id: singleClick
        interval: Qt.application.styleHints.mouseDoubleClickInterval
        onTriggered: if (!root.dragLayer.dragging && !root.editingTitle)
            root.selected()
    }

    function startTitleEdit(): void {
        singleClick.stop();
        if (!editable || dragLayer.dragging)
            return;
        titleRevision = dragLayer.sourceModel.revision;
        titleEditor.text = dragLayer.sourceModel.taskText(taskId);
        editorArea.initialContentHeight = titleEditor.contentHeight;
        editorArea.contentY = 0;
        editingTitle = true;
        titleEditor.forceActiveFocus();
        titleEditor.select(0, title.length);
    }

    function finishTitleEdit(): void {
        editingTitle = false;
        titleButton.forceActiveFocus(Qt.OtherFocusReason);
    }

    signal selected
    signal statusRequested(string value)
    signal deleteRequested

    font.family: dragLayer.fontFamily
    horizontalPadding: 8
    verticalPadding: dragLayer.stacked ? 6 : 8
    background: Rectangle {
        readonly property bool framed: !root.dragLayer.stacked || root.replica
        radius: root.dragLayer.radius
        color: framed ? root.dragLayer.theme.surfaceCanvas : Qt.alpha(root.dragLayer.foreground, hoverState.hovered ? 0.05 : 0)
        border.width: framed ? 1 : 0
        border.color: hoverState.hovered && !root.replica ? root.dragLayer.accentColor : root.dragLayer.theme.outlineSubtle
    }
    objectName: "kanban-card-" + taskId
    opacity: beingDragged && !replica ? 0 : 1

    function focusTask(): void {
        dragHandle.forceActiveFocus(Qt.OtherFocusReason);
    }

    HoverHandler {
        id: hoverState
        cursorShape: cardDrag.active ? Qt.ClosedHandCursor : Qt.PointingHandCursor
        enabled: !root.replica && !root.editingTitle
    }
    KanbanCardDrag {
        id: cardDrag
        enabled: root.editable && dragHandle.enabled && !root.editingTitle
        card: root
        focusItem: dragHandle
        dragLayer: root.dragLayer
        taskId: root.taskId
    }

    Rich.MarkdownRenderer {
        id: cardMarkdown
        source: root.description.trim().length ? root.description : ""
        compact: true
        preserveLineSpacing: true
        codeBackground: root.palette.alternateBase
        linkColor: root.palette.highlight
    }

    contentItem: RowLayout {
        spacing: 0
        ViewIconButton {
            id: statusToggle
            theme: root.dragLayer.theme
            objectName: "kanban-done-" + root.taskId
            Layout.alignment: Qt.AlignTop
            Layout.preferredWidth: 22
            Layout.preferredHeight: 22
            symbol: root.done ? "check-circle-fill" : root.doing ? "circle-half-fill" : "circle"
            ink: root.done ? theme.statusSuccessContent : root.doing ? theme.statusActiveContent : theme.contentSecondary
            background: Rectangle {
                readonly property color stateSurface: root.done ? statusToggle.theme.statusSuccessContainer : root.doing ? statusToggle.theme.statusActiveContainer : statusToggle.theme.surfaceCanvas
                radius: statusToggle.theme.radiusExtraSmall
                color: statusToggle.hovered || statusToggle.down ? Qt.tint(stateSurface, Qt.alpha(statusToggle.ink, 0.1)) : root.done || root.doing ? stateSurface : "transparent"
                border.width: statusToggle.visualFocus ? 2 : 0
                border.color: root.dragLayer.accentColor
            }
            // The drag replica looks like the card it stands for, so it is not dimmed.
            enabled: root.editable || root.replica
            opacity: 1
            hoverEnabled: !root.replica
            Accessible.role: Accessible.CheckBox
            Accessible.checkable: true
            Accessible.checked: root.done
            Accessible.name: qsTr("Done: %1").arg(root.title)
            Accessible.description: root.dragLayer.statusLabel(root.status)
            onClicked: root.statusRequested(root.done ? "todo" : "done")
        }
        TaskButton {
            id: titleButton
            hideTitle: root.editingTitle
            focusPolicy: Qt.TabFocus
            objectName: root.replica ? "dragGhostTitle" : "kanban-title-" + root.taskId
            dragReplica: root.replica
            Layout.fillWidth: true
            Layout.leftMargin: 8
            font: Qt.font({
                family: root.font.family,
                pixelSize: 14,
                weight: 550,
                variableAxes: {
                    wght: 550
                }
            })
            detailFont: Qt.font({
                family: root.font.family,
                pixelSize: 13,
                weight: 450,
                variableAxes: {
                    wght: 450
                }
            })
            detailColor: root.dragLayer.theme.contentBody
            text: root.title
            detailHtml: cardMarkdown.source.length ? cardMarkdown.html : ""
            background: null
            leftPadding: 0
            rightPadding: 0
            topPadding: 2
            bottomPadding: 2
            Layout.preferredHeight: Math.max(22, contentItem.implicitHeight + topPadding + bottomPadding, root.editingTitle ? editorArea.height + topPadding + bottomPadding : 0)
            palette.text: root.dragLayer.foreground
            onClicked: {
                if (!root.editable)
                    root.selected();
                else
                    singleClick.restart();
            }
            onDoubleClicked: root.startTitleEdit()
            Keys.onPressed: event => {
                if (event.key === Qt.Key_F2 && root.editable) {
                    event.accepted = true;
                    root.startTitleEdit();
                }
            }
            Accessible.name: root.title
            Flickable {
                id: editorArea
                z: 1
                property real initialContentHeight: 0
                readonly property real previewHeight: titleButton.titleLabel.height + (titleButton.detailLabel.visible ? titleButton.detailLabel.height : 0)
                x: titleButton.leftPadding
                y: titleButton.topPadding
                width: titleButton.titleLabel.width
                // Holds all of the text at first, and then grows with what is typed.
                height: root.editingTitle ? Math.max(previewHeight, initialContentHeight) + Math.max(0, titleEditor.contentHeight - initialContentHeight) : previewHeight
                contentHeight: titleEditor.height
                contentWidth: width
                boundsBehavior: Flickable.StopAtBounds
                acceptedButtons: Qt.NoButton
                clip: true
                visible: root.editingTitle
                TextEdit {
                    id: titleEditor
                    width: editorArea.width
                    height: Math.max(editorArea.height, contentHeight)
                    onCursorRectangleChanged: {
                        if (!activeFocus)
                            return;
                        if (cursorRectangle.y < editorArea.contentY)
                            editorArea.contentY = cursorRectangle.y;
                        else if ((cursorRectangle.y + cursorRectangle.height) > editorArea.contentY + editorArea.height)
                            editorArea.contentY = (cursorRectangle.y + cursorRectangle.height) - editorArea.height;
                    }
                    objectName: "kanban-title-editor-" + root.taskId
                    visible: root.editingTitle
                    font: titleButton.titleLabel.font
                    color: root.palette.text
                    selectionColor: root.palette.highlight
                    selectedTextColor: root.palette.highlightedText
                    horizontalAlignment: titleButton.titleLabel.horizontalAlignment
                    verticalAlignment: TextEdit.AlignTop
                    wrapMode: titleButton.titleLabel.wrapMode
                    textFormat: TextEdit.PlainText
                    selectByMouse: true
                    Accessible.name: qsTr("Task title and Markdown description")
                    Accessible.description: qsTr("Shift+Enter: new line. Enter: save. Escape: cancel.")
                    onActiveFocusChanged: if (!activeFocus && root.editingTitle)
                        root.editingTitle = false
                    Keys.onEscapePressed: root.finishTitleEdit()
                    Keys.onPressed: event => {
                        if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && !inputMethodComposing) {
                            event.accepted = true;
                            if (event.modifiers & Qt.ShiftModifier) {
                                if (selectionStart !== selectionEnd)
                                    remove(selectionStart, selectionEnd);
                                insert(cursorPosition, "\n");
                                return;
                            }
                            if (root.editable && root.dragLayer.sourceModel.commitTaskText(root.taskId, text, root.titleRevision))
                                root.finishTitleEdit();
                        }
                    }
                }
            }
        }
        ViewCommentButton {
            id: comments
            theme: root.dragLayer.theme
            objectName: "kanban-comment-" + root.taskId
            count: root.dragLayer.commentCounts[root.taskId] || 0
            visible: !!root.dragLayer.commentTask
            enabled: visible && !root.replica
            opacity: count || hoverState.hovered || visualFocus ? 1 : 0
            Layout.alignment: Qt.AlignTop
            Layout.preferredWidth: implicitWidth
            Layout.preferredHeight: implicitHeight
            Accessible.name: qsTr("%1: %2").arg(root.title).arg(comments.hint)
            onClicked: root.dragLayer.commentTask?.(root.taskId, mapToItem(null, 0, height))
        }
        ViewIconButton {
            theme: root.dragLayer.theme
            objectName: "kanban-delete-" + root.taskId
            // Keeps its place so the title does not reflow on hover.
            visible: root.editable || root.replica
            enabled: hoverState.hovered
            opacity: enabled ? 1 : 0
            Layout.alignment: Qt.AlignTop
            Layout.preferredWidth: 22
            Layout.preferredHeight: 22
            symbol: "trash"
            iconSize: 16
            ink: root.palette.placeholderText
            Accessible.name: qsTr("Delete %1").arg(root.title)
            hint: qsTr("Delete task")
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
        }
        SK.ComboBox {
            id: statusCombo
            focusPolicy: Qt.TabFocus
            objectName: "kanban-status-" + root.taskId
            Layout.preferredWidth: root.keyboard ? 34 : 0
            Layout.preferredHeight: 27
            opacity: root.keyboard ? 1 : 0
            background: Rectangle {
                radius: root.dragLayer.radiusSmall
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
            Accessible.name: qsTr("Task status: %1").arg(root.title)
        }
    }
}
