pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import Qt.labs.StyleKit as SK
import QtQuick.Layouts
import QtQuick.Shapes
import Foluma.Text as Rich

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
    readonly property bool editable: !replica && dragLayer.editable
    readonly property bool keyboard: !editingTitle && (dragHandle.visualFocus || statusCombo.visualFocus || statusCombo.popup.visible)

    property bool editingTitle: false
    property var titleRevision
    property string bodyPrefix: ""
    property string bodySuffix: ""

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
        const body = description.replace(/\r\n/g, "\n");
        bodyPrefix = body.match(/^(?:[ \t]*\n)*/)[0];
        const editableBody = body.slice(bodyPrefix.length);
        bodySuffix = editableBody.match(/(?:\n[ \t]*)*$/)[0];
        const content = editableBody.slice(0, editableBody.length - bodySuffix.length);
        titleEditor.text = content.length ? title + "\n" + content : title;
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
            id: titleButton
            hideTitle: root.editingTitle
            focusPolicy: Qt.TabFocus
            objectName: root.replica ? "dragGhostTitle" : "kanban-title-" + root.taskId
            dragReplica: root.replica
            Layout.fillWidth: true
            Layout.leftMargin: 4
            text: root.title
            detailHtml: cardMarkdown.source.length ? cardMarkdown.html : ""
            background: null
            leftPadding: 0
            rightPadding: 0
            topPadding: 4
            bottomPadding: 4
            Layout.preferredHeight: Math.max(30, contentItem.implicitHeight + topPadding + bottomPadding, root.editingTitle ? editorArea.height + topPadding + bottomPadding : 0)
            opacity: root.done ? 0.55 : 1
            palette.text: root.palette.text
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
                height: previewHeight + (root.editingTitle ? Math.max(0, titleEditor.contentHeight - initialContentHeight) : 0)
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
                    Accessible.name: qsTr("Görev başlığı ve Markdown açıklaması")
                    Accessible.description: qsTr("Shift+Enter: yeni satır. Enter: kaydet. Escape: iptal et.")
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
                            const lineBreak = text.indexOf("\n");
                            const title = (lineBreak < 0 ? text : text.slice(0, lineBreak)).trim();
                            if (!root.editable || !title.length)
                                return;
                            const content = lineBreak < 0 ? "" : text.slice(lineBreak + 1);
                            const originalBody = root.description.replace(/\r\n/g, "\n");
                            const body = content.length ? root.bodyPrefix + content + root.bodySuffix : originalBody.trim().length ? "" : originalBody;
                            if (root.dragLayer.sourceModel.editKanbanTask(root.taskId, title, body, root.titleRevision))
                                root.finishTitleEdit();
                        }
                    }
                }
            }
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
        }
        SK.ComboBox {
            id: statusCombo
            focusPolicy: Qt.TabFocus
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
