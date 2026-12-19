pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs
import Foluma.Text as Rich
import Foluma.Plan as Plan
import Qavsi.Material3.Theme
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import Qavsi.Icons.Material

Item {
    id: doc
    required property ViewerController controller
    required property Material3Theme theme
    required property string fileName
    required property bool conversationOpen
    property string editingTask
    property double editRevision
    property string editBuffer
    property int editPosition
    property int editSelectionEnd
    property Item currentEditor
    property string dragTask
    property point dragPoint
    property string dragTitle
    property int dragRow: -1
    property double dragRevision
    property string activeTask
    property Passage selection
    property Item plainPassage
    property var revealedAnchor: null
    property var activeBlock: ({})
    readonly property string revision: String(controller.model.revision)
    readonly property int pad: width >= 620 ? 43 : 25
    readonly property int bodySize: width >= 570 ? 18 : 16
    Rectangle {
        anchors.fill: parent
        color: doc.theme.surfaceContainer
        radius: doc.theme.radiusMedium
    }
    signal openRequested
    signal toggleConversation
    signal saveAsRequested
    signal reloadRequested
    signal noteRequested(var anchor)
    signal noteQueued

    function clearSelection(): void {
        if (selection)
            selection.deselect();
        selection = null;
        revealedAnchor = null;
        activeBlock = ({});
    }
    function navigate(taskId: string): void {
        clearSelection();
        activeTask = taskId;
        const row = controller.model.indexOfTask(taskId);
        if (row >= 0)
            page.positionViewAtIndex(row, ListView.Contain);
        else
            page.positionViewAtBeginning();
    }
    function revealQuote(anchor: var): void {
        clearSelection();
        if (!anchor.taskId && anchor.revision !== revision)
            return;
        if (anchor.taskId) {
            const row = controller.model.indexOfTask(anchor.taskId);
            if (row < 0)
                return;
            page.positionViewAtIndex(row, ListView.Contain);
        }
        Qt.callLater(() => showQuote(anchor));
    }
    function showQuote(anchor: var): void {
        const section = anchor.taskId ? page.itemAtIndex(controller.model.indexOfTask(anchor.taskId)) : null;
        const view = anchor.taskId ? (section && section.passage ? section.passage.textPassage : null) : plainPassage;
        if (!view || view.taskId !== anchor.taskId || anchor.start < 0 || anchor.end > view.length || anchor.start >= anchor.end || view.getText(anchor.start, anchor.end) !== anchor.quote)
            return;
        view.select(anchor.start, anchor.end);
        revealedAnchor = anchor;
        const mark = view.positionToRectangle(anchor.start);
        page.scrollTo(view.mapToItem(page.contentItem, mark.x, mark.y).y - 64);
    }
    function editTask(taskId: string, description: string, renderedPrefix: string, selected: string): void {
        clearSelection();
        editRevision = controller.model.revision;
        editBuffer = description;
        // Rich text has different indices from Markdown. Only reuse a prefix
        // if its exact position in the source is unambiguous.
        const snippet = renderedPrefix + selected;
        const prefix = snippet.replace(/\u2029/g, "\n").replace(/^\s+/, "");
        const first = prefix ? description.indexOf(prefix) : -1;
        const unique = first >= 0 && description.indexOf(prefix, first + 1) < 0;
        const start = description.length - description.replace(/^\s+/, "").length;
        const leading = snippet.length - snippet.replace(/^\s+/, "").length;
        editPosition = unique ? first + Math.max(0, renderedPrefix.length - leading) : start;
        editSelectionEnd = unique ? first + prefix.length : editPosition;
        editingTask = taskId;
    }
    function ensureEditor(): bool {
        if (currentEditor)
            return editingTask === activeTask;
        const row = controller.model.indexOfTask(activeTask);
        const section = page.itemAtIndex(row);
        if (!section)
            return false;
        const view = section.passage ? section.passage.textPassage : null;
        const position = view ? (view.selectedText.length ? view.selectionStart : view.cursorPosition) : 0;
        editTask(section.taskId, section.description, view ? view.getText(0, position) : "", view ? view.selectedText : "");
        return true;
    }
    function insertFromToolbar(markdown: string): void {
        if (ensureEditor())
            Qt.callLater(() => doc.insertBlock(markdown));
    }
    function wrapSelection(marker: string): void {
        if (!currentEditor) {
            if (ensureEditor())
                Qt.callLater(() => doc.applySelectionFormat(marker));
        } else {
            applySelectionFormat(marker);
        }
    }
    function applySelectionFormat(marker: string): void {
        if (!currentEditor || !currentEditor.selectedText.length)
            return;
        const a = currentEditor.selectionStart;
        const b = currentEditor.selectionEnd;
        const value = currentEditor.selectedText;
        currentEditor.remove(a, b);
        currentEditor.insert(a, marker + value + marker);
        currentEditor.select(a + marker.length, b + marker.length);
        currentEditor.forceActiveFocus();
    }
    function commitEdit(): void {
        if (editingTask && controller.model.setDescription(editingTask, editBuffer, editRevision))
            editingTask = "";
    }
    function insertBlock(markdown: string): void {
        if (!currentEditor)
            return;
        const cursor = currentEditor.cursorPosition;
        const at = editBuffer.indexOf("\n", cursor);
        const pos = at < 0 ? editBuffer.length : at + 1;
        const before = editBuffer.slice(0, pos);
        const gap = !before.length || before.endsWith("\n\n") ? "" : before.endsWith("\n") ? "\n" : "\n\n";
        currentEditor.insert(pos, gap + markdown + "\n\n");
        currentEditor.select(pos + gap.length, pos + gap.length + markdown.length);
        currentEditor.forceActiveFocus();
    }
    function moveDraggedTask(): void {
        if (!dragTask)
            return;
        const from = controller.model.indexOfTask(dragTask);
        const to = dragRow;
        const source = dragTask;
        dragTask = "";
        dragRow = -1;
        if (from >= 0 && to >= 0 && from !== to && controller.model.moveTask(source, controller.model.idAt(to), dragRevision))
            navigate(source);
    }
    function requestNote(): void {
        if (!selection)
            return;
        const start = selection.selectionStart;
        const end = selection.selectionEnd;
        const quote = selection.getText(start, end);
        if (quote.trim())
            noteRequested({
                taskId: selection.taskId,
                revision,
                start,
                end,
                quote
            });
    }
    function blockAt(passage: Passage, pos: int): var {
        if (pos < 0 || !passage.length)
            return ({});
        const all = passage.getText(0, passage.length).replace(/\u2029/g, "\n");
        const cursor = Math.min(pos, all.length - 1);
        const start = cursor ? all.lastIndexOf("\n", cursor - 1) + 1 : 0;
        const end = all.indexOf("\n", cursor);
        return {
            taskId: passage.taskId,
            revision,
            start,
            end: end < 0 ? all.length : end
        };
    }
    function annotate(passage: Passage, point: point): void {
        const pos = passage.positionAt(point.x, point.y);
        const all = passage.getText(0, passage.length).replace(/\u2029/g, "\n");
        if (pos < 0 || !all.length)
            return;
        const cursor = Math.min(pos, all.length - 1);
        const useSelection = passage.selectedText.trim() && pos >= passage.selectionStart && pos <= passage.selectionEnd;
        const from = useSelection ? passage.selectionStart : (cursor ? all.lastIndexOf("\n", cursor - 1) + 1 : 0);
        const next = all.indexOf("\n", cursor);
        const to = useSelection ? passage.selectionEnd : (next < 0 ? all.length : next);
        const quote = passage.getText(from, to);
        if (!quote.trim())
            return;
        passage.select(from, to);
        activeBlock = blockAt(passage, pos);
        const mark = passage.positionToRectangle(to);
        const endPoint = passage.mapToItem(doc, mark.x, mark.y + mark.height);
        annotation.showAt({
            taskId: passage.taskId,
            revision,
            start: from,
            end: to,
            quote
        }, passage.mapToItem(doc, point.x, point.y), endPoint.y);
    }
    onRevisionChanged: {
        annotation.close();
        editingTask = "";
        clearSelection();
    }
    Connections {
        target: doc.controller
        function onModelChanged(): void {
            annotation.close();
            doc.editingTask = "";
            doc.navigate("");
        }
    }
    component Passage: Rich.MarkdownView {
        id: passage
        required property string taskId
        objectName: taskId ? "planText_" + taskId : "planText"
        font.pixelSize: doc.bodySize
        font.letterSpacing: 0.18
        color: doc.theme.surfaceForeground
        linkColor: doc.theme.primary
        codeBackground: doc.theme.surfaceContainerHigh
        selectionColor: doc.theme.secondaryContainer
        selectedTextColor: doc.theme.secondaryContainerForeground
        persistentSelection: true
        Rectangle {
            readonly property bool selected: doc.activeBlock.revision === doc.revision && doc.activeBlock.taskId === passage.taskId && doc.activeBlock.start < doc.activeBlock.end && doc.activeBlock.end <= passage.length
            readonly property rect first: selected ? passage.positionToRectangle(doc.activeBlock.start) : Qt.rect(0, 0, 0, 0)
            readonly property rect last: selected ? passage.positionToRectangle(doc.activeBlock.end) : Qt.rect(0, 0, 0, 0)
            visible: selected
            z: -1
            x: -8
            y: first.y - 3
            width: passage.width + 12
            height: Math.max(0, Math.min(passage.height - y + 3, last.y + last.height - y + 3))
            radius: 6
            color: doc.theme.secondaryContainer
        }
        onSelectedTextChanged: {
            if (selectedText.length) {
                if (doc.selection !== passage)
                    doc.clearSelection();
                doc.activeTask = taskId;
                doc.selection = passage;
                doc.activeBlock = doc.blockAt(passage, selectionStart);
            } else if (doc.selection === passage) {
                doc.selection = null;
            }
        }
        onEnsureVisibleRequested: area => {
            if (doc.selection && doc.selection !== passage)
                doc.clearSelection();
            const top = mapToItem(page.contentItem, area.x, area.y).y;
            if (top < page.contentY)
                page.scrollTo(top - 8);
            else if (top + area.height > page.contentY + page.height)
                page.scrollTo(top + area.height - page.height + 8);
        }
        onLinkRequested: target => doc.controller.requestLink(target)
        onPassageClicked: point => {
            const clicked = doc.blockAt(passage, passage.positionAt(point.x, point.y));
            doc.activeTask = taskId;
            doc.activeBlock = clicked;
            Qt.callLater(() => {
                if (!doc.selection && clicked.revision === doc.revision)
                    doc.activeBlock = clicked;
            });
        }
        TapHandler {
            enabled: !!passage.taskId
            acceptedButtons: Qt.LeftButton
            gesturePolicy: TapHandler.DragThreshold
            onDoubleTapped: point => {
                const position = passage.positionAt(point.position.x, point.position.y);
                doc.editTask(passage.taskId, passage.markdown, passage.getText(0, Math.max(0, position)), "");
            }
        }
        Component.onDestruction: {
            if (doc.selection === passage)
                doc.selection = null;
        }
        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: point => doc.annotate(passage, point.position)
        }
    }
    RowLayout {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: doc.pad - 9
        anchors.rightMargin: doc.pad - 4
        height: 54
        spacing: 8
        SK.Button {
            id: docMenuButton
            objectName: "openDocumentMenu"
            text: doc.fileName
            icon.name: "material:description"
            icon.color: doc.theme.surfaceVariantForeground
            SK.StyleVariation.variations: ["buttonSmall", "ghost"]
            contentItem: RowLayout {
                DesktopGlyph {
                    symbol: "description"
                    size: 16
                    color: doc.theme.surfaceVariantForeground
                }
                SK.Label {
                    Layout.fillWidth: true
                    text: doc.fileName
                    elide: Text.ElideRight
                    font: doc.theme.labelLarge
                    color: doc.theme.surfaceForeground
                }
                DesktopGlyph {
                    symbol: "expand_more"
                    size: 16
                    color: doc.theme.surfaceVariantForeground
                }
            }
            Accessible.name: qsTr("Document actions: %1").arg(doc.fileName)
            Layout.maximumWidth: Math.max(90, doc.width - 170)
            onClicked: docMenu.popup(docMenuButton, 0, docMenuButton.height)
        }
        Item {
            Layout.fillWidth: true
        }
        SK.Menu {
            id: docMenu
            SK.MenuItem {
                text: qsTr("Open file…")
                onTriggered: doc.openRequested()
            }
            SK.MenuItem {
                objectName: "undoDocumentAction"
                text: qsTr("Undo")
                enabled: doc.controller.model.canUndo && !doc.controller.model.hasDrafts
                onTriggered: doc.controller.model.undo()
            }
            SK.MenuItem {
                text: qsTr("Redo")
                enabled: doc.controller.model.canRedo && !doc.controller.model.hasDrafts
                onTriggered: doc.controller.model.redo()
            }
            SK.MenuItem {
                text: qsTr("Save")
                enabled: !!doc.controller.path
                onTriggered: doc.controller.save()
            }
            SK.MenuItem {
                text: qsTr("Save As…")
                enabled: !!doc.controller.path
                onTriggered: doc.saveAsRequested()
            }
            SK.MenuItem {
                text: qsTr("Reload")
                enabled: !!doc.controller.path
                onTriggered: doc.reloadRequested()
            }
        }
        SK.Button {
            id: chatToggle
            objectName: "toggleConversation"
            icon.name: "material:chat"
            display: SK.Button.IconOnly
            SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
            contentItem: Material3ButtonContent {
                control: chatToggle
            }
            Accessible.name: doc.conversationOpen ? qsTr("Hide conversation") : qsTr("Show conversation")
            onClicked: doc.toggleConversation()
        }
    }
    RowLayout {
        id: editorToolbar
        objectName: "editorToolbar"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 9
        anchors.rightMargin: 9
        y: 53
        height: visible ? 38 : 0
        spacing: 1
        visible: doc.controller.model.editable
        readonly property bool hasTask: !!doc.activeTask || !!doc.editingTask
        readonly property bool hasSelection: doc.currentEditor ? !!doc.currentEditor.selectedText.length : !!doc.selection && !!doc.selection.taskId && !!doc.selection.selectedText.length
        EditorTool {
            id: addBlockTool
            objectName: "toolbarAddBlock"
            symbol: "add"
            hint: qsTr("Add block")
            enabled: editorToolbar.hasTask
            onClicked: insertMenu.popup(addBlockTool, 0, height)
        }
        EditorTool {
            id: headingTool
            objectName: "toolbarHeading"
            symbol: "title"
            hint: qsTr("Heading and subheading")
            enabled: editorToolbar.hasTask
            onClicked: headingsMenu.popup(headingTool, 0, height)
        }
        EditorTool {
            symbol: "check_box"
            hint: qsTr("Add checklist item")
            enabled: editorToolbar.hasTask
            onClicked: doc.insertFromToolbar("- [ ] " + qsTr("Task"))
        }
        EditorTool {
            id: listTool
            symbol: "format_list_bulleted"
            hint: qsTr("Add list")
            enabled: editorToolbar.hasTask
            onClicked: listsMenu.popup(listTool, 0, height)
        }
        Item {
            Layout.preferredWidth: 4
        }
        EditorTool {
            symbol: "format_bold"
            hint: qsTr("Bold")
            enabled: editorToolbar.hasSelection
            onClicked: doc.wrapSelection("**")
        }
        EditorTool {
            symbol: "format_italic"
            hint: qsTr("Italic")
            enabled: editorToolbar.hasSelection
            onClicked: doc.wrapSelection("*")
        }
        EditorTool {
            symbol: "strikethrough_s"
            hint: qsTr("Strikethrough")
            enabled: editorToolbar.hasSelection
            onClicked: doc.wrapSelection("~~")
        }
        EditorTool {
            symbol: "code"
            hint: qsTr("Inline code")
            enabled: editorToolbar.hasSelection
            onClicked: doc.wrapSelection("`")
        }
        Item {
            Layout.preferredWidth: 4
        }
        EditorTool {
            symbol: "image"
            hint: qsTr("Insert local image")
            enabled: editorToolbar.hasTask
            onClicked: if (doc.ensureEditor())
                imageChooser.open()
        }
        Item {
            Layout.fillWidth: true
        }
    }

    component EditorTool: DesktopTool {
        implicitWidth: 32
        implicitHeight: 32
        SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
    }
    SK.Menu {
        id: headingsMenu
        SK.MenuItem {
            objectName: "insertHeading"
            text: qsTr("Heading")
            onTriggered: doc.insertFromToolbar("### " + qsTr("Heading"))
        }
        SK.MenuItem {
            objectName: "insertSubheading"
            text: qsTr("Subheading")
            onTriggered: doc.insertFromToolbar("#### " + qsTr("Subheading"))
        }
    }
    SK.Menu {
        id: insertMenu
        SK.MenuItem {
            objectName: "addBlockHeading"
            text: qsTr("Heading")
            onTriggered: doc.insertFromToolbar("### " + qsTr("Heading"))
        }
        SK.MenuItem {
            text: qsTr("Subheading")
            onTriggered: doc.insertFromToolbar("#### " + qsTr("Subheading"))
        }
        SK.MenuItem {
            text: qsTr("Image…")
            onTriggered: if (doc.ensureEditor())
                imageChooser.open()
        }
    }
    SK.Menu {
        id: listsMenu
        SK.MenuItem {
            text: qsTr("Bulleted list")
            onTriggered: doc.insertFromToolbar("- " + qsTr("Item"))
        }
        SK.MenuItem {
            text: qsTr("Numbered list")
            onTriggered: doc.insertFromToolbar("1. " + qsTr("Item"))
        }
    }
    ListView {
        id: page
        objectName: "documentScroll"
        anchors.fill: parent
        anchors.topMargin: editorToolbar.y + editorToolbar.height + 1
        clip: true
        topMargin: 29
        bottomMargin: 47
        spacing: 28
        acceptedButtons: Qt.NoButton
        boundsBehavior: Flickable.StopAtBounds
        SK.ScrollBar.vertical: SK.ScrollBar {}
        readonly property real blockWidth: Math.max(0, width - doc.pad - 30)
        model: doc.controller.model
        header: Item {
            width: page.width
            height: hero.visible ? hero.height + page.spacing : 0
            Rectangle {
                id: hero
                x: doc.pad
                objectName: "planHero"
                visible: doc.controller.model.editable && !!doc.controller.model.graph.title
                width: page.blockWidth
                height: heroContent.implicitHeight + doc.theme.spacingLarge * 2
                radius: doc.theme.radiusLarge
                color: doc.theme.surfaceContainerHigh
                ColumnLayout {
                    id: heroContent
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: doc.theme.spacingLarge
                    spacing: doc.theme.spacingSmall
                    Text {
                        text: qsTr("Engineering plan")
                        font: doc.theme.labelMedium
                        color: doc.theme.primary
                    }
                    Text {
                        objectName: "planHeroTitle"
                        Layout.fillWidth: true
                        text: doc.controller.model.graph.title || ""
                        textFormat: Text.PlainText
                        font: doc.width >= 720 ? doc.theme.displayLarge : doc.theme.headlineMedium
                        wrapMode: Text.Wrap
                        color: doc.theme.surfaceForeground
                    }
                }
            }
        }
        delegate: Plan.PlanTaskBlock {
            id: section
            x: doc.pad
            width: page.blockWidth
            current: doc.activeBlock.revision === doc.revision && doc.activeBlock.taskId === taskId
            linkedNotes: doc.controller.review.messages.filter(item => item.anchor.taskId === taskId && !!item.anchor.quote).length
            ruleColor: doc.theme.outlineVariant
            foreground: doc.theme.surfaceForeground
            muted: doc.theme.surfaceVariantForeground
            accent: doc.theme.primary
            headingFont: doc.theme.titleLarge
            markerFont: doc.theme.labelLarge
            grip: Row {
                readonly property var view: section.passage ? section.passage.textPassage : null
                y: section.current && view && view.visible && doc.activeBlock.start <= view.length ? Math.max(0, Math.min(view.height - height, view.positionToRectangle(doc.activeBlock.start).y)) : 0
                visible: opacity > 0
                opacity: section.hovered || addBlockButton.activeFocus || editBlockButton.activeFocus || gripHover.hovered || doc.activeTask === section.taskId || doc.editingTask === section.taskId || doc.dragTask === section.taskId ? 1 : 0
                spacing: 2
                SK.Button {
                    id: addBlockButton
                    objectName: "addTaskBlock_" + section.taskId
                    width: 24
                    height: 24
                    icon.name: "material:add"
                    display: SK.Button.IconOnly
                    SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
                    contentItem: Material3ButtonContent {
                        control: addBlockButton
                    }
                    Accessible.name: qsTr("Add block to %1").arg(section.title)
                    onClicked: {
                        doc.activeTask = section.taskId;
                        insertMenu.popup(addBlockButton, 0, addBlockButton.height);
                    }
                }
                SK.Button {
                    id: editBlockButton
                    objectName: "editTaskBlock_" + section.taskId
                    width: 24
                    height: 24
                    visible: doc.editingTask !== section.taskId
                    icon.name: "material:edit"
                    display: SK.Button.IconOnly
                    SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
                    contentItem: Material3ButtonContent {
                        control: editBlockButton
                    }
                    Accessible.name: qsTr("Edit %1").arg(section.title)
                    onClicked: {
                        const view = section.passage.textPassage;
                        const position = view.selectedText.length ? view.selectionStart : view.cursorPosition;
                        doc.editTask(section.taskId, section.description, view.getText(0, position), view.selectedText);
                    }
                }
                Item {
                    id: handle
                    implicitHeight: 24
                    implicitWidth: 24
                    objectName: "taskGrip_" + section.taskId
                    Accessible.name: qsTr("Drag task to reorder")
                    DesktopGlyph {
                        anchors.centerIn: parent
                        symbol: "drag_indicator"
                        size: 18
                        color: doc.theme.surfaceVariantForeground
                    }
                    HoverHandler {
                        id: gripHover
                        cursorShape: Qt.OpenHandCursor
                    }
                    DragHandler {
                        target: null
                        cursorShape: active ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                        onActiveChanged: {
                            if (active) {
                                if (doc.editingTask)
                                    return;
                                doc.dragRevision = doc.controller.model.revision;
                                doc.dragTitle = section.title;
                                doc.dragTask = section.taskId;
                                doc.dragRow = section.index;
                                doc.dragPoint = handle.mapToItem(doc, centroid.position);
                            } else {
                                doc.moveDraggedTask();
                            }
                        }
                        onCentroidChanged: if (active && doc.dragTask === section.taskId) {
                            doc.dragPoint = handle.mapToItem(doc, centroid.position);
                            const location = handle.mapToItem(page.contentItem, centroid.position);
                            const row = page.indexAt(section.x + 1, location.y);
                            if (row >= 0)
                                doc.dragRow = row;
                        }
                        onCanceled: {
                            doc.dragTask = "";
                            doc.dragRow = -1;
                        }
                    }
                }
            }
            dropTarget: !!doc.dragTask && doc.dragTask !== section.taskId && doc.dragRow === section.index
            passageComponent: Column {
                readonly property alias textPassage: richPassage
                spacing: 8
                Passage {
                    id: richPassage
                    width: parent.width
                    visible: doc.editingTask !== section.taskId
                    taskId: section.taskId
                    markdown: section.description
                }
                Repeater {
                    model: doc.controller.localTaskImages(section.description, doc.controller.path)
                    delegate: Image {
                        required property url modelData
                        visible: doc.editingTask !== section.taskId
                        source: modelData
                        width: Math.min(parent.width, 480)
                        height: status === Image.Ready ? Math.min(320, width * implicitHeight / Math.max(1, implicitWidth)) : 0
                        sourceSize.width: 960
                        sourceSize.height: 640
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                    }
                }
                Loader {
                    width: parent.width
                    active: doc.editingTask === section.taskId
                    sourceComponent: Column {
                        spacing: 8
                        TextEdit {
                            id: editText
                            objectName: "taskTextEditor"
                            width: parent.width
                            height: Math.max(58, contentHeight + 12)
                            padding: 6
                            textFormat: TextEdit.PlainText
                            wrapMode: TextEdit.Wrap
                            color: doc.theme.surfaceForeground
                            selectionColor: doc.theme.secondaryContainer
                            selectedTextColor: doc.theme.secondaryContainerForeground
                            font.pixelSize: doc.bodySize
                            selectByMouse: true
                            persistentSelection: true
                            HoverHandler {
                                cursorShape: Qt.IBeamCursor
                            }
                            Component.onCompleted: {
                                text = doc.editBuffer;
                                cursorPosition = Math.min(length, doc.editPosition);
                                if (doc.editSelectionEnd > cursorPosition)
                                    select(cursorPosition, Math.min(length, doc.editSelectionEnd));
                                doc.currentEditor = editText;
                                forceActiveFocus(Qt.MouseFocusReason);
                            }
                            Component.onDestruction: if (doc.currentEditor === editText)
                                doc.currentEditor = null
                            onTextChanged: if (doc.currentEditor === editText)
                                doc.editBuffer = text
                            Keys.onEscapePressed: doc.editingTask = ""
                            Keys.onReturnPressed: event => {
                                if (event.modifiers & (Qt.ControlModifier | Qt.MetaModifier)) {
                                    doc.commitEdit();
                                    event.accepted = true;
                                }
                            }
                        }
                        RowLayout {
                            Item {
                                Layout.fillWidth: true
                            }
                            SK.Button {
                                text: qsTr("Cancel")
                                onClicked: doc.editingTask = ""
                            }
                            SK.Button {
                                objectName: "applyTaskText"
                                text: qsTr("Apply")
                                SK.StyleVariation.variations: ["buttonSmall", "filled"]
                                onClicked: doc.commitEdit()
                            }
                        }
                    }
                }
            }
        }
        footer: Item {
            width: page.width
            height: plain.active ? plain.height : openFile.visible ? openFile.height : 0
            Loader {
                id: plain
                x: doc.pad
                width: page.blockWidth
                active: !!doc.controller.path && !doc.controller.model.editable
                onLoaded: doc.plainPassage = item
                onActiveChanged: if (!active)
                    doc.plainPassage = null
                sourceComponent: Passage {
                    taskId: ""
                    markdown: doc.controller.model.source
                }
            }
            DesktopTool {
                id: openFile
                x: doc.pad
                visible: !doc.controller.path
                symbol: "folder_open"
                SK.StyleVariation.variations: ["buttonSmall", "filled"]
                text: qsTr("Open Markdown file…")
                onClicked: doc.openRequested()
            }
        }
        function scrollTo(top: real): void {
            contentY = Math.max(originY - topMargin, Math.min(top, Math.max(originY - topMargin, originY + contentHeight + bottomMargin - height)));
        }
    }
    FileDialog {
        id: imageChooser
        title: qsTr("Choose a local image")
        nameFilters: [qsTr("Images (*.png *.jpg *.jpeg *.webp *.gif)")]
        onAccepted: {
            const markdown = doc.controller.imageMarkdown(selectedFile);
            if (markdown)
                doc.insertBlock(markdown);
        }
    }
    Rectangle {
        z: 3
        visible: !!doc.dragTask
        x: Math.min(doc.width - width - 6, Math.max(6, doc.dragPoint.x + 12))
        y: Math.min(doc.height - height - 6, Math.max(6, doc.dragPoint.y - height / 2))
        width: Math.min(260, dragLabel.implicitWidth + 28)
        height: 38
        radius: doc.theme.radiusMedium
        color: doc.theme.secondaryContainer
        Text {
            id: dragLabel
            anchors.fill: parent
            anchors.margins: 8
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: Text.AlignHCenter
            text: doc.dragTitle
            color: doc.theme.secondaryContainerForeground
            elide: Text.ElideRight
        }
    }
    DesktopTool {
        id: addNote
        objectName: "addNote"
        readonly property point mark: {
            if (!doc.selection || !doc.selection.width)
                return Qt.point(0, 0);
            const rect = doc.selection.positionToRectangle(doc.selection.selectionStart);
            return doc.selection.mapToItem(page.contentItem, rect.x, rect.y);
        }
        x: Math.min(mark.x, doc.width - width - 12)
        y: page.y + mark.y - page.contentY - height - 6
        visible: !annotation.visible && !!doc.selection && !!doc.selection.selectedText.trim() && mark.y >= page.contentY && mark.y < page.contentY + page.height
        implicitHeight: 38
        horizontalPadding: 15
        font.pixelSize: 16
        SK.StyleVariation.variations: ["buttonSmall", "filled"]
        symbol: "add_comment"
        text: qsTr("Add note")
        onClicked: doc.requestNote()
    }
    AnnotationPopup {
        id: annotation
        parent: doc
        review: doc.controller.review
        theme: doc.theme
        onQueued: doc.noteQueued()
    }
    Shortcut {
        sequence: "Ctrl+Alt+M"
        enabled: addNote.visible
        onActivated: doc.requestNote()
    }
}
