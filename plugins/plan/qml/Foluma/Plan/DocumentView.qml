pragma ComponentBehavior: Bound
import QtQuick

// One ListView for the whole document. State is kept by block id, never by delegate item,
// because the view destroys delegates that scroll out.
ListView {
    id: view
    required property PlanListModel sourceModel
    readonly property DocumentBlocks blocks: sourceModel.blocks
    readonly property string revision: String(sourceModel.revision)

    property color foreground: "black"
    property color muted: "gray"
    property color accent: "blue"
    property color ruleColor: "lightgray"
    property color selectionColor: "lightblue"
    property color selectedTextColor: foreground
    property color highlightColor: "#200000ff"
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
    // Maps block markdown to a displayable local image URL; the host owns file access.
    property var resolveImage: markdown => ""
    property var noteCounts: ({})

    property string activeBlockId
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
    function selectSpan(rowA: int, posA: int, rowB: int, posB: int): void {
        if (rowA === rowB) {
            clearRange();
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
        anchor.renderedStart = rangeFrom;
        anchor.renderedEnd = rangeTo;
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
        const row = blocks.indexOf(activeBlockId);
        const item = row < 0 ? null : itemAtIndex(row);
        return !item || item.commitEdit();
    }
    function revealAnchor(anchor: var): void {
        reveal = null;
        if (!anchor || !anchor.blockId || blocks.indexOf(anchor.blockId) < 0)
            return;
        clearRange();
        activeBlockId = anchor.blockId;
        showBlock(anchor.blockId);
        if (anchor.endBlockId) {
            const first = blocks.indexOf(anchor.blockId);
            const last = blocks.indexOf(anchor.endBlockId);
            // Rendered offsets are only meaningful for the revision they came from.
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
    // Copy arrives as a shortcut, not as a key press, so it needs a Shortcut while blocks are selected.
    Shortcut {
        sequences: [StandardKey.Copy]
        enabled: view.hasRange && view.activeFocus
        onActivated: view.copyRange()
    }
    Keys.onPressed: event => {
        if (!hasRange)
            return;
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
        visible: !!view.dragBlockId && view.dropIndex >= 0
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
}
