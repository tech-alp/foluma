pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Effects
import QtQuick.Layouts
import QtQuick.Dialogs
import Foluma.Text as Rich
import Foluma.Editor as Editor
import Foluma.Flow as Flow
import Foluma.Kanban as Kanban
import Foluma.Plan as Plan
import Foluma.Question as Question
import Foluma.Milestone as Milestone
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style

// Window chrome for the document: toolbar, notes and Qavsi visuals. The Plan plugin's
// DocumentView renders and edits the blocks.
Item {
    id: doc
    required property ViewerController controller
    required property DesktopTheme theme
    required property bool conversationOpen
    required property Item commentLayer
    property bool visualExport: false
    property var visualSettings: ({})
    readonly property Editor.DocumentBlocks blocks: controller.model.blocks
    readonly property bool nativeDocument: controller.model.document.blockNative
    // KDE keeps the code colour categories; each colour is set to the Material3 tone of a theme role
    // (40 light, 80 dark) through Qavsi's HCT palette, so it has the contrast of a role colour.
    // Comments and errors use the matching roles.
    Rich.MarkdownRenderer {
        id: kdeSyntax
        dark: doc.theme.dark
    }
    readonly property var syntaxPalette: {
        const tone = kdeSyntax.dark ? 80 : 40;
        const scheme = doc.theme.colorScheme;
        doc.theme.primary; // re-tone when the theme colours change
        const base = kdeSyntax.themeSyntaxColors();
        const palette = {};
        for (const style in base)
            palette[style] = scheme.paletteTone(base[style], tone);
        palette.Normal = doc.theme.surfaceForeground;
        for (const style of ["Comment", "Documentation", "CommentVar"])
            palette[style] = doc.theme.surfaceVariantForeground;
        palette.Error = palette.Alert = doc.theme.error;
        return palette;
    }
    readonly property string activeTask: page.activeBlockId ? (blocks.block(page.activeBlockId).taskId || "") : ""
    readonly property var activeBlock: ({
            blockId: page.activeBlockId
        })
    property var revealedAnchor: null
    // Give single-storyboard documents a full, persistent editor instead of a scrolling Markdown card.
    function storyboardIdFor(session: Editor.DocumentSession): string {
        if (visualExport || !controller.storyboardAvailable || !session || session.blockNative)
            return "";
        session.revision;
        const model = session.blocks;
        let found = "";
        // Read the authoritative model, not ListView.count, which can lag during reload.
        for (let row = 0; row < model.rowCount(); ++row) {
            const record = model.block(model.idAt(row));
            if (record.extensionType === "foluma-storyboard") {
                if (found)
                    return "";
                found = model.idAt(row);
            } else if (!(row === 0 && record.blockType === "heading")) {
                return "";
            }
        }
        return found;
    }
    readonly property string storyboardBlockId: storyboardIdFor(page.session)
    property bool storyboardDocumentMode: false
    // Keep the host-owned UI alive across reloads and pane toggles, as its controls
    // and Qanava delegates may have pending polish callbacks.
    property bool hasHostedStoryboard: false
    onStoryboardBlockIdChanged: if (storyboardBlockId)
        hasHostedStoryboard = true
    property Item storyboardSlot: null
    readonly property bool storyboardWorkspaceActive: !!storyboardBlockId && !storyboardDocumentMode
    readonly property var storyboardEditor: hostedStoryboard.item
    readonly property var storyboardScenes: storyboardEditor?.storyboard?.sceneCatalog ?? []
    readonly property var storyboardAssets: (storyboardEditor?.storyboard?.nodes ?? []).filter(node => node.kind === "source").map(node => ({
                id: node.id,
                title: node.settings.scene
            }))
    readonly property string storyboardSelection: storyboardEditor?.selectedNodeId ?? ""

    function selectStoryboardScene(id: string): void {
        if (!storyboardBlockId || !storyboardEditor)
            return;
        storyboardDocumentMode = false;
        storyboardEditor.timelineVisible = false;
        storyboardEditor.selectNode(id);
    }
    function chooseStoryboardMode(mode: string): void {
        if (!storyboardEditor || !page.commitActiveEdit())
            return;
        editing = false;
        storyboardDocumentMode = mode === "document";
        if (mode !== "document")
            storyboardEditor.timelineVisible = mode === "timeline";
        else
            Qt.callLater(page.positionViewAtBeginning);
    }
    // Block that the + menu inserts after; empty appends at the end.
    property string insertTarget
    readonly property int pad: Math.max(width >= 620 ? 43 : 25, textWidth ? (width - textWidth) / 2 : 0)
    // Chosen in the settings and kept by the window.
    property string textFace: "sans"
    property int textWidth: 0
    property bool reducedMotion: false
    readonly property string textFamily: familyOf(textFace)
    function familyOf(face: string): string {
        const wanted = {
            serif: ["Georgia", "Noto Serif", "DejaVu Serif", "Times New Roman"],
            mono: ["Menlo", "Cascadia Mono", "Consolas", "Noto Sans Mono", "DejaVu Sans Mono"]
        }[face];
        if (!wanted)
            return "";
        const installed = Qt.fontFamilies();
        return wanted.find(family => installed.includes(family)) ?? (face === "mono" ? "monospace" : "serif");
    }
    // Large letters stand a little closer.
    function headingFace(larger: int, weight: int): font {
        const size = bodySize + larger;
        return theme.face(size, weight, textFamily || theme.fontFamily, -0.0125 * size);
    }
    // User text size step from settings, added to the responsive base size.
    property int textOffset: 0
    // Space the window keeps free for the traffic lights and sidebar toggle when the sidebar is hidden.
    property int leadingInset: 0
    readonly property int bodySize: (width >= 570 ? 16 : 15) + textOffset
    signal openRequested
    signal templateRequested
    signal toggleConversation
    signal saveAsRequested
    signal reloadRequested
    signal noteRequested(var anchor)
    signal noteQueued
    signal notice(string message)

    function navigate(taskId: string): void {
        if (storyboardWorkspaceActive && !taskId)
            return;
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
    readonly property var localCommentCounts: {
        const blocks = Object.create(null);
        const sections = Object.create(null);
        for (const thread of controller.localComments) {
            if (thread.resolved || thread.orphaned)
                continue;
            const anchor = thread.anchor;
            const counts = anchor.section ? sections : blocks;
            const key = anchor.section ? anchor.taskId : anchor.blockId;
            counts[key] = (counts[key] || 0) + 1;
        }
        return {
            blocks,
            sections
        };
    }
    function addSectionComment(taskId: string, scenePoint: point): void {
        const where = mapFromItem(null, scenePoint.x, scenePoint.y);
        annotation.showAt(page.sectionAnchor(taskId), where, where.y, true);
    }
    function openSectionComments(taskId: string, scenePoint: point): void {
        if (localCommentCounts.sections[taskId])
            localComments.showFor(taskId, true);
        else
            addSectionComment(taskId, scenePoint);
    }
    function startLocalComment(): void {
        const anchor = page.selection;
        if (!anchor.quote?.trim())
            return;
        const where = Qt.point(selectionBar.x, selectionBar.y);
        annotation.showAt(anchor, where, where.y + selectionBar.height, true);
    }
    function insertBlock(markdown: string): void {
        page.insertAfter(insertTarget, markdown);
    }
    // Blocks that typing cannot make, for insertTarget.
    readonly property var blockEntries: {
        const entries = [];
        if (nativeDocument)
            return entries;
        // Images are stored relative to the Markdown file, so an unsaved document has nowhere to put them.
        if (controller.path)
            entries.push({
                label: qsTr("Image…"),
                symbol: "image",
                image: true
            });
        entries.push({
            label: qsTr("Code block"),
            symbol: "code",
            markdown: "```text\n" + qsTr("Code") + "\n```"
        });
        // Empty, because the caret goes to the first cell.
        entries.push({
            label: qsTr("Table"),
            symbol: "table",
            markdown: "|  |  |\n| --- | --- |\n|  |  |\n|  |  |"
        });
        const session = page.session;
        if (session.blockId && !(blocks.block(insertTarget).taskId || "")) {
            // The same registry drives capabilities, validation and this menu. The host supplies
            // only the installed component and its presentation.
            session.revision;
            for (const entry of controller.insertableViews(session)) {
                const view = page.views.find(view => view.type === entry.type);
                if (view)
                    entries.push({
                        label: view.title,
                        symbol: view.type === "kanban" ? "kanban" : "tree-structure",
                        markdown: entry.markdown
                    });
            }
        } else if (session.documentType === "markdown" && !controller.model.diagnostic) {
            entries.push({
                label: qsTr("New plan"),
                symbol: "tree-structure",
                plan: true
            });
        }
        if (controller.path)
            entries.push({
                label: qsTr("Attach local file…"),
                symbol: "paperclip",
                attachment: true
            });
        return entries;
    }
    function addBlock(entry: var): void {
        if (nativeDocument)
            return;
        if (entry.image)
            imageChooser.open();
        else if (entry.attachment) {
            if (!commitActiveEdit())
                return;
            attachmentChooser.document = controller.model.document;
            attachmentChooser.expectedRevision = String(controller.model.revision);
            attachmentChooser.targetBlock = insertTarget;
            attachmentChooser.documentPath = controller.path;
            attachmentChooser.currentFolder = controller.documentFolder();
            attachmentChooser.open();
        } else
            insertBlock(entry.plan ? controller.newPlanMarkdown() : entry.markdown);
    }
    // Task and step sections use level 2, so other headings start one level lower in their documents.
    readonly property bool hasSections: !!page.session.blockId
    // Block types that text can turn into.
    readonly property var textTypes: [
        {
            label: qsTr("Body text"),
            symbol: "text-t",
            prefix: ""
        },
        {
            label: qsTr("Title"),
            symbol: "text-h-one",
            prefix: "# "
        },
        {
            label: qsTr("Heading"),
            symbol: "text-h-two",
            prefix: hasSections ? "### " : "## "
        },
        {
            label: qsTr("Subheading"),
            symbol: "text-h-three",
            prefix: hasSections ? "#### " : "### "
        },
        {
            label: qsTr("To-do list"),
            symbol: "list-checks",
            prefix: "- [ ] "
        },
        {
            label: qsTr("Bulleted list"),
            symbol: "list-bullets",
            prefix: "- "
        },
        {
            label: qsTr("Numbered list"),
            symbol: "list-numbers",
            prefix: "1. "
        },
        {
            label: qsTr("Quote"),
            symbol: "quotes",
            prefix: "> "
        },
        {
            label: qsTr("Drop cap"),
            symbol: "text-aa",
            prefix: "^"
        }
    ]
    // Name of a block's type in textTypes, or empty when it cannot turn into another one.
    function textTypeName(id: string): string {
        const data = blocks.block(id);
        const prefix = {
            paragraph: page.dropCap(data.content ?? "") ? "^" : "",
            check: "- [ ] ",
            heading: "#".repeat(data.level) + " "
        }[data.blockType];
        return prefix === undefined ? "" : prefixName(prefix);
    }
    function prefixName(prefix: string): string {
        return textTypes.find(type => type.prefix === prefix)?.label ?? qsTr("Heading");
    }
    function turnInto(target: string, prefix: string, caret = -1): void {
        const data = blocks.block(target);
        // The mark of a drop cap is part of the text, unlike the other prefixes.
        const marked = data.blockType === "paragraph" && !!page.dropCap(data.content);
        const content = marked ? data.content.slice(1) : data.content;
        const row = blocks.indexOf(target);
        if (!prefix && !content) {
            // Markdown has no empty paragraph: the empty line takes the place of the block.
            if (row > 0 && blocks.remove([target], controller.model.revision))
                page.draftAfterId = blocks.idAt(row - 1);
            return;
        }
        // A block gets a new id with its new type.
        if (!blocks.replaceRange(target, prefix + content, [], controller.model.revision))
            return;
        // The large letter shows only without the caret, so a block that did not have it does not get it.
        if (prefix !== "^" || caret >= 0)
            page.focusTextAt(blocks.idAt(row), caret < 0 ? caret : Math.max(0, caret + (prefix === "^") - marked));
    }
    // Shortcuts for the first entries of textTypes: body text and the headings.
    readonly property int typeKeys: 4
    function typeKeyName(index: int): string {
        return index < typeKeys ? (Qt.platform.os === "osx" ? "⌘" : "Ctrl+") + index : "";
    }
    // Changes the block with the caret. Without one, or in a block that keeps its type, adds a block below.
    function chooseType(type: var): void {
        if (page.activeFocus && Window.activeFocusItem?.cursorPosition !== undefined && (page.draftAfterId || textTypeName(page.activeBlockId))) {
            turnCaretBlockInto(type);
            return;
        }
        insertTarget = page.activeBlockId;
        insertBlock(type.prefix + (type.prefix ? type.label : qsTr("Text")));
    }
    function turnCaretBlockInto(type: var): void {
        const caret = Window.activeFocusItem?.cursorPosition;
        if (caret === undefined)
            return;
        if (page.draftAfterId) {
            page.draftPrefix = type.prefix;
            return;
        }
        const target = page.activeBlockId;
        const name = textTypeName(target);
        if (name && name !== type.label && page.commitActiveEdit())
            turnInto(target, type.prefix, caret);
    }
    // Commands for the palette, for the block that has the caret now. Open typing must be committed before.
    function commands(): var {
        const list = [];
        const add = (group, label, symbol, shortcut, run) => list.push({
                group,
                label,
                symbol,
                shortcut,
                run
            });
        const model = controller.model;
        if (page.markdownEditing) {
            const target = page.activeBlockId;
            const caret = Window.activeFocusItem?.cursorPosition ?? -1;
            const current = target && !page.hasRange ? textTypeName(target) : "";
            if (current)
                textTypes.forEach((type, index) => {
                    if (type.label !== current)
                        add(qsTr("Turn into"), type.label, type.symbol, index < typeKeys ? "Ctrl+" + index : "", () => turnInto(target, type.prefix, caret));
                });
            const table = page.openTable;
            const column = table?.editColumn ?? -1;
            for (const option of table ? alignments : [])
                if (table.alignment(column) !== option.value)
                    add(qsTr("Column"), option.label, option.symbol, "", () => table.align(column, option.value));
            insertTarget = target;
            for (const entry of blockEntries)
                add(qsTr("Add"), entry.label, entry.symbol, "", () => addBlock(entry));
        }
        if (page.visible && page.count) {
            const group = qsTr("Block");
            const target = page.activeBlockId;
            add(group, qsTr("Select previous block"), "arrow-up", page.previousBlockShortcut, () => page.selectAdjacentBlock(-1));
            add(group, qsTr("Select next block"), "arrow-down", page.nextBlockShortcut, () => page.selectAdjacentBlock(1));
            if (target && !page.hasRange) {
                add(group, qsTr("Copy block source"), "copy", "", () => page.copyBlock(target));
                if (page.blockMoveTarget(target, -1) >= 0)
                    add(group, qsTr("Move block up"), "arrow-up", "", () => page.moveBlockBy(target, -1));
                if (page.blockMoveTarget(target, 1) >= 0)
                    add(group, qsTr("Move block down"), "arrow-down", "", () => page.moveBlockBy(target, 1));
            }
        }
        const group = qsTr("Document");
        if (!nativeDocument && !model.diagnostic)
            add(group, qsTr("Export…"), "export", "", () => doc.chooseExport());
        if (!nativeDocument && controller.spellingAvailable && !model.diagnostic)
            add(group, qsTr("Check spelling…"), "text-aa", "", () => doc.chooseSpelling());
        if (controller.archiveAvailable) {
            if (!nativeDocument && controller.path && controller.archiveDocumentPath())
                add(group, qsTr("Package project ZIP…"), "export", "", () => doc.choosePackage(false));
            add(group, qsTr("Unpack project ZIP…"), "folder-open", "", () => doc.choosePackage(true));
        }
        // The keys that StandardKey gives the shortcuts of the window.
        const windows = Qt.platform.os === "windows";
        if (model.canUndo && !model.hasDrafts)
            add(group, qsTr("Undo"), "arrow-u-up-left", "Ctrl+Z", () => model.undo());
        if (model.canRedo && !model.hasDrafts)
            add(group, qsTr("Redo"), "arrow-u-up-right", windows ? "Ctrl+Y" : "Ctrl+Shift+Z", () => model.redo());
        if (controller.path) {
            add(group, qsTr("Save"), "floppy-disk", "Ctrl+S", () => controller.save());
            add(group, qsTr("Save As…"), "floppy-disk", windows ? "" : "Ctrl+Shift+S", () => saveAsRequested());
            add(group, qsTr("Reload"), "arrow-clockwise", "Ctrl+R", () => reloadRequested());
        }
        return list;
    }
    readonly property var alignments: [
        {
            label: qsTr("Align left"),
            symbol: "text-align-left",
            value: Text.AlignLeft
        },
        {
            label: qsTr("Align center"),
            symbol: "text-align-center",
            value: Text.AlignHCenter
        },
        {
            label: qsTr("Align right"),
            symbol: "text-align-right",
            value: Text.AlignRight
        }
    ]
    function chooseSpelling(): void {
        if (!nativeDocument && controller.spellingAvailable && commitActiveEdit())
            spellingDialog.begin();
    }
    function choosePackage(unpack: bool): void {
        if (controller.archiveAvailable && (unpack || (!nativeDocument && controller.archiveDocumentPath() && commitActiveEdit())))
            packageDialog.begin(unpack);
    }
    function chooseExport(): void {
        if (nativeDocument || !commitActiveEdit())
            return;
        exportDialog.appearance = {
            width: Math.round(doc.width),
            dark: theme.dark,
            seed: String(theme.seedColor),
            scheme: theme.scheme,
            textOffset: textOffset,
            textFace: textFace,
            textWidth: textWidth,
            language: Qt.uiLanguage,
            kanbanBorder: kanbanRegistration.showColumnBorder,
            kanbanProgress: kanbanRegistration.showProgress
        };
        exportDialog.begin();
    }
    function openInsertMenu(target: string, button: Item, fromDraft: bool): void {
        if (nativeDocument)
            return;
        if (!fromDraft && !page.commitActiveEdit())
            return;
        insertTarget = target;
        insertMenu.fromDraft = fromDraft;
        page.commandMenuActive = fromDraft;
        commandSearch.clear();
        insertMenu.current = 0;
        const at = button.mapToItem(doc, 0, button.height);
        insertMenu.x = Math.max(0, Math.min(at.x, doc.width - insertMenu.width));
        insertMenu.y = Math.max(0, at.y + insertMenu.height <= doc.height ? at.y : at.y - button.height - insertMenu.height);
        insertMenu.open();
    }
    Connections {
        target: doc.controller
        function onActiveAgentSessionChanged(): void {
            annotation.close();
            doc.revealedAnchor = null;
        }
        function onModelChanged(): void {
            doc.storyboardDocumentMode = false;
            doc.storyboardSlot = null;
            annotation.close();
            localComments.close();
            doc.revealedAnchor = null;
            page.cancelDrag();
            page.clearSelection();
            page.activeBlockId = "";
            page.positionViewAtBeginning();
            doc.editing = false;
        }
    }
    // The toolbar opens with the first caret in the page. It stays open until Done or Escape,
    // so a click in another panel does not move it.
    property bool editing: false
    // The note of a question and the caption of an image take no tools for text.
    readonly property bool typing: page.activeFocus && Window.activeFocusItem?.cursorPosition !== undefined && !Window.activeFocusItem.plainField
    onTypingChanged: if (typing)
        editing = true

    // One row like a unified title bar: document menu and conversation toggle.
    // The window registers titleControls as clickable inside its draggable title band.
    readonly property list<Item> titleControls: [docMenuButton, chatToggle]
    RowLayout {
        id: titleRow
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 18 + doc.leadingInset
        anchors.rightMargin: 8
        height: doc.visualExport ? 0 : 44
        visible: !doc.visualExport
        spacing: 4
        Text {
            objectName: "documentFile"
            Layout.fillWidth: true
            text: doc.controller.path.split("/").pop()
            textFormat: Text.PlainText
            elide: Text.ElideMiddle
            font: doc.theme.uiFont
            color: doc.theme.surfaceVariantForeground
        }
        SK.Menu {
            id: docMenu
            width: 208
            background: RaisedSurface {}
            DesktopMenuItem {
                theme: doc.theme
                objectName: "newFromTemplateAction"
                symbol: "file-plus"
                text: qsTr("New from template…")
                onTriggered: doc.templateRequested()
            }
            DesktopMenuItem {
                theme: doc.theme
                objectName: "showLocalCommentsAction"
                visible: !doc.nativeDocument
                symbol: "chat-circle-text"
                text: qsTr("Local comments")
                onTriggered: localComments.showFor("", false)
            }
            DesktopMenuItem {
                theme: doc.theme
                objectName: "undoDocumentAction"
                symbol: "arrow-u-up-left"
                text: qsTr("Undo")
                enabled: doc.controller.model.canUndo && !doc.controller.model.hasDrafts
                onTriggered: doc.controller.model.undo()
            }
            DesktopMenuItem {
                theme: doc.theme
                symbol: "arrow-u-up-right"
                text: qsTr("Redo")
                enabled: doc.controller.model.canRedo && !doc.controller.model.hasDrafts
                onTriggered: doc.controller.model.redo()
            }
            DesktopMenuItem {
                theme: doc.theme
                symbol: "floppy-disk"
                text: qsTr("Save")
                enabled: !!doc.controller.path || doc.controller.model.dirty
                onTriggered: {
                    if (!doc.commitActiveEdit())
                        return;
                    if (doc.controller.path)
                        doc.controller.save();
                    else
                        doc.saveAsRequested();
                }
            }
            DesktopMenuItem {
                theme: doc.theme
                symbol: "floppy-disk"
                text: qsTr("Save As…")
                enabled: !!doc.controller.path || doc.controller.model.dirty
                onTriggered: doc.saveAsRequested()
            }
            DesktopMenuItem {
                theme: doc.theme
                objectName: "exportAction"
                visible: !doc.nativeDocument
                symbol: "export"
                text: qsTr("Export…")
                enabled: !doc.controller.model.diagnostic
                onTriggered: doc.chooseExport()
            }
            DesktopMenuItem {
                theme: doc.theme
                objectName: "spellingAction"
                symbol: "text-aa"
                text: qsTr("Check spelling…")
                visible: !doc.nativeDocument && doc.controller.spellingAvailable
                height: visible ? implicitHeight : 0
                enabled: !doc.controller.model.diagnostic
                onTriggered: doc.chooseSpelling()
            }
            DesktopMenuItem {
                theme: doc.theme
                objectName: "packageAction"
                symbol: "export"
                text: qsTr("Package project ZIP…")
                visible: !doc.nativeDocument && doc.controller.archiveAvailable
                height: visible ? implicitHeight : 0
                enabled: !!doc.controller.path && !!doc.controller.archiveDocumentPath()
                onTriggered: doc.choosePackage(false)
            }
            DesktopMenuItem {
                theme: doc.theme
                objectName: "unpackAction"
                symbol: "folder-open"
                text: qsTr("Unpack project ZIP…")
                visible: doc.controller.archiveAvailable
                height: visible ? implicitHeight : 0
                onTriggered: doc.choosePackage(true)
            }
            DesktopMenuItem {
                theme: doc.theme
                symbol: "arrow-clockwise"
                text: qsTr("Reload")
                enabled: !!doc.controller.path
                onTriggered: doc.reloadRequested()
            }
        }
        EditorTool {
            id: docMenuButton
            objectName: "openDocumentMenu"
            symbol: "dots-three-bold"
            iconSize: 20
            hint: qsTr("Document actions")
            onClicked: docMenu.popup(docMenuButton, width - docMenu.width, height + 4)
        }
        EditorTool {
            id: chatToggle
            objectName: "toggleConversation"
            // The open conversation has its own button to close it.
            visible: !doc.nativeDocument && !doc.conversationOpen
            symbol: "sidebar-simple-mirrored"
            hint: qsTr("Show conversation")
            onClicked: doc.toggleConversation()
        }
    }
    Column {
        id: nativeHeader
        objectName: "nativeDocumentMode"
        anchors.top: titleRow.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: doc.pad
        anchors.rightMargin: doc.pad
        topPadding: 14
        bottomPadding: 16
        spacing: 8
        visible: doc.nativeDocument
        height: visible ? implicitHeight : 0

        RowLayout {
            width: nativeHeader.width
            spacing: 12
            Text {
                text: qsTr("Native block document")
                textFormat: Text.PlainText
                color: doc.theme.surfaceForeground
                font: doc.headingFace(18, 620)
                Layout.fillWidth: true
                elide: Text.ElideRight
            }
            Text {
                text: qsTr("V1 · %1 blocks").arg(doc.blocks.rowCount())
                textFormat: Text.PlainText
                color: doc.theme.primary
                font: doc.theme.uiStrongFont
            }
        }
        Text {
            width: parent.width
            text: qsTr("Edit supported block properties directly. Unsupported blocks retain their original JSON.")
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: doc.theme.surfaceVariantForeground
            font: doc.theme.uiFont
        }
        Rectangle {
            width: parent.width
            height: 1
            color: doc.theme.outlineVariant
        }
    }
    Item {
        id: storyboardHeader
        objectName: "storyboardWorkspaceHeader"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: titleRow.bottom
        visible: !!doc.storyboardBlockId
        height: visible ? 60 : 0

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 17
            anchors.rightMargin: 17
            anchors.bottomMargin: 11
            spacing: 7

            WorkspaceTab {
                text: doc.width >= 560 ? qsTr("Document") : ""
                Accessible.name: qsTr("Document")
                symbol: "file-text"
                objectName: "storyDocumentTab"
                chosen: doc.storyboardDocumentMode
                onClicked: doc.chooseStoryboardMode("document")
            }
            WorkspaceTab {
                text: doc.width >= 560 ? qsTr("Graph") : ""
                Accessible.name: qsTr("Graph")
                symbol: "tree-structure"
                objectName: "storyGraphTab"
                chosen: doc.storyboardWorkspaceActive && !doc.storyboardEditor?.timelineVisible
                onClicked: doc.chooseStoryboardMode("graph")
            }
            WorkspaceTab {
                text: doc.width >= 560 ? qsTr("Timeline") : ""
                Accessible.name: qsTr("Timeline")
                symbol: "list-bullets"
                objectName: "storyTimelineTab"
                chosen: doc.storyboardWorkspaceActive && !!doc.storyboardEditor?.timelineVisible
                onClicked: doc.chooseStoryboardMode("timeline")
            }
            Item {
                Layout.fillWidth: true
            }
            WorkspaceTab {
                text: doc.storyboardEditor?.storyboard.busy ? qsTr("Cancel render") : doc.width >= 560 ? qsTr("Render preview") : qsTr("Render")
                Accessible.name: doc.storyboardEditor?.storyboard.busy ? qsTr("Cancel render") : qsTr("Render preview")
                symbol: doc.storyboardEditor?.storyboard.busy ? "x" : "play"
                emphasized: true
                objectName: "storyRenderPreview"
                enabled: !!doc.storyboardEditor && (doc.storyboardEditor.storyboard.canRender || doc.storyboardEditor.storyboard.busy)
                onClicked: doc.storyboardEditor.requestRender()
            }
            WorkspaceTab {
                text: doc.width >= 870 ? qsTr("Export MP4") : ""
                Accessible.name: qsTr("Export MP4")
                symbol: "export"
                objectName: "storyExport"
                enabled: !!doc.storyboardEditor?.storyboard.canRender && !doc.storyboardEditor.storyboard.busy
                onClicked: doc.storyboardEditor.requestExport()
            }
        }
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: doc.theme.outlineVariant
        }
    }

    component WorkspaceTab: SK.Button {
        id: tab
        required property string symbol
        property bool chosen: false
        property bool emphasized: false
        implicitHeight: 40
        implicitWidth: tabRow.implicitWidth + 24
        leftPadding: 12
        rightPadding: 12
        topPadding: 0
        bottomPadding: 0
        hoverEnabled: true
        Accessible.selected: chosen
        SK.StyleVariation.variations: ["square", "buttonSmall", "ghostNeutral"]
        background: Rectangle {
            radius: doc.theme.radiusSmall
            color: tab.emphasized ? doc.theme.primaryContainer : tab.chosen ? doc.theme.accentTint : tab.hovered ? doc.theme.hover : "transparent"
            border.width: tab.visualFocus ? 1 : 0
            border.color: doc.theme.primary
        }
        contentItem: RowLayout {
            id: tabRow
            spacing: 8
            DesktopGlyph {
                size: 18
                symbol: tab.symbol
                color: tab.emphasized ? doc.theme.primaryContainerForeground : tab.chosen ? doc.theme.accentTintForeground : doc.theme.bodyForeground
            }
            Text {
                text: tab.text
                visible: !!text
                font: tab.emphasized || tab.chosen ? doc.theme.uiStrongFont : doc.theme.uiFont
                color: tab.emphasized ? doc.theme.primaryContainerForeground : doc.theme.surfaceForeground
            }
        }
    }

    // The Loader's QObject ownership stays with the host; only its visual parent changes.
    // No model is recreated when toggling Document / Graph / Timeline.
    Item {
        id: storyboardDock
        objectName: "storyboardWorkspace"
        anchors.fill: parent
        anchors.topMargin: titleRow.height + storyboardHeader.height
        visible: doc.storyboardWorkspaceActive
        z: 2
    }
    Loader {
        id: hostedStoryboard
        parent: doc.storyboardWorkspaceActive ? storyboardDock : doc.storyboardSlot ?? storyboardDock
        anchors.fill: parent
        active: !doc.visualExport && doc.controller.storyboardAvailable && (doc.hasHostedStoryboard || !!doc.storyboardBlockId)
        source: active ? "DesktopStoryboardView.qml" : ""
        Binding {
            target: hostedStoryboard.item
            property: "hostSession"
            value: doc.storyboardBlockId ? page.session : null
            when: hostedStoryboard.item !== null
        }
        Binding {
            target: hostedStoryboard.item
            property: "hostTheme"
            value: workspaceViewTheme
            when: hostedStoryboard.item !== null
        }
        Binding {
            target: hostedStoryboard.item
            property: "hostBlockId"
            value: doc.storyboardBlockId
            when: hostedStoryboard.item !== null
        }
        Binding {
            target: hostedStoryboard.item
            property: "documentPath"
            value: doc.controller.path
            when: hostedStoryboard.item !== null
        }
        Binding {
            target: hostedStoryboard.item
            property: "workspaceMode"
            value: doc.storyboardWorkspaceActive
            when: hostedStoryboard.item !== null
        }
        Binding {
            target: hostedStoryboard.item
            property: "externalControls"
            value: true
            when: hostedStoryboard.item !== null
        }
    }

    // Tools never take focus, so the block editor keeps its cursor and selection.
    component EditorTool: DesktopTool {
        theme: doc.theme
        focusPolicy: Qt.NoFocus
    }
    // Beside the column whose head was clicked. The caret stays in the cell.
    SK.Popup {
        id: columnMenu
        parent: doc
        width: 168
        height: columnRows.implicitHeight + 8
        leftPadding: 4
        rightPadding: 4
        topPadding: 4
        bottomPadding: 4
        focus: false
        closePolicy: SK.Popup.CloseOnPressOutside
        property Editor.DocumentTable table: null
        property int column: -1
        function show(target: Editor.DocumentTable, area: rect): void {
            table = target;
            column = target.menuColumn;
            const at = target.mapToItem(doc, area.x, area.y);
            const right = at.x + area.width + 4;
            const last = right + width > target.mapToItem(doc, target.width, 0).x;
            x = Math.max(8, Math.min(last ? at.x - width - 4 : right, doc.width - width - 8));
            y = Math.max(8, Math.min(at.y + 3, doc.height - height - 8));
            open();
        }
        onAboutToHide: if (table)
            table.menuColumn = -1
        background: RaisedSurface {}
        contentItem: Column {
            id: columnRows
            Repeater {
                model: doc.alignments.length
                delegate: MenuRow {
                    required property int index
                    readonly property var modelData: doc.alignments[index]
                    readonly property bool chosen: !!columnMenu.table && (columnMenu.table.source, columnMenu.table.alignment(columnMenu.column)) === modelData.value
                    objectName: "alignColumn_" + modelData.value
                    width: columnRows.width
                    theme: doc.theme
                    symbol: modelData.symbol
                    text: modelData.label
                    trailing: chosen ? "check" : ""
                    Accessible.checkable: true
                    Accessible.checked: chosen
                    onClicked: {
                        columnMenu.close();
                        columnMenu.table.align(columnMenu.column, modelData.value);
                    }
                }
            }
        }
    }
    // Takes no focus, so the caret stays in the block that changes.
    SK.Popup {
        id: typesMenu
        parent: doc
        width: 220
        height: types.implicitHeight + 8
        leftPadding: 4
        rightPadding: 4
        topPadding: 4
        bottomPadding: 4
        focus: false
        closePolicy: SK.Popup.CloseOnPressOutside
        // Headings change the block with the caret; lists add a block below the active one.
        property bool lists: false
        property string current
        function show(tool: Item, showLists: bool): void {
            lists = showLists;
            x = Math.min(tool.mapToItem(doc, 0, 0).x, doc.width - width - 8);
            open();
        }
        y: toolbar.y - height - 12
        onAboutToShow: current = lists ? "" : page.draftAfterId ? (doc.textTypes.find(type => type.prefix === page.draftPrefix)?.label ?? "") : page.activeBlockId ? doc.textTypeName(page.activeBlockId) : ""
        background: RaisedSurface {}
        contentItem: Column {
            id: types
            readonly property var entries: typesMenu.lists ? doc.textTypes.filter(type => ["- ", "1. "].includes(type.prefix)) : doc.textTypes.slice(0, doc.typeKeys)
            Repeater {
                model: types.entries.length
                delegate: TypeRow {
                    required property int index
                    modelData: types.entries[index] ?? doc.textTypes[0]
                    objectName: "textType_" + index
                    width: types.width
                    height: 34
                    keys: typesMenu.lists ? "" : doc.typeKeyName(index)
                    highlighted: modelData.label === typesMenu.current
                    onClicked: {
                        typesMenu.close();
                        if (typesMenu.lists)
                            doc.insertBlock(modelData.prefix + qsTr("Item"));
                        else
                            doc.chooseType(modelData);
                    }
                }
            }
        }
    }
    // A block type or insert command.
    component TypeRow: MenuRow {
        required property var modelData
        // Headings look like what they turn into.
        readonly property int level: ["text-h-three", "text-h-two", "text-h-one"].indexOf(modelData.symbol) + 1
        theme: doc.theme
        text: modelData.label
        symbol: modelData.symbol
        labelFont: doc.theme.face([13, 14, 16, 18][level], level ? 600 : 450)
    }
    component RaisedSurface: RaisedCard {
        theme: doc.theme
    }
    SK.Popup {
        id: insertMenu
        parent: doc
        width: Math.min(280, doc.width)
        height: Math.min(440, doc.height, 38 + topPadding + bottomPadding + actions.length * rowHeight + new Set(actions.map(item => item.group)).size * headingHeight)
        leftPadding: 4
        rightPadding: 4
        topPadding: 4
        bottomPadding: 4
        readonly property int rowHeight: 32
        readonly property int headingHeight: 28
        background: RaisedSurface {}
        focus: true
        closePolicy: SK.Popup.CloseOnEscape | SK.Popup.CloseOnPressOutside
        property bool fromDraft: false
        property int current: 0
        readonly property var actions: {
            const turn = qsTr("Turn into");
            const add = qsTr("Insert below");
            const entries = [];
            if (fromDraft || doc.textTypeName(doc.insertTarget))
                entries.push(...doc.textTypes.map((type, index) => Object.assign({
                        group: turn,
                        keys: doc.typeKeyName(index)
                    }, type)));
            entries.push({
                id: "insertParagraph",
                label: qsTr("Paragraph"),
                symbol: "text-t",
                group: add,
                markdown: qsTr("Text")
            }, ...doc.blockEntries.map(entry => Object.assign({
                    group: add
                }, entry)));
            // An empty line most likely becomes another type; text most likely gets a block below it.
            if (!fromDraft && doc.blocks.block(doc.insertTarget).content) {
                const firstInsert = entries.findIndex(item => item.group === add);
                entries.push(...entries.splice(0, firstInsert));
            }
            const query = commandSearch.text.trim().toLowerCase();
            return entries.filter(item => item.label.toLowerCase().includes(query));
        }
        function run(entry): void {
            if (!entry)
                return;
            if (entry.prefix !== undefined) {
                if (fromDraft) {
                    page.draftPrefix = entry.prefix;
                } else {
                    doc.turnInto(doc.insertTarget, entry.prefix);
                }
            } else {
                if (fromDraft) {
                    fromDraft = false;
                    page.closeDraft();
                }
                doc.addBlock(entry);
            }
            close();
        }
        onOpened: commandSearch.forceActiveFocus()
        onClosed: {
            page.commandMenuActive = false;
            if (fromDraft && page.draftAfterId)
                page.restoreDraftFocus(page.draftAfterId);
        }
        contentItem: ColumnLayout {
            spacing: 0
            QuietField {
                id: commandSearch
                objectName: "blockCommandSearch"
                Layout.fillWidth: true
                Layout.preferredHeight: 34
                Layout.bottomMargin: 4
                leftPadding: 10
                rightPadding: 10
                background: Rectangle {
                    radius: 8
                    color: doc.theme.surfaceContainerHigh
                }
                placeholderText: qsTr("Enter a type…")
                onTextChanged: {
                    insertMenu.current = 0;
                    commands.positionViewAtBeginning();
                }
                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Up || event.key === Qt.Key_Down) {
                        const count = insertMenu.actions.length;
                        if (count) {
                            insertMenu.current = (insertMenu.current + count + (event.key === Qt.Key_Up ? -1 : 1)) % count;
                            commands.positionViewAtIndex(insertMenu.current, ListView.Contain);
                        }
                        event.accepted = true;
                    } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                        insertMenu.run(insertMenu.actions[insertMenu.current]);
                        event.accepted = true;
                    }
                }
            }
            ListView {
                id: commands
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: insertMenu.actions
                section.property: "group"
                boundsBehavior: Flickable.StopAtBounds
                section.delegate: Text {
                    required property string section
                    height: insertMenu.headingHeight
                    leftPadding: 8
                    verticalAlignment: Text.AlignVCenter
                    font: doc.theme.smallFont
                    color: doc.theme.surfaceVariantForeground
                    text: section
                }
                delegate: TypeRow {
                    required property int index
                    objectName: modelData.id || ""
                    width: ListView.view.width
                    height: insertMenu.rowHeight
                    keys: modelData.keys ?? ""
                    highlighted: insertMenu.current === index
                    onClicked: insertMenu.run(modelData)
                }
            }
        }
    }
    Editor.ViewTheme {
        id: workspaceViewTheme
        dark: doc.theme.dark
        fontFamily: doc.storyboardBlockId ? doc.theme.fontFamily : page.bodyFont.family
        codeFamily: page.codeFont.family
        radius: doc.theme.radiusMedium
        radiusSmall: doc.theme.radiusSmall
        radiusExtraSmall: doc.theme.radiusExtraSmall
        surfaceCanvas: doc.theme.surfaceContainerLow
        surfaceContainer: doc.theme.surfaceContainerHigh
        surfaceRaised: doc.theme.surfaceContainerHighest
        outlineSubtle: doc.theme.outlineVariant
        contentPrimary: doc.theme.surfaceForeground
        contentBody: doc.theme.bodyForeground
        contentSecondary: doc.theme.surfaceVariantForeground
        connector: doc.theme.outline
        actionPrimary: doc.theme.primary
        actionForeground: doc.theme.primaryForeground
        actionContainer: doc.theme.secondaryContainer
        actionContent: doc.theme.secondaryContainerForeground
        currentContainer: doc.theme.accentTint
        currentContent: doc.theme.accentTintForeground
        selectionContainer: doc.theme.primaryContainer
        selectionContent: doc.theme.primaryContainerForeground
        statusSuccess: doc.theme.primary
        statusSuccessContainer: doc.theme.accentTint
        statusSuccessContent: doc.theme.accentTintForeground
        statusActiveContainer: doc.theme.tertiaryContainer
        statusActiveContent: doc.theme.tertiaryContainerForeground
        statusWarning: doc.theme.error
        // The error text sits on it, so it stays a surface.
        statusWarningContainer: doc.theme.surfaceContainerHighest
        syntaxPalette: doc.syntaxPalette
        // The one place where a button of a view meets the names of the style.
        buttonPrimary: ["square", "buttonSmall", "filled"]
        buttonNormal: ["square", "buttonSmall", "filledTonal"]
        // Not "square" yet: the add button of the board keeps the look it had.
        buttonQuiet: ["buttonSmall", "ghost"]
        // Icons, menus and tooltips of the views are those of the app.
        card: Component {
            RaisedCard {
                theme: doc.theme
            }
        }
        tip: Component {
            DesktopTip {
                theme: doc.theme
            }
        }
        icon: Component {
            DesktopGlyph {
                symbol: parent?.symbol ?? ""
                size: parent?.size ?? 18
                color: parent?.color ?? "transparent"
            }
        }
    }
    Loader {
        id: linkPreviewRegistration
        readonly property Editor.ViewBlock registration: item as Editor.ViewBlock
        active: !doc.visualExport && doc.controller.linkPreviewAvailable
        source: active ? "qrc:/qt/qml/Foluma/LinkPreview/LinkPreviewBlock.qml" : ""
    }
    Plan.PlanDocumentView {
        id: page
        objectName: "documentScroll"
        visualExport: doc.visualExport
        onBlockCommandsRequested: (target, anchor) => doc.openInsertMenu(target, anchor, !!page.draftAfterId)
        typeName: doc.prefixName
        anchors.fill: parent
        anchors.topMargin: titleRow.height + storyboardHeader.height + nativeHeader.height
        visible: !doc.storyboardWorkspaceActive
        topMargin: doc.nativeDocument ? 12 : 29
        bottomMargin: doc.visualExport ? 12 : 0
        sourceModel: doc.controller.model
        onSelectTask: taskId => doc.navigate(taskId)
        onLinkRequested: target => doc.controller.requestLink(target)
        contentInset: doc.nativeDocument ? doc.pad : doc.pad - 64 + 30
        trailingInset: doc.pad
        gutterWidth: doc.nativeDocument ? 0 : 64
        viewTheme: workspaceViewTheme
        bottomInset: toolbar.visible ? toolbar.height + toolbar.anchors.bottomMargin * 2 : 0
        onEditingEnded: doc.editing = false
        bodyFont: doc.theme.face(doc.bodySize, 450, doc.textFamily || doc.theme.fontFamily)
        // Each level is smaller than the one above and larger than the text, at every text size.
        titleFont: doc.headingFace(doc.width >= 570 ? 18 : 13, 620)
        headingFont: doc.headingFace(3, 600)
        subheadingFont: doc.headingFace(1, 600)
        additionalViews: linkPreviewRegistration.registration ? [linkPreviewRegistration.registration] : []
        views: [
            Milestone.MilestoneBlock {},
            Editor.ViewBlock {
                documentType: ""
                type: "attachment"
                title: qsTr("Attachment")
                view: Component {
                    DesktopAttachmentCard {
                        controller: doc.controller
                        theme: doc.theme
                    }
                }
            },
            Kanban.KanbanBlock {
                id: kanbanRegistration
                host: page
                showColumnBorder: doc.visualExport ? !!doc.visualSettings.kanbanBorder : false
                showProgress: doc.visualExport ? !!doc.visualSettings.kanbanProgress : false
                actionSpacing: doc.theme.spacingUnit
                commentCounts: doc.localCommentCounts.sections
                commentTask: doc.visualExport ? null : (taskId, scenePoint) => doc.openSectionComments(taskId, scenePoint)
            },
            Plan.PlanMapBlock {
                host: page
            },
            Flow.FlowBlock {
                host: page
                reducedMotion: doc.reducedMotion
                commentCounts: doc.localCommentCounts.sections
                commentStep: (stepId, scenePoint) => doc.openSectionComments(stepId, scenePoint)
                suggestions: {
                    const review = doc.controller.review;
                    return review.messages.filter(message => message.fromAgent && message.status === "pending").map(message => ({
                                id: message.id,
                                changes: (review.proposal(message.id).changes ?? []).map(change => ({
                                            step: doc.blocks.block(change.blockId).taskId || "",
                                            before: change.before,
                                            after: change.after
                                        }))
                            })).filter(suggestion => suggestion.changes.some(change => change.step));
                }
                onSuggestionDecided: (id, accepted) => accepted ? doc.controller.review.accept(id, "") : doc.controller.review.reject(id)
                onLinkRequested: target => doc.controller.requestLink(target)
            },
            Editor.ViewBlock {
                documentType: ""
                type: "foluma-storyboard"
                title: qsTr("Qraft storyboard")
                view: Component {
                    Item {
                        id: storyboard
                        property Editor.DocumentBlock block: null
                        readonly property bool standalone: !!block && doc.storyboardIdFor(block.view.session) === block.blockId
                        readonly property Editor.BlockExtensionView body: inlineView.item as Editor.BlockExtensionView
                        readonly property real firstLineCenter: body?.firstLineCenter ?? 16
                        readonly property Item editor: null
                        height: standalone ? (doc.storyboardWorkspaceActive ? 48 : hostedStoryboard.item?.implicitHeight ?? 48) : body?.implicitHeight ?? 0

                        function registerSlot(): void {
                            if (standalone)
                                doc.storyboardSlot = storyboard;
                            else if (doc.storyboardSlot === storyboard)
                                doc.storyboardSlot = null;
                        }
                        onStandaloneChanged: Qt.callLater(registerSlot)
                        Component.onCompleted: Qt.callLater(registerSlot)
                        Component.onDestruction: if (doc.storyboardSlot === storyboard)
                            doc.storyboardSlot = null

                        Loader {
                            id: inlineView
                            anchors.fill: parent
                            // Evaluate against the block's actual session here. The host's bindings
                            // may not have caught up after model reload yet.
                            asynchronous: true
                            active: !doc.visualExport && doc.controller.storyboardAvailable && storyboard.block !== null && doc.storyboardIdFor(storyboard.block.view.session) !== storyboard.block.blockId
                            source: active ? "DesktopStoryboardView.qml" : ""
                        }
                        Binding {
                            target: storyboard.body
                            property: "block"
                            value: storyboard.block
                            when: storyboard.body !== null
                        }
                        Binding {
                            target: storyboard.body
                            property: "documentPath"
                            value: doc.controller.path
                            when: storyboard.body !== null
                        }
                    }
                }
            },
            Question.QuestionBlock {
                id: questionBlock
                host: page
                onLinkRequested: target => doc.controller.requestLink(target)
            }
        ]
        markerFont: doc.theme.uiStrongFont
        codeFont.family: "Menlo"
        codeFont.pixelSize: doc.bodySize - 2
        hasImageToPaste: () => !doc.nativeDocument && doc.controller.hasClipboardImage()
        pasteImage: (after, beforeText, afterText) => {
            const markdown = doc.controller.importClipboardImage();
            if (!markdown)
                return false;
            // One document edit keeps both text fragments and the image in one undo step.
            if (beforeText !== undefined && afterText !== undefined)
                return doc.blocks.setContent(after, beforeText + "\n\n" + markdown + "\n\n" + afterText, doc.controller.model.revision);
            return !!page.insertAfter(after, markdown);
        }
        acceptsImage: url => !doc.nativeDocument && !!doc.controller.path && doc.controller.isImageFile(url)
        onImagesDropped: (urls, index) => {
            // Above the first block: insert after it, then move up into its place.
            let after = index > 0 ? doc.blocks.idAt(index - 1) : doc.blocks.idAt(0);
            for (const url of urls) {
                const markdown = doc.controller.importImage(url);
                const created = markdown ? page.insertAfter(after, markdown) : "";
                if (!created)
                    return;
                if (index === 0 && after && after === doc.blocks.idAt(0))
                    doc.blocks.move(created, after, doc.controller.model.revision);
                after = created;
            }
        }
        imageSize: url => doc.controller.imageSize(url)
        resolveImage: markdown => {
            const found = doc.controller.localTaskImages(markdown, doc.controller.path);
            return found.length ? found[0] : "";
        }
        localCommentCounts: doc.localCommentCounts.blocks
        onLocalCommentsRequested: blockId => localComments.showFor(blockId, false)
        noteCounts: {
            const counts = {};
            for (const message of doc.controller.review.messages) {
                const id = message.anchor.blockId;
                if (id && message.anchor.quote)
                    counts[id] = (counts[id] || 0) + 1;
            }
            return counts;
        }
        SK.ScrollBar.vertical: SK.ScrollBar {
            visible: !doc.visualExport
        }
        onColumnMenuRequested: (table, area) => columnMenu.show(table, area)
        onContentYChanged: columnMenu.close()
        onAnnotateRequested: (anchor, scenePoint) => {
            const where = doc.mapFromItem(null, scenePoint.x, scenePoint.y);
            annotation.showAt(anchor, where, where.y + 24);
        }
        imageTools: Component {
            Rectangle {
                id: imageBar
                property Editor.DocumentBlock block
                objectName: "imageToolbar"
                width: tools.implicitWidth + 8
                height: tools.implicitHeight + 8
                radius: 12
                color: doc.theme.popup
                border.color: doc.theme.outlineVariant
                function layout(width: int, align: string): void {
                    doc.blocks.setImageLayout(block.blockId, width, align, doc.controller.model.revision);
                }
                Row {
                    id: tools
                    anchors.centerIn: parent
                    spacing: 2
                    Repeater {
                        model: ["left", "center", "right"]
                        delegate: EditorTool {
                            required property int index
                            required property string modelData
                            objectName: "imageAlign_" + modelData
                            symbol: "text-align-" + modelData
                            hint: [qsTr("Align left"), qsTr("Center"), qsTr("Align right")][index]
                            active: !!imageBar.block && imageBar.block.imageAlign === modelData
                            onClicked: imageBar.layout(imageBar.block.imageWidth, modelData)
                        }
                    }
                    EditorTool {
                        objectName: "imageCaptionTool"
                        symbol: "subtitles"
                        hint: qsTr("Caption")
                        onClicked: imageBar.block.editCaption()
                    }
                    EditorTool {
                        objectName: "imageResetSize"
                        symbol: "corners-out"
                        hint: qsTr("Original size")
                        enabled: !!imageBar.block && imageBar.block.imageWidth > 0
                        onClicked: imageBar.layout(0, imageBar.block.imageAlign)
                    }
                    EditorTool {
                        objectName: "imageDelete"
                        symbol: "trash"
                        hint: qsTr("Remove image")
                        onClicked: doc.blocks.remove([imageBar.block.blockId], doc.controller.model.revision)
                    }
                }
            }
        }
        headingTools: Component {
            TaskHeadingTools {
                model: doc.controller.model
                theme: doc.theme
            }
        }
        isDone: taskId => (doc.controller.model.revision, doc.controller.model.task(taskId).status === "done")
        headingMark: Component {
            TaskStatusButton {
                model: doc.controller.model
                theme: doc.theme
            }
        }
        checkBox: Component {
            SK.CheckBox {
                id: check
                property Editor.DocumentBlock block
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
                property Editor.DocumentBlock block
                readonly property string blockId: block ? block.blockId : ""
                readonly property bool onDraft: !!block && block.onDraft
                x: 4
                spacing: 2
                DesktopTool {
                    id: addButton
                    theme: doc.theme
                    objectName: "addBlock_" + gutterRow.blockId
                    size: 24
                    symbol: "plus"
                    ink: doc.theme.surfaceVariantForeground
                    hint: gutterRow.onDraft ? qsTr("Choose a block type") : qsTr("Add block below")
                    // The unsaved line closes when it loses the focus.
                    focusPolicy: gutterRow.onDraft ? Qt.NoFocus : Qt.StrongFocus
                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.NoButton
                        cursorShape: Qt.PointingHandCursor
                    }
                    onClicked: {
                        if (!gutterRow.onDraft)
                            page.activeBlockId = gutterRow.blockId;
                        doc.openInsertMenu(gutterRow.blockId, addButton, gutterRow.onDraft);
                    }
                }
                Item {
                    id: handle
                    objectName: "blockGrip_" + gutterRow.blockId
                    // An unsaved line is no block yet, so there is nothing to move.
                    visible: !gutterRow.onDraft
                    width: 24
                    height: 24
                    Accessible.name: qsTr("Drag to move block")
                    DesktopGlyph {
                        anchors.centerIn: parent
                        symbol: "dots-six-vertical-bold"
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
        footer: doc.visualExport || doc.nativeDocument ? null : documentFooterComponent
        Component {
            id: documentFooterComponent
            Column {
                id: documentFooter
                x: doc.pad
                width: page.width - doc.pad * 2
                topPadding: 28
                bottomPadding: Math.max(47, page.bottomInset)
                spacing: 16

                // The blank end of the document is an insertion target, not the previous editor.
                TapHandler {
                    enabled: doc.blocks.editable
                    onTapped: point => {
                        if (documentFooter.childAt(point.position.x, point.position.y))
                            return;
                        documentFooter.forceActiveFocus(Qt.MouseFocusReason);
                        page.clearRange();
                        page.clearSelection();
                        page.activeBlockId = page.count > 0 ? doc.blocks.idAt(page.count - 1) : "";
                    }
                }

                // An empty document has no block with a + beside it and no line to type / in.
                DesktopTool {
                    objectName: "appendBlock"
                    theme: doc.theme
                    visible: doc.blocks.editable && page.count === 0
                    symbol: "plus"
                    text: qsTr("Add block")
                    onClicked: doc.openInsertMenu("", this, false)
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
                            dark: doc.theme.dark
                            syntaxPalette: doc.syntaxPalette
                            onLinkRequested: target => doc.controller.requestLink(target)
                        }
                    }
                }
                DesktopButton {
                    id: openFile
                    key: true
                    visible: !doc.controller.path
                    symbol: "folder-open"
                    text: qsTr("Open Markdown file…")
                    onClicked: doc.openRequested()
                }
            }
        }
    }
    FileDialog {
        id: attachmentChooser
        property Editor.DocumentSession document: null
        property string expectedRevision
        property string targetBlock
        property string documentPath
        objectName: "attachmentChooser"
        title: qsTr("Choose a file inside the document folder")
        onAccepted: {
            if (document !== doc.controller.model.document || expectedRevision !== String(doc.controller.model.revision) || documentPath !== doc.controller.path) {
                doc.notice(qsTr("The document changed. Select the attachment again."));
                return;
            }
            const markdown = doc.controller.attachmentMarkdown(selectedFile);
            if (markdown)
                page.insertAfter(targetBlock, markdown);
        }
    }
    DesktopSpellingDialog {
        id: spellingDialog
        controller: doc.controller
        theme: doc.theme
        onSelectBlock: blockId => page.selectBlock(blockId)
    }
    DesktopPackageDialog {
        id: packageDialog
        controller: doc.controller
        theme: doc.theme
        onNotice: message => doc.notice(message)
    }
    DesktopExportDialog {
        id: exportDialog
        controller: doc.controller
        theme: doc.theme
        onExported: format => doc.notice(qsTr("%1 exported").arg(format))
    }
    FileDialog {
        id: imageChooser
        title: qsTr("Choose a local image")
        nameFilters: [qsTr("Images (*.png *.jpg *.jpeg *.webp *.gif *.svg)")]
        onAccepted: {
            const markdown = doc.controller.imageMarkdown(selectedFile);
            if (markdown)
                doc.insertBlock(markdown);
        }
    }
    PointHandler {
        id: pointer
        acceptedButtons: Qt.LeftButton
    }
    // Tools for the selected text, shown once the pointer is released: above the text, or below it at the top.
    RaisedSurface {
        id: selectionBar
        z: 1
        objectName: "selectionBar"
        readonly property var anchor: page.selection
        readonly property real textTop: page.y + (anchor.y || 0) - page.contentY
        readonly property bool formats: page.markdownEditing
        // A link and a block type belong to one block; the other formats also work across blocks.
        readonly property bool oneBlock: formats && !anchor.endBlockId
        readonly property string typeName: oneBlock && anchor.blockId ? (doc.blocks.count, doc.controller.model.revision, doc.textTypeName(anchor.blockId)) : ""
        function toggle(format: string): void {
            page.formatRequested(format, "");
        }
        // While a link is typed, its field takes the place of the tools.
        property bool linking: false
        property Item editor
        function startLink(): void {
            editor = doc.Window.activeFocusItem;
            linkField.clear();
            linking = true;
            linkField.forceActiveFocus();
        }
        function endLink(url: string): void {
            if (url.trim())
                page.formatRequested("link", url);
            linking = false;
            editor?.forceActiveFocus();
        }
        onVisibleChanged: if (!visible)
            linking = false
        x: Math.max(8, Math.min(page.x + (anchor.x || 0) - page.contentX, doc.width - width - 12))
        y: textTop - height - 6 >= page.y ? textTop - height - 6 : page.y + (anchor.bottom ?? (anchor.y || 0) + 32) - page.contentY + 6
        visible: !annotation.visible && !pointer.active && !!anchor.quote && textTop > page.y - 24 && textTop < page.y + page.height
        width: (linking ? linkRow : selectionTools).implicitWidth + 12
        height: selectionTools.implicitHeight + 8
        // Presses between the tools stay here instead of moving the caret below.
        MouseArea {
            anchors.fill: parent
        }
        RowLayout {
            id: selectionTools
            anchors.centerIn: parent
            visible: !selectionBar.linking
            spacing: 1
            SK.ComboBox {
                id: typeTool
                objectName: "selectionType"
                visible: !!selectionBar.typeName
                Layout.preferredWidth: 150
                SK.StyleVariation.variations: ["comboBoxExtraSmall"]
                font: doc.theme.uiStrongFont
                model: doc.textTypes
                textRole: "label"
                currentIndex: doc.textTypes.findIndex(type => type.label === selectionBar.typeName)
                Accessible.name: qsTr("Turn into")
                onActivated: index => doc.turnInto(selectionBar.anchor.blockId, doc.textTypes[index].prefix)
            }
            SelectionDivider {
                visible: typeTool.visible
            }
            FormatTool {
                objectName: "selectionBold"
                format: "**"
                symbol: "text-b-bold"
                hint: qsTr("Bold")
                shortcut: "Ctrl+B"
            }
            FormatTool {
                objectName: "selectionItalic"
                format: "*"
                symbol: "text-italic"
                hint: qsTr("Italic")
                shortcut: "Ctrl+I"
            }
            FormatTool {
                objectName: "selectionStrikethrough"
                format: "~~"
                symbol: "text-strikethrough"
                hint: qsTr("Strikethrough")
                shortcut: "Ctrl+Shift+X"
            }
            FormatTool {
                objectName: "selectionCode"
                format: "`"
                symbol: "code"
                hint: qsTr("Inline code")
                shortcut: "Ctrl+E"
            }
            FormatTool {
                id: linkTool
                objectName: "selectionLink"
                format: "link"
                visible: selectionBar.oneBlock
                symbol: "link"
                hint: active ? qsTr("Remove link") : qsTr("Add link")
                onClicked: {
                    if (active)
                        selectionBar.toggle(format);
                    else
                        selectionBar.startLink();
                }
            }
            SelectionDivider {
                visible: selectionBar.formats
            }
            EditorTool {
                objectName: "addNote"
                symbol: "chat-circle-text"
                text: qsTr("Add note")
                shortcut: "Ctrl+Alt+M"
                onClicked: doc.requestNote()
            }
            EditorTool {
                objectName: "addLocalComment"
                visible: selectionBar.oneBlock
                symbol: "note-pencil"
                hint: qsTr("Add local comment")
                onClicked: doc.startLocalComment()
            }
        }
        RowLayout {
            id: linkRow
            anchors.centerIn: parent
            visible: selectionBar.linking
            spacing: 4
            DesktopGlyph {
                Layout.leftMargin: 8
                symbol: "link"
                size: 20
                color: doc.theme.surfaceVariantForeground
            }
            QuietField {
                id: linkField
                objectName: "selectionLinkUrl"
                Layout.preferredWidth: 280
                Layout.preferredHeight: 28
                placeholderText: qsTr("Paste a link")
                Accessible.name: qsTr("Link address")
                onAccepted: selectionBar.endLink(text)
                Keys.onEscapePressed: selectionBar.endLink("")
            }
            EditorTool {
                symbol: "check"
                hint: qsTr("Add link")
                enabled: !!linkField.text.trim()
                onClicked: selectionBar.endLink(linkField.text)
            }
            EditorTool {
                symbol: "x"
                hint: qsTr("Cancel")
                onClicked: selectionBar.endLink("")
            }
        }
    }
    // A one-line field for small surfaces: no outline and no floating label.
    component QuietField: SK.TextField {
        SK.StyleVariation.variations: ["textFieldFilledExtraSmall"]
        background: Item {}
        font: doc.theme.uiFont
        color: doc.theme.surfaceForeground
        placeholderTextColor: doc.theme.surfaceVariantForeground
        leftPadding: 4
        rightPadding: 4
        topPadding: 0
        bottomPadding: 0
        verticalAlignment: TextInput.AlignVCenter
    }
    component SelectionDivider: Rectangle {
        Layout.preferredWidth: 1
        Layout.preferredHeight: 20
        Layout.leftMargin: 4
        Layout.rightMargin: 4
        color: doc.theme.outlineVariant
    }
    component FormatTool: EditorTool {
        id: formatTool
        property string format
        active: page.selectionFormats.includes(format)
        visible: selectionBar.formats
        Accessible.checkable: true
        Accessible.checked: active
        onClicked: if (format !== "link")
            selectionBar.toggle(format)
        Shortcut {
            sequence: formatTool.shortcut
            enabled: !!formatTool.shortcut && selectionBar.visible && selectionBar.formats && !selectionBar.linking
            onActivated: selectionBar.toggle(formatTool.format)
        }
    }
    AnnotationPopup {
        id: annotation
        parent: doc
        review: doc.controller.review
        theme: doc.theme
        saveLocal: (anchor, message) => doc.controller.addLocalComment(anchor, message)
        localError: doc.controller.error
        onSavedLocally: doc.notice(qsTr("Local comment saved"))
        onQueued: doc.noteQueued()
        // The selection only marked the passage while the note card was open.
        onClosed: page.clearSelection()
    }
    LocalCommentsPopup {
        id: localComments
        parent: doc.commentLayer
        controller: doc.controller
        theme: doc.theme
        onJumpRequested: anchor => doc.revealQuote(anchor)
        onAddRequested: (sectionId, scenePoint) => doc.addSectionComment(sectionId, scenePoint)
    }
    // Space above the lower edge that the toolbar covers, for messages that must stay above it.
    readonly property real toolbarSpace: page.bottomInset
    // Text fades out below the toolbar instead of running under it.
    Rectangle {
        visible: toolbar.visible
        anchors.left: page.left
        anchors.right: page.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 12
        height: 96
        radius: 12
        gradient: Gradient {
            GradientStop {
                position: 0
                color: Qt.alpha(doc.theme.surface, 0)
            }
            GradientStop {
                position: 0.62
                color: doc.theme.surface
            }
        }
    }
    // Answers to the questions of the document wait here, so they go to the agent together. The pen of the
    // toolbar stands at the left end; while writing the toolbar needs the row.
    RaisedCard {
        id: answers
        objectName: "answersBar"
        readonly property Question.QuestionModel questions: questionBlock.questions
        // An agent that still works on a request takes no new one, and an edit would cancel that request.
        readonly property bool busy: doc.controller.review.agentBusy
        // An answer ends the writing, so its row is in view.
        Connections {
            target: answers.questions
            function onQuestionsChanged(): void {
                if (answers.questions.ready.length && !doc.typing)
                    doc.editing = false;
            }
        }
        readonly property bool connected: busy || doc.controller.review.agentReady
        function report(): string {
            return questions.ready.map(item => [item.title, item.answer, item.note ? qsTr("Note: %1").arg(item.note) : ""].filter(line => line).join("\n")).join("\n\n");
        }
        function send(): void {
            if (!page.commitActiveEdit())
                return;
            const text = report();
            // The mark is an edit, and an edit ends open requests: it goes first.
            if (!text || !questions.markSent())
                return;
            if (!connected) {
                page.copyText(text);
                doc.notice(qsTr("Answers copied"));
            } else if (doc.controller.review.sendText(text)) {
                doc.notice(qsTr("Answers sent"));
            } else {
                doc.controller.model.undo();
                doc.notice(doc.controller.review.conversationError);
            }
        }
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 12
        theme: doc.theme
        visible: toolbar.visible && !doc.editing && questions.ready.length > 0
        width: answersRow.x + answersRow.implicitWidth + 8
        height: 48
        MouseArea {
            anchors.fill: parent
        }
        RowLayout {
            id: answersRow
            x: 56
            height: parent.height
            spacing: 16
            Text {
                objectName: "answersCount"
                text: qsTr("%1 of %2 answered").arg(answers.questions.ready.length).arg(answers.questions.open)
                font: doc.theme.uiFont
                color: doc.theme.surfaceForeground
            }
            DesktopButton {
                objectName: "answersSend"
                key: true
                enabled: !answers.busy
                text: answers.connected ? qsTr("Send to agent") : qsTr("Copy answers")
                onClicked: answers.send()
            }
        }
    }
    EditorToolbar {
        id: toolbar
        objectName: "editorToolbar"
        anchors.horizontalCenter: parent.horizontalCenter
        // Puts the pen, which is in the middle of the toolbar, 4 px inside the bar of answers.
        anchors.horizontalCenterOffset: answers.visible ? 24 - answers.width / 2 : 0
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 16
        visible: !doc.visualExport && page.markdownEditing && !doc.storyboardWorkspaceActive
        theme: doc.theme
        reducedMotion: doc.reducedMotion
        editing: doc.editing
        canUndo: (doc.controller.model.canUndo || page.hasOpenTyping) && !doc.controller.model.hasDrafts
        canRedo: doc.controller.model.canRedo && !doc.controller.model.hasDrafts
        blockEntries: doc.blockEntries
        headingKeys: doc.typeKeyName(0) + "-" + (doc.typeKeys - 1)
        onEditRequested: doc.editing = true
        onDoneRequested: {
            if (!page.commitActiveEdit())
                return;
            page.forceActiveFocus(Qt.OtherFocusReason);
            doc.editing = false;
        }
        // Open typing becomes one step first, so Undo takes it back.
        onUndoRequested: {
            if (page.commitActiveEdit())
                doc.controller.model.undo();
        }
        onRedoRequested: doc.controller.model.redo()
        onChecklistRequested: page.insertAfter(page.activeBlockId, "- [ ] " + qsTr("Task"))
        onHeadingsRequested: typesMenu.show(toolbar, false)
        onListsRequested: tool => {
            doc.insertTarget = page.activeBlockId;
            typesMenu.show(tool, true);
        }
        onMenuAboutToOpen: doc.insertTarget = page.activeBlockId
        onInsertRequested: entry => doc.addBlock(entry)
    }
    // This menu has no focus, so it cannot see Escape itself.
    Shortcut {
        sequence: "Escape"
        enabled: typesMenu.visible || columnMenu.visible
        onActivated: {
            typesMenu.close();
            columnMenu.close();
        }
    }
    Instantiator {
        model: doc.typeKeys
        delegate: Shortcut {
            required property int index
            sequence: "Ctrl+" + index
            enabled: page.markdownEditing && page.activeFocus && !page.hasRange
            onActivated: doc.turnCaretBlockInto(doc.textTypes[index])
        }
    }
    Shortcut {
        sequence: "Ctrl+Alt+M"
        enabled: selectionBar.visible
        onActivated: doc.requestNote()
    }
}
