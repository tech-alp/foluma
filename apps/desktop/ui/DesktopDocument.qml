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
    required property bool conversationOpen
    readonly property Editor.DocumentBlocks blocks: controller.model.blocks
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
    readonly property bool isPlan: controller.model.editable
    readonly property string activeTask: page.activeBlockId ? (blocks.block(page.activeBlockId).taskId || "") : ""
    readonly property var activeBlock: ({
            blockId: page.activeBlockId
        })
    property var revealedAnchor: null
    // Block that the + menu inserts after; empty appends at the end.
    property string insertTarget
    readonly property int pad: Math.max(width >= 620 ? 43 : 25, narrowPage ? (width - 720) / 2 : 0)
    // Chosen in the document menu and kept by the window: "sans", "serif" or "mono", and a page of easy line length.
    property string textFace: "sans"
    property bool narrowPage: false
    property bool reducedMotion: false
    readonly property string textFamily: {
        const wanted = {
            serif: ["Georgia", "Noto Serif", "DejaVu Serif", "Times New Roman"],
            mono: ["Menlo", "Cascadia Mono", "Consolas", "Noto Sans Mono", "DejaVu Sans Mono"]
        }[textFace];
        if (!wanted)
            return "";
        const installed = Qt.fontFamilies();
        return wanted.find(family => installed.includes(family)) ?? (textFace === "mono" ? "monospace" : "serif");
    }
    function inTextFace(base: font): font {
        return textFamily ? Qt.font({
            family: textFamily,
            pixelSize: base.pixelSize,
            weight: base.weight,
            letterSpacing: base.letterSpacing
        }) : base;
    }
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
    // Blocks that typing cannot make, for insertTarget.
    readonly property var blockEntries: {
        const entries = [];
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
        const session = page.session;
        if (session.blockId && !(blocks.block(insertTarget).taskId || "")) {
            for (const view of page.views) {
                if (view.documentType === session.documentType && !controller.model.source.includes("{{" + view.type + " "))
                    entries.push({
                        label: view.title,
                        symbol: view.type === "kanban" ? "view_kanban" : "account_tree",
                        markdown: '{{' + view.type + ' source="' + session.blockId + '"}}\n{{/' + view.type + '}}'
                    });
            }
        } else if (session.documentType === "markdown" && !controller.model.diagnostic) {
            entries.push({
                label: qsTr("New plan"),
                symbol: "account_tree",
                plan: true
            });
        }
        return entries;
    }
    function addBlock(entry: var): void {
        if (entry.image)
            imageChooser.open();
        else
            insertBlock(entry.plan ? controller.newPlanMarkdown() : entry.markdown);
    }
    // Task and step sections use level 2, so other headings start one level lower in their documents.
    readonly property bool hasSections: !!page.session.blockId
    // Block types that text can turn into.
    readonly property var textTypes: [
        {
            label: qsTr("Body text"),
            symbol: "notes",
            prefix: ""
        },
        {
            label: qsTr("Title"),
            symbol: "format_h1",
            prefix: "# "
        },
        {
            label: qsTr("Heading"),
            symbol: "format_h2",
            prefix: hasSections ? "### " : "## "
        },
        {
            label: qsTr("Subheading"),
            symbol: "format_h3",
            prefix: hasSections ? "#### " : "### "
        },
        {
            label: qsTr("To-do list"),
            symbol: "check_box",
            prefix: "- [ ] "
        },
        {
            label: qsTr("Bulleted list"),
            symbol: "format_list_bulleted",
            prefix: "- "
        },
        {
            label: qsTr("Numbered list"),
            symbol: "format_list_numbered",
            prefix: "1. "
        },
        {
            label: qsTr("Quote"),
            symbol: "format_quote",
            prefix: "> "
        }
    ]
    // Name of a block's type in textTypes, or empty when it cannot turn into another one.
    function textTypeName(id: string): string {
        const data = blocks.block(id);
        const prefix = {
            paragraph: "",
            check: "- [ ] ",
            heading: "#".repeat(data.level) + " "
        }[data.blockType];
        return prefix === undefined ? "" : prefixName(prefix);
    }
    function prefixName(prefix: string): string {
        return textTypes.find(type => type.prefix === prefix)?.label ?? qsTr("Heading");
    }
    function turnInto(target: string, prefix: string, caret = -1): void {
        const content = blocks.block(target).content;
        const row = blocks.indexOf(target);
        if (!prefix && !content) {
            // Markdown has no empty paragraph: the empty line takes the place of the block.
            if (row > 0 && blocks.remove([target], controller.model.revision))
                page.draftAfterId = blocks.idAt(row - 1);
            return;
        }
        // A block gets a new id with its new type.
        if (blocks.replaceRange(target, prefix + content, [], controller.model.revision))
            page.focusTextAt(blocks.idAt(row), caret);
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
        if (blocks.editable) {
            const target = page.activeBlockId;
            const caret = Window.activeFocusItem?.cursorPosition ?? -1;
            const current = target && !page.hasRange ? textTypeName(target) : "";
            if (current)
                textTypes.forEach((type, index) => {
                    if (type.label !== current)
                        add(qsTr("Turn into"), type.label, type.symbol, index < typeKeys ? "Ctrl+" + index : "", () => turnInto(target, type.prefix, caret));
                });
            insertTarget = target;
            for (const entry of blockEntries)
                add(qsTr("Add"), entry.label, entry.symbol, "", () => addBlock(entry));
        }
        const group = qsTr("Document");
        // The keys that StandardKey gives the shortcuts of the window.
        const windows = Qt.platform.os === "windows";
        if (model.canUndo && !model.hasDrafts)
            add(group, qsTr("Undo"), "undo", "Ctrl+Z", () => model.undo());
        if (model.canRedo && !model.hasDrafts)
            add(group, qsTr("Redo"), "redo", windows ? "Ctrl+Y" : "Ctrl+Shift+Z", () => model.redo());
        if (controller.path) {
            add(group, qsTr("Save"), "save", "Ctrl+S", () => controller.save());
            add(group, qsTr("Save As…"), "save_as", windows ? "" : "Ctrl+Shift+S", () => saveAsRequested());
            add(group, qsTr("Reload"), "refresh", "Ctrl+R", () => reloadRequested());
        }
        return list;
    }
    function openInsertMenu(target: string, button: Item, fromDraft: bool): void {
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
            annotation.close();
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
    readonly property bool typing: page.activeFocus && Window.activeFocusItem?.cursorPosition !== undefined
    onTypingChanged: if (typing)
        editing = true

    // One row like a unified title bar: document menu and conversation toggle.
    // The window registers titleControls as clickable inside its draggable title band.
    readonly property list<Item> titleControls: [docMenuButton, chatToggle]
    RowLayout {
        id: titleRow
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.leftMargin: 9 + doc.leadingInset
        anchors.rightMargin: 9
        height: 48
        spacing: 8
        Item {
            Layout.fillWidth: true
        }
        SK.Menu {
            id: docMenu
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
            SK.MenuSeparator {}
            FaceItem {
                face: "sans"
                text: qsTr("Sans serif")
            }
            FaceItem {
                face: "serif"
                text: qsTr("Serif")
            }
            FaceItem {
                face: "mono"
                text: qsTr("Monospaced")
            }
            SK.MenuSeparator {}
            SK.MenuItem {
                objectName: "narrowPage"
                text: qsTr("Narrow page")
                checkable: true
                checked: doc.narrowPage
                onTriggered: doc.narrowPage = checked
            }
        }
        EditorTool {
            id: docMenuButton
            objectName: "openDocumentMenu"
            symbol: "more_horiz"
            hint: qsTr("Document actions")
            onClicked: docMenu.popup(docMenuButton, width - docMenu.implicitWidth, height)
        }
        EditorTool {
            id: chatToggle
            objectName: "toggleConversation"
            symbol: "chat"
            active: doc.conversationOpen
            hint: doc.conversationOpen ? qsTr("Hide conversation") : qsTr("Show conversation")
            onClicked: doc.toggleConversation()
        }
    }
    component FaceItem: SK.MenuItem {
        id: faceItem
        required property string face
        objectName: "textFace_" + face
        checkable: true
        checked: doc.textFace === face
        // One face is always chosen; a click must not clear it.
        onTriggered: {
            doc.textFace = face;
            checked = Qt.binding(() => doc.textFace === faceItem.face);
        }
    }
    // Tools never take focus, so the block editor keeps its cursor and selection.
    component EditorTool: DesktopTool {
        id: editorTool
        property bool active: false
        focusPolicy: Qt.NoFocus
        SK.StyleVariation.variations: ["square", "iconExtraSmall", "iconStandard"]
        // Drawn here: StyleKit shows a changed variation list only after the next theme change (Qt 6.12).
        Rectangle {
            z: -1
            anchors.centerIn: parent
            width: editorTool.background.width
            height: editorTool.background.height
            radius: doc.theme.radiusSmall
            color: doc.theme.secondaryContainer
            visible: editorTool.active
        }
    }
    // Takes no focus, so the caret stays in the block that changes.
    SK.Popup {
        id: typesMenu
        parent: doc
        width: 260
        height: types.implicitHeight + 16
        leftPadding: 8
        rightPadding: 8
        topPadding: 8
        bottomPadding: 8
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
            Repeater {
                model: typesMenu.lists ? doc.textTypes.filter(type => ["- ", "1. "].includes(type.prefix)) : doc.textTypes.slice(0, doc.typeKeys)
                delegate: TypeRow {
                    required property int index
                    objectName: "textType_" + index
                    width: types.width
                    height: 40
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
    // A block type or insert command: symbol, name and shortcut.
    component TypeRow: SK.ItemDelegate {
        id: command
        required property var modelData
        property string keys
        text: modelData.label
        focusPolicy: Qt.NoFocus
        leftPadding: 12
        rightPadding: 12
        background: Rectangle {
            radius: 8
            color: command.highlighted ? doc.theme.secondaryContainer : command.hovered ? doc.theme.surfaceContainerHigh : "transparent"
        }
        contentItem: RowLayout {
            spacing: 12
            DesktopGlyph {
                symbol: command.modelData.symbol
                size: 20
                color: command.highlighted ? doc.theme.secondaryContainerForeground : doc.theme.surfaceVariantForeground
            }
            Text {
                // Headings look like what they turn into.
                readonly property int level: ["format_h3", "format_h2", "format_h1"].indexOf(command.modelData.symbol) + 1
                Layout.fillWidth: true
                text: command.text
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.family: doc.theme.bodyLarge.family
                font.pixelSize: [15, 16, 19, 22][level]
                font.weight: level ? Font.DemiBold : Font.Normal
                color: command.highlighted ? doc.theme.secondaryContainerForeground : doc.theme.surfaceForeground
            }
            Text {
                visible: !!text
                text: command.keys
                font: doc.theme.labelMedium
                color: command.highlighted ? doc.theme.secondaryContainerForeground : doc.theme.surfaceVariantForeground
            }
        }
    }
    component RaisedSurface: Rectangle {
        color: selectionBar.color
        radius: doc.theme.radiusMedium
        border.color: doc.theme.outlineVariant
        RectangularShadow {
            z: -1
            anchors.fill: parent
            radius: parent.radius
            blur: 24
            offset.y: 8
            color: Qt.rgba(0, 0, 0, 0.3)
        }
    }
    SK.Popup {
        id: insertMenu
        parent: doc
        width: Math.min(280, doc.width)
        height: Math.min(440, doc.height, 48 + topPadding + bottomPadding + actions.length * rowHeight + new Set(actions.map(item => item.group)).size * headingHeight)
        leftPadding: 8
        rightPadding: 8
        topPadding: 8
        bottomPadding: 8
        readonly property int rowHeight: 40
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
                symbol: "notes",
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
                Layout.preferredHeight: 40
                Layout.bottomMargin: 8
                leftPadding: 12
                rightPadding: 12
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
                    leftPadding: 12
                    verticalAlignment: Text.AlignVCenter
                    font: doc.theme.labelMedium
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
    Plan.PlanDocumentView {
        id: page
        objectName: "documentScroll"
        onBlockCommandsRequested: (target, anchor) => doc.openInsertMenu(target, anchor, !!page.draftAfterId)
        typeName: doc.prefixName
        anchors.fill: parent
        anchors.topMargin: titleRow.height
        topMargin: 29
        sourceModel: doc.controller.model
        onSelectTask: taskId => doc.navigate(taskId)
        onLinkRequested: target => doc.controller.requestLink(target)
        contentInset: doc.pad - 64 + 30
        gutterWidth: 64
        dark: doc.theme.dark
        codeBackground: doc.theme.surfaceContainerHigh
        syntaxPalette: doc.syntaxPalette
        foreground: doc.theme.surfaceForeground
        muted: doc.theme.surfaceVariantForeground
        accent: doc.theme.primary
        ruleColor: doc.theme.outlineVariant
        selectionColor: doc.theme.secondaryContainer
        selectedTextColor: doc.theme.secondaryContainerForeground
        highlightColor: doc.theme.secondaryContainer
        bottomInset: toolbar.visible ? toolbar.height + toolbar.anchors.bottomMargin * 2 : 0
        onEditingEnded: doc.editing = false
        bodyFont.family: doc.textFamily || Application.font.family
        bodyFont.pixelSize: doc.bodySize
        bodyFont.letterSpacing: 0.18
        titleFont: doc.inTextFace(doc.theme.headlineMedium)
        headingFont: doc.inTextFace(doc.theme.headlineSmall)
        subheadingFont: doc.inTextFace(doc.theme.titleMedium)
        views: [
            Kanban.KanbanBlock {
                host: page
                actionSpacing: doc.theme.spacingUnit
                columnSurface: doc.theme.surfaceContainerLow
            },
            Plan.PlanMapBlock {
                host: page
                mapTheme: Plan.PlanMapPalette {
                    fontFamily: doc.theme.bodyMedium.family
                    surfaceCanvas: doc.theme.surfaceContainerLow
                    surfaceContainer: doc.theme.surfaceContainerHigh
                    surfaceRaised: doc.theme.surfaceContainerHighest
                    outlineSubtle: doc.theme.outlineVariant
                    contentPrimary: doc.theme.surfaceForeground
                    contentSecondary: doc.theme.surfaceVariantForeground
                    actionPrimary: doc.theme.primary
                    actionForeground: doc.theme.primaryForeground
                    actionContent: doc.theme.secondaryContainerForeground
                    actionContainer: doc.theme.secondaryContainer
                    statusSuccess: doc.theme.tertiary
                    statusSuccessContent: doc.theme.tertiaryContainerForeground
                    statusSuccessContainer: doc.theme.tertiaryContainer
                    statusWarning: doc.theme.error
                    // The error text sits on it, so it stays a surface.
                    statusWarningContainer: doc.theme.surfaceContainerHighest
                    connector: doc.theme.outline
                }
            },
            Flow.FlowBlock {
                host: page
                reducedMotion: doc.reducedMotion
                onLinkRequested: target => doc.controller.requestLink(target)
                colors: Flow.FlowPalette {
                    canvas: doc.theme.surfaceContainerLow
                    card: doc.theme.surfaceContainerHighest
                    outline: doc.theme.outlineVariant
                    text: doc.theme.surfaceForeground
                    mutedText: doc.theme.surfaceVariantForeground
                    connector: doc.theme.outline
                    active: doc.theme.primary
                    activeText: doc.theme.primaryForeground
                    activeCard: doc.theme.primaryContainer
                    activeCardText: doc.theme.primaryContainerForeground
                    hover: doc.theme.surfaceContainerHigh
                }
            }
        ]
        markerFont: doc.theme.labelLarge
        codeFont.family: "Menlo"
        codeFont.pixelSize: doc.bodySize - 2
        hasImageToPaste: () => doc.controller.hasClipboardImage()
        pasteImage: (after, beforeText, afterText) => {
            const markdown = doc.controller.importClipboardImage();
            if (!markdown)
                return false;
            // One document edit keeps both text fragments and the image in one undo step.
            if (beforeText !== undefined && afterText !== undefined)
                return doc.blocks.setContent(after, beforeText + "\n\n" + markdown + "\n\n" + afterText, doc.controller.model.revision);
            return !!page.insertAfter(after, markdown);
        }
        acceptsImage: url => !!doc.controller.path && doc.controller.isImageFile(url)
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
        imageTools: Component {
            Rectangle {
                id: imageBar
                property Editor.DocumentBlock block
                objectName: "imageToolbar"
                width: tools.implicitWidth + 8
                height: tools.implicitHeight + 8
                radius: doc.theme.radiusMedium
                color: doc.theme.surfaceContainerHigh
                border.color: doc.theme.outlineVariant
                function layout(width: int, align: string): void {
                    doc.blocks.setImageLayout(block.blockId, width, align, doc.controller.model.revision);
                }
                Row {
                    id: tools
                    anchors.centerIn: parent
                    spacing: 2
                    Repeater {
                        model: [
                            {
                                align: "left",
                                symbol: "format_align_left",
                                hint: qsTr("Align left")
                            },
                            {
                                align: "center",
                                symbol: "format_align_center",
                                hint: qsTr("Center")
                            },
                            {
                                align: "right",
                                symbol: "format_align_right",
                                hint: qsTr("Align right")
                            }
                        ]
                        delegate: EditorTool {
                            required property var modelData
                            objectName: "imageAlign_" + modelData.align
                            symbol: modelData.symbol
                            hint: modelData.hint
                            highlighted: !!imageBar.block && imageBar.block.imageAlign === modelData.align
                            onClicked: imageBar.layout(imageBar.block.imageWidth, modelData.align)
                        }
                    }
                    EditorTool {
                        objectName: "imageResetSize"
                        symbol: "fit_screen"
                        hint: qsTr("Original size")
                        enabled: !!imageBar.block && imageBar.block.imageWidth > 0
                        onClicked: imageBar.layout(0, imageBar.block.imageAlign)
                    }
                    EditorTool {
                        objectName: "imageDelete"
                        symbol: "delete"
                        hint: qsTr("Remove image")
                        onClicked: doc.blocks.remove([imageBar.block.blockId], doc.controller.model.revision)
                    }
                }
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
                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.NoButton
                        cursorShape: Qt.PointingHandCursor
                    }
                    onClicked: {
                        page.activeBlockId = gutterRow.blockId;
                        doc.openInsertMenu(gutterRow.blockId, addButton, false);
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
                        font: doc.inTextFace(doc.width >= 720 ? doc.theme.displayLarge : doc.theme.headlineMedium)
                        wrapMode: Text.Wrap
                        color: doc.theme.surfaceForeground
                    }
                }
            }
        }
        footer: Column {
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
                visible: doc.blocks.editable && page.count === 0
                symbol: "add"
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
    Rectangle {
        id: selectionBar
        objectName: "selectionBar"
        readonly property var anchor: page.selection
        readonly property real textTop: page.y + (anchor.y || 0) - page.contentY
        readonly property bool formats: doc.blocks.editable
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
        radius: doc.theme.radiusMedium
        color: doc.theme.dark ? doc.theme.surfaceContainerHighest : doc.theme.surfaceContainerLowest
        border.color: doc.theme.outlineVariant
        RectangularShadow {
            z: -1
            anchors.fill: parent
            radius: parent.radius
            blur: 24
            offset.y: 8
            color: Qt.rgba(0, 0, 0, 0.3)
        }
        // Presses between the tools stay here instead of moving the caret below.
        MouseArea {
            anchors.fill: parent
        }
        RowLayout {
            id: selectionTools
            anchors.centerIn: parent
            visible: !selectionBar.linking
            spacing: 1
            // A closed combobox leaves a StyleKit reader behind, and the next engine in the process
            // crashes on it (Qt 6.12; only tests open a second one). So it is made only when shown.
            Loader {
                id: typeTool
                visible: !!selectionBar.typeName
                property bool used: false
                active: used
                onVisibleChanged: if (visible)
                    used = true
                Layout.preferredWidth: 150
                sourceComponent: SK.ComboBox {
                    objectName: "selectionType"
                    SK.StyleVariation.variations: ["comboBoxExtraSmall"]
                    // Set here because StyleKit gives a control created later the wrong font until the theme changes.
                    font: doc.theme.labelLarge
                    model: doc.textTypes
                    textRole: "label"
                    currentIndex: doc.textTypes.findIndex(type => type.label === selectionBar.typeName)
                    Accessible.name: qsTr("Turn into")
                    onActivated: index => doc.turnInto(selectionBar.anchor.blockId, doc.textTypes[index].prefix)
                }
            }
            SelectionDivider {
                visible: typeTool.visible
            }
            FormatTool {
                objectName: "selectionBold"
                format: "**"
                symbol: "format_bold"
                hint: qsTr("Bold")
                shortcut: "Ctrl+B"
            }
            FormatTool {
                objectName: "selectionItalic"
                format: "*"
                symbol: "format_italic"
                hint: qsTr("Italic")
                shortcut: "Ctrl+I"
            }
            FormatTool {
                objectName: "selectionStrikethrough"
                format: "~~"
                symbol: "strikethrough_s"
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
            DesktopTool {
                id: noteTool
                objectName: "addNote"
                focusPolicy: Qt.NoFocus
                SK.StyleVariation.variations: ["square", "buttonSmall", "ghost"]
                symbol: "add_comment"
                text: qsTr("Add note")
                shortcut: "Ctrl+Alt+M"
                onClicked: doc.requestNote()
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
                Layout.preferredHeight: 40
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
                symbol: "close"
                hint: qsTr("Cancel")
                onClicked: selectionBar.endLink("")
            }
        }
    }
    // A one-line field for small surfaces: no outline and no floating label.
    component QuietField: SK.TextField {
        SK.StyleVariation.variations: ["textFieldFilledExtraSmall"]
        background: Item {}
        font: doc.theme.bodyMedium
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
        onQueued: doc.noteQueued()
        // The selection only marked the passage while the note card was open.
        onClosed: page.clearSelection()
    }
    // Space above the lower edge that the toolbar covers, for messages that must stay above it.
    readonly property real toolbarSpace: page.bottomInset
    EditorToolbar {
        id: toolbar
        objectName: "editorToolbar"
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 24
        visible: doc.blocks.editable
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
        enabled: typesMenu.visible
        onActivated: typesMenu.close()
    }
    Instantiator {
        model: doc.typeKeys
        delegate: Shortcut {
            required property int index
            sequence: "Ctrl+" + index
            enabled: doc.blocks.editable && page.activeFocus && !page.hasRange
            onActivated: doc.turnCaretBlockInto(doc.textTypes[index])
        }
    }
    Shortcut {
        sequence: "Ctrl+Alt+M"
        enabled: selectionBar.visible
        onActivated: doc.requestNote()
    }
}
