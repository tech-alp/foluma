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

// Window chrome for the document: toolbar, notes and Qavsi visuals. The Plan plugin's
// DocumentView renders and edits the blocks.
Item {
    id: doc
    required property ViewerController controller
    required property Material3Theme theme
    required property string fileName
    required property bool conversationOpen
    readonly property Plan.DocumentBlocks blocks: controller.model.blocks
    readonly property bool isPlan: controller.model.editable
    readonly property string activeTask: page.activeBlockId ? (blocks.block(page.activeBlockId).taskId || "") : ""
    readonly property var activeBlock: ({
            blockId: page.activeBlockId
        })
    property var revealedAnchor: null
    // Block that the + menu inserts after; empty appends at the end.
    property string insertTarget
    readonly property int pad: width >= 620 ? 43 : 25
    // User text size step from settings, added to the responsive base size.
    property int textOffset: 0
    // Space the window keeps free for the traffic lights and sidebar toggle when the sidebar is hidden.
    property int leadingInset: 0
    readonly property int bodySize: (width >= 570 ? 18 : 16) + textOffset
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

    function navigate(taskId: string): void {
        page.clearSelection();
        revealedAnchor = null;
        if (taskId)
            page.showTask(taskId);
        else
            page.positionViewAtBeginning();
    }
    function revealQuote(anchor: var): void {
        revealedAnchor = anchor;
        page.revealAnchor(anchor);
    }
    function commitActiveEdit(): bool {
        return page.commitActiveEdit();
    }
    function requestNote(): void {
        const anchor = page.selection;
        if (!anchor.quote || !anchor.quote.trim())
            return;
        noteRequested(anchor);
    }
    function insertBlock(markdown: string): void {
        page.insertAfter(insertTarget, markdown);
    }
    function openInsertMenu(target: string, button: Item): void {
        insertTarget = target;
        insertMenu.popup(button, 0, button.height);
    }
    function headingMarkdown(sub: bool): string {
        // Plan sections use level 2, so plan headings start one level lower.
        const level = (isPlan ? 3 : 2) + (sub ? 1 : 0);
        return "#".repeat(level) + " " + (sub ? qsTr("Subheading") : qsTr("Heading"));
    }
    Connections {
        target: doc.controller
        function onModelChanged(): void {
            annotation.close();
            doc.revealedAnchor = null;
            page.cancelDrag();
            page.clearSelection();
            page.activeBlockId = "";
            page.positionViewAtBeginning();
        }
    }

    // One row like a unified title bar: file menu, editor tools, conversation toggle.
    // The window registers titleControls as clickable inside its draggable title band.
    readonly property list<Item> titleControls: [docMenuButton, editorToolbar, chatToggle]
    RowLayout {
        id: titleRow
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 9 + doc.leadingInset
        anchors.rightMargin: 9
        height: 48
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
            Layout.maximumWidth: 320
            onClicked: docMenu.popup(docMenuButton, 0, docMenuButton.height)
        }
        Item {
            Layout.fillWidth: true
        }
        // Document tools insert blocks; selection tools format the focused block's selected text.
        RowLayout {
            id: editorToolbar
            objectName: "editorToolbar"
            spacing: 1
            visible: doc.blocks.editable
            readonly property bool hasSelection: !!page.selection.quote
            EditorTool {
                id: addBlockTool
                objectName: "toolbarAddBlock"
                symbol: "add"
                hint: qsTr("Add block")
                onClicked: doc.openInsertMenu(page.activeBlockId, addBlockTool)
            }
            EditorTool {
                id: headingTool
                objectName: "toolbarHeading"
                symbol: "title"
                hint: qsTr("Heading and subheading")
                onClicked: {
                    doc.insertTarget = page.activeBlockId;
                    headingsMenu.popup(headingTool, 0, height);
                }
            }
            EditorTool {
                symbol: "check_box"
                hint: qsTr("Add checklist item")
                onClicked: page.insertAfter(page.activeBlockId, "- [ ] " + qsTr("Task"))
            }
            EditorTool {
                id: listTool
                symbol: "format_list_bulleted"
                hint: qsTr("Add list")
                onClicked: {
                    doc.insertTarget = page.activeBlockId;
                    listsMenu.popup(listTool, 0, height);
                }
            }
            EditorTool {
                symbol: "image"
                // Images are stored relative to the Markdown file, so an unsaved document has nowhere to put them.
                enabled: !!doc.controller.path
                hint: enabled ? qsTr("Insert local image") : qsTr("Save the document first to insert images")
                onClicked: {
                    doc.insertTarget = page.activeBlockId;
                    imageChooser.open();
                }
            }
            Rectangle {
                Layout.preferredWidth: 1
                Layout.preferredHeight: 20
                Layout.leftMargin: 6
                Layout.rightMargin: 6
                color: doc.theme.outlineVariant
            }
            EditorTool {
                objectName: "toolbarBold"
                symbol: "format_bold"
                hint: qsTr("Bold")
                enabled: editorToolbar.hasSelection
                onClicked: page.formatRequested("**")
            }
            EditorTool {
                symbol: "format_italic"
                hint: qsTr("Italic")
                enabled: editorToolbar.hasSelection
                onClicked: page.formatRequested("*")
            }
            EditorTool {
                symbol: "strikethrough_s"
                hint: qsTr("Strikethrough")
                enabled: editorToolbar.hasSelection
                onClicked: page.formatRequested("~~")
            }
            EditorTool {
                symbol: "code"
                hint: qsTr("Inline code")
                enabled: editorToolbar.hasSelection
                onClicked: page.formatRequested("`")
            }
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
                onTriggered: {
                    if (doc.commitActiveEdit())
                        doc.controller.save();
                }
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
            icon.name: "material:dock_to_right"
            display: SK.Button.IconOnly
            SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
            contentItem: Material3ButtonContent {
                control: chatToggle
            }
            Accessible.name: doc.conversationOpen ? qsTr("Hide conversation") : qsTr("Show conversation")
            onClicked: doc.toggleConversation()
        }
    }
    // Tools never take focus, so the block editor keeps its cursor and selection.
    // The style sizes the icon button around its 48 px target; a forced size misplaces the state layer.
    component EditorTool: DesktopTool {
        focusPolicy: Qt.NoFocus
        SK.StyleVariation.variations: ["iconExtraSmall", "iconStandard"]
    }
    SK.Menu {
        id: headingsMenu
        SK.MenuItem {
            objectName: "insertHeading"
            text: qsTr("Heading")
            onTriggered: doc.insertBlock(doc.headingMarkdown(false))
        }
        SK.MenuItem {
            objectName: "insertSubheading"
            text: qsTr("Subheading")
            onTriggered: doc.insertBlock(doc.headingMarkdown(true))
        }
    }
    SK.Menu {
        id: insertMenu
        SK.MenuItem {
            objectName: "insertParagraph"
            text: qsTr("Paragraph")
            onTriggered: doc.insertBlock(qsTr("Text"))
        }
        SK.MenuItem {
            objectName: "addBlockHeading"
            text: qsTr("Heading")
            onTriggered: doc.insertBlock(doc.headingMarkdown(false))
        }
        SK.MenuItem {
            objectName: "addBlockSubheading"
            text: qsTr("Subheading")
            onTriggered: doc.insertBlock(doc.headingMarkdown(true))
        }
        SK.MenuItem {
            text: qsTr("Image…")
            enabled: !!doc.controller.path
            onTriggered: imageChooser.open()
        }
    }
    SK.Menu {
        id: listsMenu
        SK.MenuItem {
            text: qsTr("Bulleted list")
            onTriggered: doc.insertBlock("- " + qsTr("Item"))
        }
        SK.MenuItem {
            text: qsTr("Numbered list")
            onTriggered: doc.insertBlock("1. " + qsTr("Item"))
        }
    }

    Plan.DocumentView {
        id: page
        objectName: "documentScroll"
        anchors.fill: parent
        anchors.topMargin: titleRow.height
        topMargin: 29
        bottomMargin: 47
        sourceModel: doc.controller.model
        contentInset: doc.pad - 64 + 30
        gutterWidth: 64
        foreground: doc.theme.surfaceForeground
        muted: doc.theme.surfaceVariantForeground
        accent: doc.theme.primary
        ruleColor: doc.theme.outlineVariant
        selectionColor: doc.theme.secondaryContainer
        selectedTextColor: doc.theme.secondaryContainerForeground
        highlightColor: doc.theme.secondaryContainer
        bodyFont.pixelSize: doc.bodySize
        bodyFont.letterSpacing: 0.18
        titleFont: doc.theme.headlineMedium
        headingFont: doc.theme.headlineSmall
        subheadingFont: doc.theme.titleMedium
        markerFont: doc.theme.labelLarge
        codeFont.family: "Menlo"
        codeFont.pixelSize: doc.bodySize - 2
        resolveImage: markdown => {
            const found = doc.controller.localTaskImages(markdown, doc.controller.path);
            return found.length ? found[0] : "";
        }
        noteCounts: {
            const counts = {};
            for (const message of doc.controller.review.messages) {
                const id = message.anchor.blockId;
                if (id && message.anchor.quote)
                    counts[id] = (counts[id] || 0) + 1;
            }
            return counts;
        }
        SK.ScrollBar.vertical: SK.ScrollBar {}
        onAnnotateRequested: (anchor, scenePoint) => {
            const where = doc.mapFromItem(null, scenePoint.x, scenePoint.y);
            annotation.showAt(anchor, where, where.y + 24);
        }
        checkBox: Component {
            SK.CheckBox {
                id: check
                property Plan.DocumentBlock block
                objectName: block ? "blockCheck_" + block.blockId : ""
                checked: !!block && block.checked
                enabled: doc.blocks.editable
                // Keep the caret and selection in the editor.
                focusPolicy: Qt.NoFocus
                Accessible.name: qsTr("Done")
                onToggled: {
                    doc.blocks.setChecked(block.blockId, checked, doc.controller.model.revision);
                    // The model decides; a rejected toggle snaps back.
                    checked = Qt.binding(() => !!check.block && check.block.checked);
                }
            }
        }
        gutter: Component {
            Row {
                id: gutterRow
                property Plan.DocumentBlock block
                readonly property string blockId: block ? block.blockId : ""
                x: 4
                spacing: 2
                SK.Button {
                    id: addButton
                    padding: 0
                    objectName: "addBlock_" + gutterRow.blockId
                    width: 24
                    height: 24
                    icon.name: "material:add"
                    display: SK.Button.IconOnly
                    SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
                    // Same glyph as the grip, so both icons share one centre line.
                    contentItem: DesktopGlyph {
                        symbol: "add"
                        size: 18
                        color: doc.theme.surfaceVariantForeground
                    }
                    Accessible.name: qsTr("Add block below")
                    onClicked: {
                        page.activeBlockId = gutterRow.blockId;
                        doc.openInsertMenu(gutterRow.blockId, addButton);
                    }
                }
                Item {
                    id: handle
                    objectName: "blockGrip_" + gutterRow.blockId
                    width: 24
                    height: 24
                    Accessible.name: qsTr("Drag to move block")
                    DesktopGlyph {
                        anchors.centerIn: parent
                        symbol: "drag_indicator"
                        size: 18
                        color: doc.theme.surfaceVariantForeground
                    }
                    HoverHandler {
                        cursorShape: Qt.OpenHandCursor
                    }
                    DragHandler {
                        target: null
                        cursorShape: active ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                        onActiveChanged: {
                            if (active)
                                page.beginDrag(gutterRow.blockId, handle.mapToItem(null, centroid.position));
                            else if (page.dragBlockId === gutterRow.blockId)
                                page.endDrag();
                        }
                        onCentroidChanged: if (active)
                            page.dragTo(handle.mapToItem(null, centroid.position))
                        onCanceled: page.cancelDrag()
                    }
                    Component.onDestruction: if (page.dragBlockId === gutterRow.blockId)
                        page.cancelDrag()
                }
            }
        }
        header: Item {
            width: page.width
            height: hero.visible ? hero.height + 28 : 0
            Rectangle {
                id: hero
                x: doc.pad
                objectName: "planHero"
                visible: doc.isPlan && !!doc.controller.model.graph.title
                width: page.width - doc.pad * 2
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
        // Plan views appear only when the plan has data for them; there are no empty tabs.
        footer: Column {
            x: doc.pad
            width: page.width - doc.pad * 2
            topPadding: 28
            spacing: 16
            readonly property bool hasTasks: doc.isPlan && doc.controller.model.graph.total > 0
            readonly property bool hasMap: hasTasks && doc.controller.model.graph.edges.length > 0
            DesktopTool {
                objectName: "appendBlock"
                visible: doc.blocks.editable
                symbol: "add"
                text: qsTr("Add block")
                onClicked: doc.openInsertMenu("", this)
            }
            Text {
                visible: parent.hasTasks
                text: qsTr("Kanban")
                font: doc.theme.titleMedium
                color: doc.theme.surfaceForeground
            }
            Loader {
                objectName: "documentKanban"
                active: parent.hasTasks
                visible: active
                width: parent.width
                height: active ? 460 : 0
                sourceComponent: Plan.KanbanView {
                    sourceModel: doc.controller.model
                    onSelectTask: id => doc.navigate(id)
                }
            }
            Text {
                visible: parent.hasMap
                text: qsTr("Plan map")
                font: doc.theme.titleMedium
                color: doc.theme.surfaceForeground
            }
            Loader {
                objectName: "documentPlanMap"
                active: parent.hasMap
                visible: active
                width: parent.width
                height: active ? 560 : 0
                sourceComponent: Plan.PlanMapView {
                    sourceModel: doc.controller.model
                    onSelectTask: id => doc.navigate(id)
                    onLinkRequested: target => doc.controller.requestLink(target)
                }
            }
            // A document that cannot be parsed stays visible as read-only Markdown.
            Loader {
                active: !!doc.controller.path && !doc.blocks.editable
                visible: active
                width: parent.width
                sourceComponent: Column {
                    spacing: 12
                    Text {
                        width: parent.width
                        visible: !!doc.controller.model.diagnostic
                        text: doc.controller.model.diagnostic
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        color: doc.theme.error
                    }
                    Rich.MarkdownView {
                        objectName: "planText"
                        width: parent.width
                        markdown: doc.controller.model.source
                        font.pixelSize: doc.bodySize
                        color: doc.theme.surfaceForeground
                        linkColor: doc.theme.primary
                        codeBackground: doc.theme.surfaceContainerHigh
                        onLinkRequested: target => doc.controller.requestLink(target)
                    }
                }
            }
            DesktopTool {
                id: openFile
                visible: !doc.controller.path
                symbol: "folder_open"
                SK.StyleVariation.variations: ["buttonSmall", "filled"]
                text: qsTr("Open Markdown file…")
                onClicked: doc.openRequested()
            }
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
    // Selection tool: appears above the selected text and turns it into a queued note.
    DesktopTool {
        id: addNote
        objectName: "addNote"
        x: Math.max(8, Math.min(page.x + (page.selection.x || 0) - page.contentX, doc.width - width - 12))
        y: page.y + (page.selection.y || 0) - page.contentY - height - 6
        visible: !annotation.visible && !!page.selection.quote && y > page.y - height && y < page.y + page.height
        implicitHeight: 38
        horizontalPadding: 15
        font.pixelSize: 16
        focusPolicy: Qt.NoFocus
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
        // The selection only marked the passage while the note card was open.
        onClosed: page.clearSelection()
    }
    Shortcut {
        sequence: "Ctrl+Alt+M"
        enabled: addNote.visible
        onActivated: doc.requestNote()
    }
}
