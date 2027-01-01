pragma ComponentBehavior: Bound
import QtQuick
import Foluma.Text as Rich

// One ListView for the whole document. State is kept by block id, never by delegate item,
// because the view destroys delegates that scroll out.
ListView {
    id: view
    required property DocumentSession session
    property bool visualExport: false
    readonly property DocumentBlocks blocks: session.blocks
    readonly property string revision: String(session.revision)

    // The host sets the look here once; plugin views read the same object.
    property ViewTheme viewTheme: ViewTheme {}
    property bool dark: viewTheme.dark
    property color foreground: viewTheme.contentPrimary
    property color bodyForeground: viewTheme.contentBody
    property color muted: viewTheme.contentSecondary
    property color accent: viewTheme.actionPrimary
    property color ruleColor: viewTheme.outlineSubtle
    property color codeBackground: viewTheme.surfaceContainer
    // Code colours by KSyntaxHighlighting text style; see MarkdownRenderer.syntaxPalette.
    property var syntaxPalette: viewTheme.syntaxPalette
    property color selectionColor: viewTheme.actionContainer
    property color selectedTextColor: viewTheme.actionContent
    property color highlightColor: viewTheme.actionContainer
    readonly property int paragraphLineHeight: 120
    property font bodyFont
    property font titleFont
    property font headingFont
    property font subheadingFont
    property font markerFont
    property font codeFont
    property real gutterWidth: 64
    property real contentInset: 0
    property real trailingInset: contentInset
    // Built per block by the host; it gets `required property DocumentBlock block`.
    property Component gutter
    // Checklist box for "check" blocks; it gets `property DocumentBlock block` like the gutter.
    property Component checkBox
    // Control in front of a "task" heading; it gets `property DocumentBlock block` like the gutter. The
    // number of the section shows while it is not visible.
    property Component headingMark
    // Whether a section is finished; its text is muted. (taskId) => bool
    property var isDone: taskId => false
    // Text of a section stands below its heading, not below the mark.
    readonly property int sectionInset: 32
    // Controls at the end of a "task" heading; they get `property DocumentBlock block` like the gutter.
    property Component headingTools
    // Toolbar over a selected image; it gets `property DocumentBlock block` like the gutter.
    property Component imageTools
    // Image block chosen by a click; it shows a frame, resize handles and imageTools.
    property string selectedImageId
    onActiveBlockIdChanged: {
        if (activeBlockId !== selectedImageId)
            selectedImageId = "";
    }
    // Maps block markdown to a displayable local image URL; the host owns file access.
    property var resolveImage: markdown => ""
    // Natural size of a resolved image, so small images are not scaled up; an empty size means unknown.
    property var imageSize: url => Qt.size(0, 0)
    // Host check for a dragged file; true when it can be dropped as an image.
    property var acceptsImage: url => false
    property var hasImageToPaste: () => false
    property var pasteImage: (after, beforeText, afterText) => false
    // First image of a file drag over the view, shown as a preview under the pointer.
    property url imageDrag
    property var noteCounts: ({})
    property var localCommentCounts: ({})
    signal localCommentsRequested(string blockId)

    property string activeBlockId
    // Structural selection uses the caret's identity and an explicit focus target outside the delegates.
    readonly property bool hasBlockFocus: blockKeyboardTarget.activeFocus && !!activeBlockId && !hasRange && !selectedImageId
    readonly property string previousBlockShortcut: "Ctrl+Alt+Up"
    readonly property string nextBlockShortcut: "Ctrl+Alt+Down"
    onSessionChanged: blockKeyboardTarget.focus = false
    // Set by a key press and cleared by the next pointer move: a resting pointer shows no block tools while typing.
    property bool keyboardUsed: false
    HoverHandler {
        property point last
        onPointChanged: {
            if (point.scenePosition === last)
                return;
            last = point.scenePosition;
            view.keyboardUsed = false;
        }
    }
    property string draftAfterId
    property string draftText
    property string draftPrefix
    property bool commandMenuActive
    signal blockCommandsRequested(string target, Item anchor)
    // Host name for the type that a Markdown prefix such as "- " makes; shown on a line with no text yet.
    property var typeName: prefix => ""
    function emptyHint(prefix: string): string {
        return prefix ? typeName(prefix) || qsTr("Write here") : qsTr("Write, or press / for types");
    }
    // Undo can take away the block that the draft is below; the draft then moves up to the block before it.
    Connections {
        target: view.blocks
        function onRowsAboutToBeRemoved(parent: var, first: int, last: int): void {
            for (let removed = first; removed <= last; ++removed) {
                if (view.activeFocus && view.blocks.idAt(removed) === view.activeBlockId) {
                    view.lostCaretRow = removed;
                    Qt.callLater(view.restoreCaret);
                }
            }
            const row = view.blocks.indexOf(view.draftAfterId);
            if (row < first || row > last)
                return;
            // Closed before it opens again, so the old editor's loss of focus does not end the new one.
            view.draftAfterId = "";
            view.draftAfterId = view.blocks.idAt(first - 1);
        }
    }
    // An edit or undo took away the block with the caret, and nothing else gave the caret a new place: it goes
    // to the nearest text.
    property int lostCaretRow: -1
    function restoreCaret(): void {
        const from = lostCaretRow;
        lostCaretRow = -1;
        // The view lets go of removed rows only here.
        forceLayout();
        if (from < 0 || !activeFocus || hasRange || selectedImageId)
            return;
        if (hasBlockFocus) {
            if (blocks.indexOf(activeBlockId) >= 0)
                return;
            if (!selectBlock(blocks.idAt(Math.min(from, count - 1)))) {
                activeBlockId = "";
                blockKeyboardTarget.focus = false;
            }
            return;
        }
        // Written in again already, in a block or in a draft.
        if (draftAfterId || itemAtIndex(blocks.indexOf(activeBlockId))?.editing)
            return;
        const above = textRow(Math.min(from, count), -1);
        const row = above < 0 ? textRow(-1, 1) : above;
        if (row >= 0)
            moveCaret(row, above < 0 ? 1 : -1, 0, true);
    }
    // Undo can change the page above the caret and push it out of sight.
    function followCaret(): void {
        forceLayout();
        const item = itemAtIndex(blocks.indexOf(activeBlockId));
        if (item?.editing)
            showCaret(item.shownItem.item.editor);
    }
    // Takes the keyboard from the text with the caret: a focus scope would hand it back to that text.
    function takeFocus(): void {
        const item = itemAtIndex(blocks.indexOf(activeBlockId));
        if (item?.editing)
            item.releaseEditorFocus();
        blockKeyboardTarget.focus = false;
        forceActiveFocus();
    }
    // Keeps the caret of the focused editor in the part of the page that nothing covers.
    function showCaret(editor: TextEdit): void {
        const top = editor.mapToItem(view, 0, editor.cursorRectangle.y).y;
        const hidden = top + editor.cursorRectangle.height - (height - bottomInset);
        if (hidden > 0)
            contentY += Math.min(hidden, top);
        else if (top < 0)
            contentY = Math.max(originY, contentY + top);
    }
    function restoreDraftFocus(id: string): void {
        const row = blocks.indexOf(id);
        const target = row < 0 ? null : itemAtIndex(row);
        if (target)
            target.focusDraft();
    }
    function closeDraft(): string {
        const id = draftAfterId;
        if (!id)
            return "";
        const text = draftText;
        if (text.trim() && !blocks.insertAfter(id, draftPrefix + text.replace(/^\s+/, ""), session.revision))
            return "";
        draftText = "";
        draftPrefix = "";
        draftAfterId = "";
        return id;
    }
    // Makes the new row at once, so the next key press already goes to the draft.
    function openDraft(id: string): void {
        if (!id)
            return;
        draftAfterId = id;
        showRow(blocks.indexOf(id));
        forceLayout();
    }
    // Enter in the draft: saves its text and goes on below it, in the same list when it is one. On an empty
    // line it ends the list, and then adds one empty paragraph each time.
    function continueDraft(): void {
        const row = blocks.indexOf(draftAfterId);
        const list = /^\s*(?:[-*+>]|\d{1,9}[.)])\s/.test(draftPrefix + draftText);
        if (!draftText.trim()) {
            if (draftPrefix)
                draftPrefix = "";
            else
                openDraft(blocks.insertAfter(closeDraft(), "", session.revision));
            return;
        }
        if (!closeDraft())
            return;
        const id = blocks.idAt(row + 1);
        if (!list) {
            openDraft(id);
            return;
        }
        focusTextAt(id, -1);
        itemAtIndex(row + 1)?.newLine();
    }
    // Moves the caret out of the draft. Text in it is saved first, and the caret goes on from there.
    function leaveDraft(anchor: int, at: int, x: real, key: int, extend: bool): void {
        const row = blocks.indexOf(draftAfterId);
        const text = draftText;
        const direction = key === Qt.Key_Left || key === Qt.Key_Up ? -1 : 1;
        const horizontal = key === Qt.Key_Left || key === Qt.Key_Right;
        if (text.trim()) {
            if (!closeDraft())
                return;
            const id = blocks.idAt(row + 1);
            const marker = Math.max(0, blocks.block(id).content.length - text.length);
            focusTextAt(id, marker + at);
            const item = itemAtIndex(row + 1);
            item?.restoreSelection(marker + anchor, marker + at);
            item?.arrow(key, extend);
            return;
        }
        const from = direction < 0 ? row + 1 : row;
        const target = textRow(from, direction);
        if (target < 0)
            return;
        closeDraft();
        moveCaret(target, direction, x, horizontal);
        const item = itemAtIndex(target);
        if (extend && !horizontal && item)
            item.restoreSelection(item.selectionEdge(direction), item.verticalSelectionPosition(-1, direction, x));
    }
    // Arrow keys alone or with Shift; Cocoa can mark dedicated arrow keys as keypad events.
    function isArrow(event: var): bool {
        const modifiers = event.modifiers & ~Qt.KeypadModifier;
        return (modifiers === Qt.NoModifier || modifiers === Qt.ShiftModifier) && [Qt.Key_Left, Qt.Key_Right, Qt.Key_Up, Qt.Key_Down].includes(event.key);
    }
    function focusTextAt(id: string, offset: int): void {
        const row = blocks.indexOf(id);
        if (row < 0)
            return;
        showRow(row);
        forceLayout();
        const target = itemAtIndex(row);
        if (target?.shownItem.item?.editor) {
            target.focusTextOffset(offset);
            return;
        }
        // An image or an embedded view has no caret: it goes to the text above, or else below.
        const above = textRow(row, -1);
        const near = above < 0 ? textRow(row, 1) : above;
        if (near >= 0)
            moveCaret(near, above < 0 ? 1 : -1, 0, true);
    }
    // The only place to write stays, also when it is empty.
    function isOnlyText(row: int): bool {
        return textRow(row, -1) < 0 && textRow(row, 1) < 0;
    }
    function removeEmptyBlock(id: string): void {
        const row = blocks.indexOf(id);
        if (isOnlyText(row))
            return;
        // Markdown cannot start with an empty paragraph, so of two empty lines at the top the second one goes.
        const next = row === 0 ? blocks.blockAt(1) : null;
        const gone = next?.blockType === "paragraph" && !next.content ? next.blockId : id;
        if (blocks.remove([gone], session.revision))
            focusTextAt(blocks.idAt(Math.max(0, row - 1)), row > 0 ? -1 : 0);
    }
    function eraseParagraphBoundary(id: string, direction: int, whole: bool): bool {
        const row = blocks.indexOf(id);
        const other = blocks.idAt(row + direction);
        const current = blocks.block(id);
        const neighbor = blocks.block(other);
        if (current.blockType !== "paragraph")
            return false;
        if (whole) {
            const next = blocks.blockAt(1);
            // Empty lines alone are not a document: the text goes, its block stays.
            if (isOnlyText(row) || (row === 0 && next.blockType === "paragraph" && !next.content))
                return false;
            if (!blocks.remove([id], session.revision))
                return false;
            const remainingRow = Math.min(row, count - 1);
            const target = blocks.idAt(remainingRow);
            focusTextAt(target, remainingRow < row ? -1 : 0);
            return true;
        }
        if (neighbor.blockType !== "paragraph")
            return false;
        const left = direction < 0 ? neighbor : current;
        const right = direction < 0 ? current : neighbor;
        const leftId = direction < 0 ? other : id;
        const rightId = direction < 0 ? id : other;
        if (!blocks.replaceRange(leftId, left.content + right.content, [rightId], session.revision))
            return false;
        focusTextAt(blocks.idAt(direction < 0 ? row - 1 : row), left.content.length);
        return true;
    }
    property string focusBlockId
    property var selection: ({})
    property var reveal: null
    property string dragBlockId
    property int dropIndex: -1
    property point dragPoint
    // Where the block was grabbed, from its own corner, and the rows that move: a task takes its section.
    property point dragGrab
    property int dragRow: -1
    property int dragCount: 0
    property double dragRevision
    // Text selection across blocks: rows rangeStart..rangeEnd, from rendered position rangeFrom in the
    // first row to rangeTo in the last (-1 = to the end). Selection inside one block stays in its editor.
    property int rangeStart: -1
    property int rangeEnd: -1
    property int rangeFrom: 0
    property int rangeTo: -1
    readonly property bool hasRange: rangeStart >= 0 && rangeEnd > rangeStart
    // Bumped on every range change so delegates re-apply their part of the selection.
    property int rangeRevision: 0
    // Where a drag started: {row, pos} in rendered text.
    property var sweepAnchor: null

    // Every control and text of an embedded view takes its selection colours from here.
    palette.highlight: selectionColor
    palette.highlightedText: selectedTextColor
    // The host opts into typed block views. Only the registrations for this document apply.
    property list<ViewBlock> views
    // Optional modules loaded at runtime register the same typed view contract.
    property list<ViewBlock> additionalViews
    readonly property bool markdownEditing: !!session && !session.blockNative && blocks.editable
    // Existing hosts may still supply a map of block type -> Component.
    property var embeddedViews: ({})
    // Task blocks belong to a plugin, which moves a whole task section.
    // nearId is the task at the drop point, empty when there is none; down is the drag direction.
    property var moveTask: (taskId, nearId, down) => false

    readonly property var blockViews: {
        const components = Object.assign({
            "view-source": sourceView
        }, session?.blockNative ? ({}) : embeddedViews);
        for (const entry of [...views, ...additionalViews]) {
            if (entry && (!session?.blockNative || entry.supportsNativeBlocks) && (!entry.documentType || entry.documentType === session?.documentType))
                components[entry.type] = entry.view;
        }
        return components;
    }

    function blockViewFor(type: string, extensionType: string): Component {
        const component = blockViews[extensionType || type] ?? blockViews[type] ?? null;
        if (visualExport && (extensionType || component) && type !== "kanban" && type !== "attachment")
            return sourceView;
        return component;
    }

    // Snapshot worker only: all delegates must have real measured geometry, not ListView estimates.
    function visualRows(): var {
        forceLayout();
        const rows = [];
        for (let i = 0; i < count; ++i) {
            const row = itemAtIndex(i);
            if (!row || !row.shownItem || !row.shownItem.item || row.shownItem.item.visualReady === false)
                return [];
            rows.push({
                top: row.y,
                bottom: row.y + row.height
            });
        }
        return rows;
    }

    Component {
        id: sourceView
        Text {
            property string sourceMarkdown: ""
            property string sourceType: ""
            property string sourceId: ""
            objectName: view.session?.blockNative ? "unsupportedNativeBlock_" + sourceId : ""
            readonly property real firstLineCenter: 12
            readonly property Item editor: null
            text: view.session?.blockNative ? qsTr("Unsupported native block · %1 (%2)").arg(sourceType).arg(sourceId) + "\n" + sourceMarkdown : view.visualExport ? qsTr("Static source · visual block not supported") + "\n" + sourceMarkdown : sourceMarkdown
            textFormat: Text.PlainText
            font: view.codeFont
            color: view.foreground
            wrapMode: Text.WrapAnywhere
        }
    }

    // Image files dropped at row `index` (0 = above the first block, count = at the end).
    signal imagesDropped(var urls, int index)
    // Adds or removes a format on the selected text: "**", "*", "~~", "`" or "link" with its url.
    signal formatRequested(string format, string url)
    // Formats that all of the selected text has, in the same notation.
    property var selectionFormats: []
    // Ctrl+click (Command on macOS) on a link. The host checks the target; an empty one is not allowed.
    signal linkRequested(url target)
    signal annotateRequested(var anchor, point scenePoint)
    // A click on the head of a column asks for its menu; `area` is the column inside the table. The table
    // paints the column until its menuColumn is -1 again.
    signal columnMenuRequested(DocumentTable table, rect area)
    // The table with an open cell.
    property DocumentTable openTable: null
    signal errorOccurred(string message)

    readonly property real blockWidth: Math.max(0, width - contentInset - trailingInset)

    function anchorFor(block: string, start: int, end: int, quote: string): var {
        const data = blocks.block(block);
        return {
            blockId: block,
            taskId: data.taskId || "",
            revision,
            start,
            end,
            quote
        };
    }
    // The heading of a marked section and all blocks below it, as one passage.
    function sectionAnchor(taskId: string): var {
        const rows = Array.from({
            length: blocks.rowCount()
        }, (_, row) => blocks.blockAt(row)).filter(data => data.taskId === taskId);
        if (!rows.length)
            return {};
        const quote = rows.map((data, at) => at ? data.markdown.trim() : data.content).join("\n\n");
        const anchor = anchorFor(rows[0].blockId, 0, quote.length, quote);
        anchor.endBlockId = rows[rows.length - 1].blockId;
        anchor.section = true;
        return anchor;
    }
    function clearSelection(): void {
        selection = ({});
    }
    // Sweep: one owner for a drag across blocks (BlockSweep reports it). The anchor is where the drag
    // began; the far end follows the pointer, and the list scrolls when the pointer nears an edge.
    property point sweepPoint
    function beginSweep(row: int, pos: int, scenePoint: point): void {
        clearRange();
        clearSelection();
        sweepAnchor = {
            row,
            pos
        };
        sweepTo(scenePoint);
    }
    function sweepTo(scenePoint: point): void {
        if (!sweepAnchor)
            return;
        sweepPoint = scenePoint;
        const local = contentItem.mapFromItem(null, scenePoint.x, scenePoint.y);
        let row = indexAt(contentInset + gutterWidth + 4, local.y);
        let pos = -1;
        if (row < 0) {
            // Between blocks, keep the last block; above or below the list, take its first or last block.
            const first = itemAtIndex(0);
            if (first && local.y < first.y) {
                row = 0;
                pos = 0;
            } else if (local.y > contentItem.height - 1 || (itemAtIndex(count - 1) && local.y > itemAtIndex(count - 1).y)) {
                row = count - 1;
            } else {
                row = sweepRow;
                if (row < 0)
                    return;
            }
        }
        sweepRow = row;
        const target = itemAtIndex(row);
        if (pos !== 0 && target && indexAt(contentInset + gutterWidth + 4, local.y) === row)
            pos = target.positionAtScene(scenePoint);
        selectSpan(sweepAnchor.row, sweepAnchor.pos, row, pos);
    }
    property int sweepRow: -1
    function endSweep(): void {
        const backwards = !!sweepAnchor && sweepAnchor.row === rangeEnd;
        sweepAnchor = null;
        sweepRow = -1;
        // Keyboard copy and delete act on the view while text across blocks is selected.
        if (hasRange) {
            publishSpan();
            adoptRange(backwards);
            forceActiveFocus();
        }
    }
    Timer {
        objectName: "sweepScroll"
        interval: 16
        repeat: true
        running: !!view.sweepAnchor && view.edgeSpeed !== 0
        onTriggered: {
            view.contentY = Math.max(view.originY, Math.min(view.contentY + view.edgeSpeed, view.originY + view.contentHeight - view.height));
            view.sweepTo(view.sweepPoint);
        }
    }
    // Pixels per tick while sweeping near the top or bottom edge; faster the closer the pointer is.
    readonly property real edgeSpeed: {
        if (!sweepAnchor)
            return 0;
        const y = mapFromItem(null, sweepPoint.x, sweepPoint.y).y;
        const zone = 48;
        if (y < zone)
            return -Math.ceil((zone - y) / 4);
        if (y > height - zone)
            return Math.ceil((y - height + zone) / 4);
        return 0;
    }
    function selectSpan(rowA: int, posA: int, rowB: int, posB: int): void {
        if (rowA === rowB) {
            clearRange();
            const item = itemAtIndex(rowA);
            if (item)
                item.selectRendered(posA, posB < 0 ? Number.MAX_SAFE_INTEGER : posB);
            return;
        }
        const forward = rowA < rowB;
        rangeStart = forward ? rowA : rowB;
        rangeEnd = forward ? rowB : rowA;
        rangeFrom = forward ? posA : posB;
        rangeTo = forward ? posB : posA;
        ++rangeRevision;
        publishSpan();
    }
    function clearRange(): void {
        keyboardSelection = null;
        if (rangeStart < 0)
            return;
        rangeStart = rangeEnd = -1;
        ++rangeRevision;
        if (selection.endBlockId)
            clearSelection();
    }
    function inRange(row: int): bool {
        return hasRange && row >= rangeStart && row <= rangeEnd;
    }
    // Rendered [from, to) of one row inside the range; to = -1 means the end of the block.
    function spanPart(row: int): var {
        return {
            from: row === rangeStart ? rangeFrom : 0,
            to: row === rangeEnd ? rangeTo : -1
        };
    }
    // Raw Markdown of each selected part; rows without a delegate are inner rows, so they are whole.
    function spanParts(): list<string> {
        const parts = [];
        for (let row = rangeStart; hasRange && row <= rangeEnd; ++row) {
            const item = itemAtIndex(row);
            const part = spanPart(row);
            parts.push(item ? item.markdownSlice(part.from, part.to) : blocks.blockAt(row).markdown);
        }
        return parts;
    }
    function publishSpan(): void {
        const first = itemAtIndex(rangeStart);
        const quote = spanParts().join("\n\n");
        if (!first || !quote.trim().length) {
            clearSelection();
            return;
        }
        const start = first.contentOffset(rangeFrom);
        const anchor = anchorFor(blocks.idAt(rangeStart), start, start + quote.length, quote);
        anchor.endBlockId = blocks.idAt(rangeEnd);
        const at = first.mapToItem(contentItem, first.textOrigin(rangeFrom).x, first.textOrigin(rangeFrom).y);
        anchor.x = at.x;
        anchor.y = at.y;
        // A drag reports every move; its formats are read once, when it ends.
        selectionFormats = sweepAnchor ? [] : spanFormats(spanTexts(""));
        selection = anchor;
    }
    // How LiveMarkdown reads a block type, or empty when its text cannot be formatted.
    function textKind(type: string): string {
        return ({
                task: "heading",
                heading: "heading",
                check: "paragraph",
                paragraph: "paragraph",
                markdown: "list"
            })[type] ?? "";
    }
    // First letter of a paragraph that starts with "^" and a letter: it is drawn large, three lines deep.
    function dropCap(content: string): string {
        return content.match(/^\^([0-9A-Za-z\u00c0-\ud7ff][\u0300-\u036f]*)/)?.[1] ?? "";
    }
    // The selected text of every block that can be formatted, before and after `format`.
    function spanTexts(format: string): var {
        const texts = [];
        for (let row = rangeStart; hasRange && row <= rangeEnd; ++row) {
            const data = blocks.blockAt(row);
            const kind = textKind(data.blockType);
            if (!kind || blockViewFor(data.blockType, data.extensionType))
                continue;
            const part = spanPart(row);
            const text = formatter.formatSource(kind, data.content, part.from, part.to, format);
            if (text.shown)
                texts.push(Object.assign({
                    row
                }, text));
        }
        return texts;
    }
    // Formats that all of these texts have.
    function spanFormats(texts: var): var {
        return texts.length ? texts[0].formats.filter(format => texts.every(text => text.formats.includes(format))) : [];
    }
    // Adds a format to all of the selected blocks, or takes it away when all of them have it, as one undo step.
    function formatRange(format: string): void {
        const texts = spanTexts(format);
        const remove = spanFormats(texts).includes(format);
        const contents = {};
        let from = rangeFrom;
        let to = rangeTo;
        for (const text of texts) {
            if (!remove && text.formats.includes(format))
                continue;
            contents[blocks.idAt(text.row)] = text.text;
            // The same characters stay selected; the markup before them moved.
            if (text.row === rangeStart)
                from = text.start;
            if (text.row === rangeEnd && to >= 0)
                to = text.end;
        }
        const backwards = !!keyboardSelection && keyboardSelection.anchorRow > keyboardSelection.row;
        formattingRange = true;
        const written = blocks.setContents(contents, session.revision);
        formattingRange = false;
        if (!written)
            return;
        rangeFrom = from;
        rangeTo = to;
        ++rangeRevision;
        publishSpan();
        adoptRange(backwards);
    }
    // Any other change of the document clears the range, because it can move the text under it.
    property bool formattingRange: false
    onFormatRequested: format => {
        if (hasRange)
            formatRange(format);
    }
    Rich.LiveMarkdown {
        id: formatter
    }
    // Copies the raw Markdown, so pasting elsewhere keeps the formatting.
    function copyRange(): void {
        copyText(spanParts().join("\n\n"));
    }
    function copyText(text: string): void {
        clipboard.text = text;
        clipboard.selectAll();
        clipboard.copy();
    }
    // Deletes the selected text: the first block keeps its head, takes the last block's tail, and
    // the blocks in between go, all as one undo step.
    // `text` takes its place, and the caret goes after it.
    function removeRange(text: string): bool {
        const first = itemAtIndex(rangeStart);
        const last = itemAtIndex(rangeEnd);
        if (!markdownEditing || !first || !last)
            return false;
        const row = rangeStart;
        const from = blocks.blockAt(row);
        const to = blocks.blockAt(rangeEnd);
        // A task heading of which nothing is selected stays as it is.
        const untouched = to.blockType === "task" && rangeTo === 0;
        const rows = [];
        for (let i = row; i <= rangeEnd - (untouched ? 1 : 0); ++i)
            rows.push(blocks.idAt(i));
        const head = first.markdownHead(rangeFrom);
        const tail = untouched ? "" : last.markdownTail(rangeTo);
        let id = from.blockId;
        let keep = head + text + tail;
        let at = first.contentOffset(rangeFrom) + text.length;
        // The text that is left must not become the title of a task whose heading was deleted.
        if (from.blockType === "task" && !head && keep.trim()) {
            const heading = tail.trim() ? to : from;
            id = heading.blockId;
            if (heading.blockType === "task" || heading.blockType === "heading")
                keep = "#".repeat(heading.level) + " " + keep;
            at = text.length;
        }
        // Nothing is left of the document: its first block stays as an empty place to write.
        if (!keep.trim() && rows.length === count && first.shownItem.item?.editor && !first.shownItem.item.table) {
            if (count > 1 && !blocks.remove(rows.slice(1), session.revision))
                return false;
            clearRange();
            focusTextAt(id, 0);
            itemAtIndex(0).shownItem.item.editor.clear();
            return true;
        }
        // A rejected edit reports through the model.
        if (!blocks.replaceRange(id, keep, rows.filter(other => other !== id), session.revision))
            return false;
        clearRange();
        // The block can have the id of another one now, when its text became the same.
        if (keep.trim().length)
            focusTextAt(blocks.idAt(row), at);
        else if (row > 0)
            focusTextAt(blocks.idAt(row - 1), -1);
        else
            focusTextAt(blocks.idAt(0), 0);
        return true;
    }
    // Height at the lower edge that the host covers, for example with a floating toolbar.
    property real bottomInset: 0
    // The block with the caret has typing that is not in the document yet; `base` is its saved text.
    readonly property bool hasOpenTyping: activeFocus && Window.activeFocusItem?.base !== undefined && Window.activeFocusItem.text !== Window.activeFocusItem.base
    // Escape in a text block ended editing.
    signal editingEnded
    function showRow(row: int): void {
        positionViewAtIndex(row, ListView.Contain);
        const item = itemAtIndex(row);
        const hidden = item ? item.y + item.height - (contentY + height - bottomInset) : 0;
        if (hidden > 0)
            contentY = Math.min(contentY + hidden, item.y);
    }
    function showBlock(id: string): void {
        const row = blocks.indexOf(id);
        if (row >= 0)
            showRow(row);
    }
    function selectBlock(id: string): bool {
        if (blocks.indexOf(id) < 0 || composingText || !commitActiveEdit())
            return false;
        const row = blocks.indexOf(id);
        if (row < 0)
            return false;
        clearRange();
        clearSelection();
        selectedImageId = "";
        activeBlockId = id;
        blockKeyboardTarget.forceActiveFocus(Qt.OtherFocusReason);
        keyboardUsed = true;
        showRow(row);
        forceLayout();
        Accessible.announce(qsTr("Block %1 of %2").arg(row + 1).arg(count), Accessible.Polite);
        return true;
    }
    function selectAdjacentBlock(direction: int): bool {
        const row = blocks.indexOf(activeBlockId);
        const next = row < 0 ? 0 : Math.max(0, Math.min(count - 1, row + direction));
        return (!hasBlockFocus || next !== row) && selectBlock(blocks.idAt(next));
    }
    function copyBlock(id: string): void {
        const source = blocks.block(id).markdown;
        if (source)
            copyText(source);
    }
    function blockMoveTarget(id: string, direction: int): int {
        const row = blocks.indexOf(id);
        if (row < 0 || (direction !== -1 && direction !== 1) || !blocks.editable || session.blockNative)
            return -1;
        const task = blocks.blockAt(row).blockType === "task";
        for (let target = row + direction; target >= 0 && target < count; target += direction) {
            if (!task || blocks.blockAt(target).blockType === "task")
                return target;
        }
        return -1;
    }
    function moveBlockBy(id: string, direction: int): bool {
        if (!commitActiveEdit() || !moveBlockBeside(id, blockMoveTarget(id, direction)))
            return false;
        selectBlock(id);
        return true;
    }
    // Each editable block owns one TextEdit. At its edge, transfer the caret
    // to the next text block without focusing non-text views such as embedded views.
    function moveCaretToAdjacentBlock(id: string, direction: int, x: real, horizontal: bool): bool {
        const index = blocks.indexOf(id);
        const row = index < 0 ? -1 : textRow(index, direction);
        return row >= 0 && moveCaret(row, direction, x, horizontal);
    }
    // Next row after `from` that has text to put the caret in, or -1.
    function textRow(from: int, direction: int): int {
        for (let row = from + direction; row >= 0 && row < count; row += direction) {
            const data = blocks.blockAt(row);
            if (data.blockType !== "image" && !blockViewFor(data.blockType, data.extensionType))
                return row;
        }
        return -1;
    }
    function moveCaret(row: int, direction: int, x: real, horizontal: bool): bool {
        showRow(row);
        forceLayout();
        const target = itemAtIndex(row);
        if (!target)
            return false;
        // The text that the caret leaves is saved now, and that can move the page.
        Qt.callLater(followCaret);
        if (!horizontal)
            return target.focusCaret(direction, x);
        target.focusTextOffset(direction < 0 ? -1 : 0);
        return true;
    }
    // Column that Up and Down keep while they cross blocks; valid while the caret is still at `at`.
    property var goalColumn: null
    // The view owns keyboard selection only while it spans blocks. Within a block
    // the focused TextEdit owns the selection again.
    property var keyboardSelection: null
    function keyboardSelectionNeighbor(from: int, direction: int): var {
        for (let row = from + direction; row >= 0 && row < count; row += direction) {
            const data = blocks.blockAt(row);
            if (data.blockType === "image" || data.blockType === "table" || blockViewFor(data.blockType, data.extensionType))
                continue;
            showRow(row);
            forceLayout();
            const item = itemAtIndex(row);
            return item ? {
                row,
                item
            } : null;
        }
        return null;
    }
    function beginKeyboardSelection(row: int, anchor: int, direction: int, x: real, horizontal: bool): bool {
        const target = keyboardSelectionNeighbor(row, direction);
        const origin = itemAtIndex(row);
        if (!target || !origin)
            return false;
        const renderedAnchor = origin.renderedOffset(anchor);
        const raw = horizontal ? target.item.selectionEdge(direction) : target.item.verticalSelectionPosition(-1, direction, x);
        origin.releaseEditorFocus();
        forceActiveFocus(Qt.OtherFocusReason);
        const end = target.item.renderedOffset(raw);
        keyboardSelection = {
            anchorRow: row,
            anchor,
            renderedAnchor,
            row: target.row,
            raw,
            x,
            end
        };
        selectSpan(row, renderedAnchor, target.row, end);
        return true;
    }
    // Lets the arrow keys go on from a range made with the mouse; `backwards` when it began at its end.
    function adoptRange(backwards: bool): void {
        const ends = [
            {
                row: rangeStart,
                at: rangeFrom
            },
            {
                row: rangeEnd,
                at: rangeTo
            }
        ];
        for (const end of ends) {
            const data = blocks.blockAt(end.row);
            const item = itemAtIndex(end.row);
            if (!item || data.blockType === "image" || data.blockType === "table" || blockViewFor(data.blockType, data.extensionType))
                return;
            end.raw = end.at < 0 ? item.selectionEdge(-1) : item.contentOffset(end.at);
            end.at = item.renderedOffset(end.raw);
            end.x = item.selectionX(end.raw);
        }
        const [anchor, moving] = backwards ? ends.reverse() : ends;
        keyboardSelection = {
            anchorRow: anchor.row,
            anchor: anchor.raw,
            renderedAnchor: anchor.at,
            row: moving.row,
            raw: moving.raw,
            x: moving.x,
            end: moving.at
        };
    }
    function continueKeyboardSelection(direction: int, horizontal: bool): void {
        const state = keyboardSelection;
        let row = state.row;
        let target = itemAtIndex(row);
        if (!target)
            return;
        let raw = horizontal ? target.horizontalSelectionPosition(state.raw, direction) : target.verticalSelectionPosition(state.raw, direction, state.x);
        if (raw < 0) {
            const neighbor = keyboardSelectionNeighbor(row, direction);
            if (!neighbor && horizontal)
                return;
            row = neighbor?.row ?? row;
            target = neighbor?.item ?? target;
            raw = !neighbor ? target.selectionEdge(-direction) : horizontal ? target.selectionEdge(direction) : target.verticalSelectionPosition(-1, direction, state.x);
        }
        if (row === state.anchorRow) {
            clearRange();
            target.restoreSelection(state.anchor, raw);
            return;
        }
        const end = target.renderedOffset(raw);
        keyboardSelection = {
            anchorRow: state.anchorRow,
            anchor: state.anchor,
            renderedAnchor: state.renderedAnchor,
            row,
            raw,
            x: horizontal ? target.selectionX(raw) : state.x,
            end
        };
        selectSpan(state.anchorRow, state.renderedAnchor, row, end);
    }
    function collapseKeyboardSelection(direction: int): void {
        const state = keyboardSelection;
        const useAnchor = direction < 0 ? state.anchorRow < state.row : state.anchorRow > state.row;
        const row = useAnchor ? state.anchorRow : state.row;
        showRow(row);
        forceLayout();
        const target = itemAtIndex(row);
        if (!target)
            return;
        const raw = useAnchor ? state.anchor : state.raw;
        clearRange();
        target.restoreSelection(raw, raw);
    }
    function showTask(taskId: string): void {
        for (let row = 0; row < count; ++row) {
            const data = blocks.blockAt(row);
            if (data.blockType === "task" && data.taskId === taskId) {
                activeBlockId = data.blockId;
                positionViewAtIndex(row, ListView.Beginning);
                return;
            }
        }
        positionViewAtBeginning();
    }
    function commitActiveEdit(): bool {
        if (draftAfterId)
            return !!closeDraft();
        const row = blocks.indexOf(activeBlockId);
        const item = row < 0 ? null : itemAtIndex(row);
        return !item || item.commitEdit();
    }
    function revealAnchor(anchor: var): void {
        reveal = null;
        if (!anchor || !anchor.blockId)
            return;
        const first = blocks.indexOf(anchor.blockId);
        if (first < 0)
            return;
        clearRange();
        activeBlockId = anchor.blockId;
        showBlock(anchor.blockId);
        if (anchor.endBlockId) {
            const last = blocks.indexOf(anchor.endBlockId);
            if (last > first && anchor.revision === revision && Number.isInteger(anchor.renderedStart) && Number.isInteger(anchor.renderedEnd)) {
                rangeStart = first;
                rangeEnd = last;
                rangeFrom = anchor.renderedStart;
                rangeTo = anchor.renderedEnd;
                selection = anchor;
                ++rangeRevision;
            }
            return;
        }
        reveal = anchor;
    }
    function insertAfter(id: string, markdown: string): string {
        if (!markdownEditing)
            return "";
        const created = blocks.insertAfter(id, markdown, session.revision);
        if (created) {
            activeBlockId = created;
            focusBlockId = created;
            Qt.callLater(() => view.showBlock(created));
        }
        return created;
    }
    function beginDrag(id: string, scenePoint: point): void {
        if (!markdownEditing)
            return;
        // A fast drag on the grip can start selecting text before the grip takes it over.
        clearRange();
        const data = blocks.block(id);
        dragRevision = session.revision;
        const row = blocks.indexOf(id);
        const shown = itemAtIndex(row).shownItem;
        const at = shown.mapFromItem(null, scenePoint.x, scenePoint.y);
        dragGrab = Qt.point(at.x, at.y);
        let end = row + 1;
        while (data.blockType === "task" && end < count && blocks.blockAt(end).taskId === data.taskId)
            ++end;
        dragRow = row;
        dragCount = end - row;
        dragBlockId = id;
        dropIndex = row;
        dragTo(scenePoint);
    }
    function dragTo(scenePoint: point): void {
        if (!dragBlockId)
            return;
        updateDropIndex(scenePoint);
    }
    // Insertion row for a pointer: above or below the block under it, by which half it is in.
    function updateDropIndex(scenePoint: point): void {
        dragPoint = mapFromItem(null, scenePoint.x, scenePoint.y);
        const local = contentItem.mapFromItem(null, scenePoint.x, scenePoint.y);
        const row = indexAt(contentInset + gutterWidth + 4, local.y);
        if (row < 0) {
            dropIndex = local.y < originY ? 0 : count;
            return;
        }
        const item = itemAtIndex(row);
        dropIndex = item && local.y > item.y + item.height / 2 ? row + 1 : row;
    }
    function cancelDrag(): void {
        dragBlockId = "";
        dropIndex = -1;
    }
    function endDrag(): void {
        const id = dragBlockId;
        const to = dropIndex;
        cancelDrag();
        const from = blocks.indexOf(id);
        if (from < 0 || to < 0 || to === from || to === from + 1 || dragRevision !== session.revision)
            return;
        moveBlockBeside(id, to > from ? to - 1 : to);
    }
    // Both drag and keyboard reordering go through the same document/plan command.
    function moveBlockBeside(id: string, row: int): bool {
        const from = blocks.indexOf(id);
        const near = blocks.blockAt(row);
        if (from < 0 || row === from || !near.blockId || !blocks.editable || session.blockNative)
            return false;
        const moved = blocks.blockAt(from);
        const ok = moved.blockType === "task" ? moveTask(moved.taskId, near.taskId || "", row > from) : blocks.move(id, near.blockId, session.revision);
        if (ok) {
            activeBlockId = id;
            Qt.callLater(() => view.showBlock(id));
        }
        return ok;
    }

    clip: true
    spacing: 6
    cacheBuffer: visualExport ? 262144 : 2400
    interactive: !visualExport
    // Mouse drags select text; only the wheel and scroll bar scroll the document.
    acceptedButtons: Qt.NoButton
    boundsBehavior: Flickable.StopAtBounds
    model: blocks
    // The view gives its current item the focus when rows change, and so takes the caret out of the text.
    currentIndex: -1
    onRevisionChanged: {
        if (formattingRange)
            return;
        clearRange();
        if (selection.revision !== undefined && selection.revision !== revision)
            clearSelection();
    }
    // A plain click in the document gutter or a gap clears the whole selection.
    MouseArea {
        id: blankClick
        parent: view
        anchors.fill: parent
        z: 8
        enabled: view.hasRange
        containmentMask: QtObject {
            function contains(point: point): bool {
                const local = view.contentItem.mapFromItem(blankClick, point.x, point.y);
                const footer = view.footerItem;
                const inFooter = footer && footer.contains(footer.mapFromItem(blankClick, point.x, point.y));
                return !inFooter && view.indexAt(local.x, local.y) < 0;
            }
        }
        onPressed: mouse => mouse.accepted = mouse.modifiers === Qt.NoModifier
        onClicked: view.clearRange()
    }
    Item {
        id: blockKeyboardTarget
        parent: view
    }
    // Do not claim text controls' ordinary arrows or clipboard shortcuts.
    readonly property bool composingText: ((Window.activeFocusItem as TextEdit)?.inputMethodComposing ?? false) || ((Window.activeFocusItem as TextInput)?.inputMethodComposing ?? false)
    function blockNavigationDirection(event: var): int {
        const modifiers = event.modifiers & ~Qt.KeypadModifier;
        if (!visible || !activeFocus || count === 0 || commandMenuActive || composingText || modifiers !== (Qt.ControlModifier | Qt.AltModifier))
            return 0;
        return event.key === Qt.Key_Up ? -1 : event.key === Qt.Key_Down ? 1 : 0;
    }
    // Text spanning more than one block uses the existing window shortcut.
    Shortcut {
        sequences: [StandardKey.Copy]
        enabled: view.hasRange && view.activeFocus
        onActivated: view.copyRange()
    }
    Keys.onShortcutOverride: event => {
        if (blockNavigationDirection(event) || (hasBlockFocus && event.matches(StandardKey.Copy)) || (markdownEditing && event.matches(StandardKey.Paste) && hasImageToPaste()))
            event.accepted = true;
    }
    Keys.onPressed: event => {
        const blockDirection = blockNavigationDirection(event);
        if (blockDirection) {
            selectAdjacentBlock(blockDirection);
            event.accepted = true;
            return;
        }
        if (markdownEditing && event.matches(StandardKey.Paste) && hasImageToPaste()) {
            pasteImage(activeBlockId);
            event.accepted = true;
            return;
        }
        const modifiers = event.modifiers & ~Qt.KeypadModifier;
        if (hasBlockFocus) {
            const vertical = event.key === Qt.Key_Up || event.key === Qt.Key_Down;
            const direction = event.key === Qt.Key_Up ? -1 : 1;
            if (event.matches(StandardKey.Copy))
                copyBlock(activeBlockId);
            else if (vertical && modifiers === Qt.NoModifier)
                selectAdjacentBlock(direction);
            else if (vertical && modifiers === Qt.AltModifier)
                moveBlockBy(activeBlockId, direction);
            else if (modifiers === Qt.NoModifier && (event.key === Qt.Key_Return || event.key === Qt.Key_Enter))
                (itemAtIndex(blocks.indexOf(activeBlockId)) as DocumentBlock)?.focusBlockContents();
            else if (modifiers === Qt.NoModifier && event.key === Qt.Key_Escape)
                blockKeyboardTarget.focus = false;
            else
                return;
            event.accepted = true;
            return;
        }
        if (selectedImageId && !hasRange) {
            if (event.key === Qt.Key_Backspace || event.key === Qt.Key_Delete) {
                if (blocks.remove([selectedImageId], session.revision))
                    activeBlockId = "";
            } else if (event.key === Qt.Key_Escape) {
                selectedImageId = "";
            } else {
                return;
            }
            event.accepted = true;
            return;
        }
        if (!hasRange)
            return;
        if (!markdownEditing) {
            if (event.key === Qt.Key_Escape) {
                clearRange();
                event.accepted = true;
            }
            return;
        }
        const horizontal = event.key === Qt.Key_Left || event.key === Qt.Key_Right;
        const vertical = event.key === Qt.Key_Up || event.key === Qt.Key_Down;
        if (keyboardSelection && (horizontal || vertical)) {
            const direction = (event.key === Qt.Key_Left || event.key === Qt.Key_Up) ? -1 : 1;
            if (modifiers === Qt.ShiftModifier) {
                continueKeyboardSelection(direction, horizontal);
                event.accepted = true;
                return;
            }
            if (modifiers === Qt.NoModifier) {
                collapseKeyboardSelection(direction);
                event.accepted = true;
                return;
            }
        }
        if (event.key === Qt.Key_Backspace || event.key === Qt.Key_Delete) {
            removeRange("");
        } else if (event.key === Qt.Key_Escape) {
            clearRange();
        } else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && modifiers === Qt.NoModifier) {
            const row = rangeStart;
            if (removeRange(""))
                itemAtIndex(row)?.newLine();
        } else if (event.text >= " " && event.text !== "\x7f" && !(modifiers & (Qt.ControlModifier | Qt.MetaModifier))) {
            // Typing replaces the selection.
            removeRange(event.text);
        } else {
            return;
        }
        event.accepted = true;
    }
    TextEdit {
        id: clipboard
        visible: false
        textFormat: TextEdit.PlainText
    }

    delegate: DocumentBlock {
        documentView: view
    }

    Rectangle {
        id: dropLine
        objectName: "dropIndicator"
        parent: view.contentItem
        visible: (!!view.dragBlockId || view.imageDrag.toString() !== "") && view.dropIndex >= 0
        readonly property Item before: view.dropIndex < view.count ? view.itemAtIndex(view.dropIndex) : null
        readonly property Item after: view.dropIndex > 0 ? view.itemAtIndex(view.dropIndex - 1) : null
        x: view.contentInset + view.gutterWidth
        width: view.blockWidth - view.gutterWidth
        height: 3
        radius: 1.5
        color: view.accent
        y: before ? before.y - view.spacing / 2 - 1 : after ? after.y + after.height + view.spacing / 2 - 1 : 0
        z: 10
    }
    // The dragged block itself, as it looks on the page, under the pointer where it was grabbed.
    Column {
        objectName: "blockGhost"
        z: 11
        parent: view
        visible: !!view.dragBlockId
        x: view.dragPoint.x - view.dragGrab.x
        y: view.dragPoint.y - view.dragGrab.y
        spacing: view.spacing + 8
        Repeater {
            model: view.dragBlockId ? view.dragCount : 0
            delegate: ShaderEffectSource {
                required property int index
                sourceItem: view.itemAtIndex(view.dragRow + index)?.shownItem ?? null
                width: sourceItem?.width ?? 0
                height: sourceItem?.height ?? 0
            }
        }
    }
    DropArea {
        objectName: "imageDropArea"
        parent: view
        anchors.fill: parent
        enabled: view.markdownEditing
        function images(urls: list<url>): list<url> {
            return urls.filter(url => view.acceptsImage(url));
        }
        onEntered: drag => {
            const found = drag.hasUrls ? images(drag.urls) : [];
            if (!found.length) {
                drag.accepted = false;
                return;
            }
            drag.accept(Qt.CopyAction);
            view.imageDrag = found[0];
            view.updateDropIndex(view.mapToItem(null, drag.x, drag.y));
        }
        onPositionChanged: drag => {
            if (view.imageDrag.toString() !== "")
                view.updateDropIndex(view.mapToItem(null, drag.x, drag.y));
        }
        onExited: {
            view.imageDrag = "";
            view.dropIndex = -1;
        }
        onDropped: drop => {
            const found = images(drop.urls);
            const index = view.dropIndex;
            view.imageDrag = "";
            view.dropIndex = -1;
            if (!found.length)
                return;
            drop.accept(Qt.CopyAction);
            view.imagesDropped(found, index);
        }
    }
    // Preview of the dragged image next to the pointer.
    Rectangle {
        objectName: "imageDropPreview"
        z: 11
        parent: view
        visible: view.imageDrag.toString() !== ""
        x: Math.min(view.width - width - 6, Math.max(6, view.dragPoint.x + 14))
        y: Math.min(view.height - height - 6, Math.max(6, view.dragPoint.y - height / 2))
        width: preview.status === Image.Ready ? preview.paintedWidth + 12 : 140
        height: preview.status === Image.Ready ? preview.paintedHeight + 12 : 100
        radius: view.viewTheme.radius
        color: view.highlightColor
        border.color: view.accent
        opacity: 0.9
        Image {
            id: preview
            objectName: "imageDropPreviewImage"
            anchors.centerIn: parent
            width: 180
            height: 140
            source: view.imageDrag
            sourceSize.width: 360
            sourceSize.height: 280
            fillMode: Image.PreserveAspectFit
            asynchronous: true
        }
    }
}
