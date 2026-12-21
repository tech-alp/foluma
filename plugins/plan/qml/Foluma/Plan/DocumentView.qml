pragma ComponentBehavior: Bound
import QtQuick

// One ListView for the whole document. State is kept by block id, never by delegate item,
// because the view destroys delegates that scroll out.
ListView {
    id: view
    property bool kanbanColumnBorder: false
    property bool kanbanProgress: false
    property real kanbanActionSpacing: 4
    property color kanbanColumnSurface: codeBackground
    required property PlanListModel sourceModel
    readonly property DocumentBlocks blocks: sourceModel.blocks
    readonly property string revision: String(sourceModel.revision)

    property bool dark: false
    property color foreground: "black"
    property color muted: "gray"
    property color accent: "blue"
    property color ruleColor: "lightgray"
    property color codeBackground: ruleColor
    // Code colours by KSyntaxHighlighting text style; see MarkdownRenderer.syntaxPalette.
    property var syntaxPalette: ({})
    property color selectionColor: "lightblue"
    property color selectedTextColor: foreground
    property color highlightColor: "#200000ff"
    readonly property int paragraphLineHeight: 120
    property font bodyFont
    property font titleFont
    property font headingFont
    property font subheadingFont
    property font markerFont
    property font codeFont
    property real gutterWidth: 64
    property real contentInset: 0
    // Built per block by the host; it gets `required property DocumentBlock block`.
    property Component gutter
    // Checklist box for "check" blocks; it gets `property DocumentBlock block` like the gutter.
    property Component checkBox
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

    property string activeBlockId
    property string draftAfterId
    property string draftText
    property string draftPrefix
    property bool commandMenuActive
    signal blockCommandsRequested(string target, Item anchor)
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
        if (text.trim() && !blocks.insertAfter(id, draftPrefix + text, sourceModel.revision))
            return "";
        draftText = "";
        draftPrefix = "";
        draftAfterId = "";
        return id;
    }
    function focusTextAt(id: string, offset: int): void {
        const row = blocks.indexOf(id);
        if (row < 0)
            return;
        positionViewAtIndex(row, ListView.Contain);
        forceLayout();
        const target = itemAtIndex(row);
        if (target)
            target.focusTextOffset(offset);
    }
    function eraseParagraphBoundary(id: string, direction: int, whole: bool): bool {
        const row = blocks.indexOf(id);
        const other = blocks.idAt(row + direction);
        const current = blocks.block(id);
        const neighbor = blocks.block(other);
        if (current.blockType !== "paragraph")
            return false;
        if (whole) {
            if (!blocks.remove([id], sourceModel.revision))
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
        if (!blocks.replaceRange(leftId, left.content + right.content, [rightId], sourceModel.revision))
            return false;
        focusTextAt(leftId, left.content.length);
        return true;
    }
    property string focusBlockId
    property var selection: ({})
    property var reveal: null
    property string dragBlockId
    property int dropIndex: -1
    property point dragPoint
    property string dragTitle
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

    signal selectTask(string taskId)
    signal linkRequested(url target)

    readonly property var blockViews: ({
            "kanban": kanbanView,
            "plan-map": mapView,
            "view-source": sourceView
        })

    Component {
        id: kanbanView
        Item {
            readonly property real firstLineCenter: 12
            readonly property Item editor: null
            height: kanban.implicitHeight
            KanbanView {
                id: kanban
                fitContents: true
                showColumnBorder: view.kanbanColumnBorder
                showProgress: view.kanbanProgress
                onColumnBorderChangedByUser: value => view.kanbanColumnBorder = value
                onProgressChangedByUser: value => view.kanbanProgress = value
                headingFont: view.subheadingFont
                actionSpacing: view.kanbanActionSpacing
                columnSurface: view.kanbanColumnSurface
                outline: view.ruleColor
                objectName: "documentKanban"
                anchors.fill: parent
                sourceModel: view.sourceModel
                palette.window: view.codeBackground
                palette.windowText: view.foreground
                palette.base: view.codeBackground
                palette.text: view.foreground
                palette.button: view.codeBackground
                palette.buttonText: view.foreground
                palette.placeholderText: view.muted
                palette.highlight: view.selectionColor
                palette.highlightedText: view.selectedTextColor
                foreground: view.foreground
                accent: view.accent
                onSelectTask: taskId => view.selectTask(taskId)
            }
        }
    }
    Component {
        id: mapView
        Item {
            readonly property real firstLineCenter: 12
            readonly property Item editor: null
            height: 560
            PlanMapView {
                objectName: "documentPlanMap"
                anchors.fill: parent
                sourceModel: view.sourceModel
                onSelectTask: taskId => view.selectTask(taskId)
                onLinkRequested: target => view.linkRequested(target)
            }
        }
    }
    Component {
        id: sourceView
        Text {
            property string sourceMarkdown: ""
            readonly property real firstLineCenter: 12
            readonly property Item editor: null
            text: sourceMarkdown
            textFormat: Text.PlainText
            font: view.codeFont
            color: view.foreground
            wrapMode: Text.WrapAnywhere
        }
    }

    // Image files dropped at row `index` (0 = above the first block, count = at the end).
    signal imagesDropped(var urls, int index)
    signal formatRequested(string marker)
    signal annotateRequested(var anchor, point scenePoint)
    signal errorOccurred(string message)

    readonly property real blockWidth: Math.max(0, width - contentInset * 2)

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
        sweepAnchor = null;
        sweepRow = -1;
        // Keyboard copy and delete act on the view while text across blocks is selected.
        if (hasRange)
            forceActiveFocus();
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
            parts.push(item ? item.markdownSlice(part.from, part.to) : blocks.block(blocks.idAt(row)).markdown);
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
        selection = anchor;
    }
    // Copies the raw Markdown, so pasting elsewhere keeps the formatting.
    function copyRange(): void {
        clipboard.text = spanParts().join("\n\n");
        clipboard.selectAll();
        clipboard.copy();
    }
    // Deletes the selected text: the first block keeps its head, takes the last block's tail, and
    // the blocks in between go, all as one undo step.
    function removeRange(): void {
        const first = itemAtIndex(rangeStart);
        const last = itemAtIndex(rangeEnd);
        if (!blocks.editable || !first || !last)
            return;
        const removed = [];
        for (let row = rangeStart + 1; row <= rangeEnd; ++row)
            removed.push(blocks.idAt(row));
        const keep = first.markdownHead(rangeFrom) + last.markdownTail(rangeTo);
        const id = blocks.idAt(rangeStart);
        // A rejected edit (for example a task heading in the range) reports through the model.
        if (blocks.replaceRange(id, keep, removed, sourceModel.revision)) {
            clearRange();
            activeBlockId = keep.trim().length ? id : "";
        }
    }
    function showBlock(id: string): void {
        const row = blocks.indexOf(id);
        if (row >= 0)
            positionViewAtIndex(row, ListView.Contain);
    }
    // Each editable block owns one TextEdit. At its edge, transfer the caret
    // to the next text block without focusing non-text views such as Kanban.
    function moveCaretToAdjacentBlock(id: string, direction: int, x: real): bool {
        const index = blocks.indexOf(id);
        if (index < 0)
            return false;
        for (let row = index + direction; row >= 0 && row < count; row += direction) {
            const type = blocks.block(blocks.idAt(row)).blockType;
            if (type === "image" || blockViews[type])
                continue;
            positionViewAtIndex(row, ListView.Contain);
            forceLayout();
            const target = itemAtIndex(row);
            return !!target && target.focusCaret(direction, x);
        }
        return false;
    }
    // The view owns keyboard selection only while it spans blocks. Within a block
    // the focused TextEdit owns the selection again.
    property var keyboardSelection: null
    function keyboardSelectionNeighbor(from: int, direction: int): var {
        for (let row = from + direction; row >= 0 && row < count; row += direction) {
            const type = blocks.block(blocks.idAt(row)).blockType;
            if (type === "image" || type === "table" || blockViews[type])
                continue;
            positionViewAtIndex(row, ListView.Contain);
            forceLayout();
            const item = itemAtIndex(row);
            return item ? {
                row,
                item
            } : null;
        }
        return null;
    }
    function beginKeyboardSelection(row: int, anchor: int, direction: int, x: real, horizontal: bool): void {
        const target = keyboardSelectionNeighbor(row, direction);
        const origin = itemAtIndex(row);
        if (!target || !origin)
            return;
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
            if (!neighbor)
                return;
            row = neighbor.row;
            target = neighbor.item;
            raw = horizontal ? target.selectionEdge(direction) : target.verticalSelectionPosition(-1, direction, state.x);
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
        positionViewAtIndex(row, ListView.Contain);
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
            const data = blocks.block(blocks.idAt(row));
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
        const created = blocks.insertAfter(id, markdown, sourceModel.revision);
        if (created) {
            activeBlockId = created;
            focusBlockId = created;
            Qt.callLater(() => view.showBlock(created));
        }
        return created;
    }
    function beginDrag(id: string, scenePoint: point): void {
        if (!sourceModel.blocks.editable)
            return;
        const data = blocks.block(id);
        dragRevision = sourceModel.revision;
        dragTitle = data.content.split("\n")[0];
        dragBlockId = id;
        dropIndex = blocks.indexOf(id);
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
        if (from < 0 || to < 0 || to === from || to === from + 1 || dragRevision !== sourceModel.revision)
            return;
        const moved = blocks.block(id);
        let ok = false;
        if (moved.blockType === "task") {
            // A task moves with its whole section, so its neighbour is the task around the drop point.
            const near = blocks.block(blocks.idAt(to > from ? to - 1 : to));
            const target = near.taskId || (to > from ? sourceModel.idAt(sourceModel.rowCount() - 1) : sourceModel.firstId());
            ok = target !== moved.taskId && sourceModel.moveTask(moved.taskId, target, sourceModel.revision);
        } else {
            ok = blocks.move(id, blocks.idAt(to > from ? to - 1 : to), sourceModel.revision);
        }
        if (ok) {
            activeBlockId = id;
            Qt.callLater(() => view.showBlock(id));
        }
    }

    clip: true
    spacing: 6
    cacheBuffer: 2400
    // Mouse drags select text; only the wheel and scroll bar scroll the document.
    acceptedButtons: Qt.NoButton
    boundsBehavior: Flickable.StopAtBounds
    model: blocks
    onRevisionChanged: {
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
    // Copy arrives as a shortcut, not as a key press, so it needs a Shortcut while blocks are selected.
    Shortcut {
        sequences: [StandardKey.Copy]
        enabled: view.hasRange && view.activeFocus
        onActivated: view.copyRange()
    }
    Keys.onShortcutOverride: event => {
        if (blocks.editable && event.matches(StandardKey.Paste) && hasImageToPaste())
            event.accepted = true;
    }
    Keys.onPressed: event => {
        if (blocks.editable && event.matches(StandardKey.Paste) && hasImageToPaste()) {
            pasteImage(activeBlockId);
            event.accepted = true;
            return;
        }
        if (selectedImageId && !hasRange) {
            if (event.key === Qt.Key_Backspace || event.key === Qt.Key_Delete) {
                if (blocks.remove([selectedImageId], sourceModel.revision))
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
        const modifiers = event.modifiers & ~Qt.KeypadModifier;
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
            removeRange();
        } else if (event.key === Qt.Key_Escape) {
            clearRange();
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
    Rectangle {
        z: 11
        parent: view
        visible: !!view.dragBlockId
        x: Math.min(view.width - width - 6, Math.max(6, view.dragPoint.x + 14))
        y: Math.min(view.height - height - 6, Math.max(6, view.dragPoint.y - height / 2))
        width: Math.min(280, ghost.implicitWidth + 24)
        height: 34
        radius: 8
        color: view.highlightColor
        border.color: view.accent
        Text {
            id: ghost
            anchors.fill: parent
            anchors.margins: 8
            verticalAlignment: Text.AlignVCenter
            text: view.dragTitle
            color: view.foreground
            elide: Text.ElideRight
        }
    }
    DropArea {
        objectName: "imageDropArea"
        parent: view
        anchors.fill: parent
        enabled: view.blocks.editable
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
        radius: 8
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
