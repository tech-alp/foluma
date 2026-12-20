pragma ComponentBehavior: Bound
import QtQuick
import Foluma.Text as Rich

// One document block. The block type picks the body from a fixed map below.
Item {
    id: block
    required property DocumentView documentView
    required property int index
    required property string blockId
    required property string blockType
    required property int level
    required property string markdown
    required property string content
    required property string taskId
    required property bool checked
    readonly property DocumentView view: documentView
    readonly property bool hovered: pointer.hovered
    readonly property bool editing: !!body.item && !!body.item.editor && body.item.editor.activeFocus
    readonly property bool gutterFocused: !!gutterLoader.item && gutterLoader.item.activeFocus
    readonly property bool showGutter: view.blocks.editable && (hovered || editing || gutterFocused || view.dragBlockId === blockId || view.activeBlockId === blockId)
    readonly property real firstLineCenter: body.y + (body.item ? body.item.firstLineCenter : 12)
    readonly property int notes: view.noteCounts[blockId] || 0

    // Selection API for text selected across blocks. Positions are in rendered text; image blocks are
    // always selected whole.
    function positionAtScene(point: point): int {
        return body.item && body.item.richPositionAt ? body.item.richPositionAt(point) : 0;
    }
    function markdownSlice(from: int, to: int): string {
        return body.item && body.item.markdownSlice ? body.item.markdownSlice(from, to) : markdown;
    }
    function markdownHead(from: int): string {
        return body.item && body.item.markdownHead ? body.item.markdownHead(from) : "";
    }
    function markdownTail(to: int): string {
        return body.item && body.item.markdownTail ? body.item.markdownTail(to) : "";
    }
    function contentOffset(from: int): int {
        return body.item && body.item.contentOffset ? body.item.contentOffset(from) : 0;
    }
    function textOrigin(from: int): point {
        return body.item && body.item.textOrigin ? body.item.textOrigin(from) : Qt.point(body.x, body.y);
    }

    function commitEdit(): bool {
        return !body.item || !body.item.editor || body.item.editor.commit();
    }

    objectName: "block_" + blockId
    x: view.contentInset
    width: view.blockWidth
    height: Math.max(body.height, 28) + 8
    opacity: view.dragBlockId === blockId ? 0.4 : 1

    // Covers the gutter too, so the pointer can travel from the text to the icons.
    HoverHandler {
        id: pointer
    }
    Rectangle {
        objectName: "blockRange_" + block.blockId
        visible: block.blockType === "image" && view.inRange(block.index)
        x: view.gutterWidth - 6
        width: block.width - x
        height: block.height
        radius: 6
        color: view.selectionColor
        opacity: 0.35
    }
    Rectangle {
        visible: view.activeBlockId === block.blockId
        x: view.gutterWidth - 10
        y: 4
        width: 3
        height: block.height - 8
        radius: 1.5
        color: view.accent
    }
    Loader {
        id: body
        x: view.gutterWidth
        y: 4
        width: Math.max(0, block.width - x - (block.notes ? 72 : 0))
        sourceComponent: block.blockType === "image" ? imageBody : textBody
    }
    Loader {
        id: gutterLoader
        active: !!view.gutter
        sourceComponent: view.gutter
        y: Math.max(0, block.firstLineCenter - height / 2)
        opacity: block.showGutter ? 1 : 0
        visible: opacity > 0
        onLoaded: item.block = block
    }
    Text {
        objectName: "blockNotes_" + block.blockId
        visible: block.notes > 0
        anchors.right: parent.right
        y: Math.max(0, block.firstLineCenter - height / 2)
        text: qsTr("%n note(s)", "", block.notes)
        font: view.markerFont
        color: view.accent
    }

    Component {
        id: imageBody
        Item {
            readonly property real firstLineCenter: 12
            readonly property Item editor: null
            height: picture.status === Image.Ready ? picture.height : fallback.implicitHeight
            Image {
                id: picture
                objectName: "blockImage_" + block.blockId
                source: view.resolveImage(block.markdown)
                width: Math.min(parent.width, 520)
                height: status === Image.Ready ? Math.min(360, width * implicitHeight / Math.max(1, implicitWidth)) : 0
                sourceSize.width: 1040
                sourceSize.height: 720
                fillMode: Image.PreserveAspectFit
                asynchronous: true
            }
            Text {
                id: fallback
                visible: picture.status !== Image.Ready
                width: parent.width
                text: block.markdown
                textFormat: Text.PlainText
                font: view.bodyFont
                color: view.muted
                wrapMode: Text.Wrap
            }
        }
    }

    Component {
        id: textBody
        Item {
            id: area
            readonly property alias editor: edit
            readonly property bool code: block.blockType === "markdown" && /^ {0,3}(```|~~~)/.test(block.markdown)
            // Rendered until the caret enters the block. Selecting keeps the rendering; positions map back
            // to the raw Markdown, so notes and formatting still work on the source text.
            readonly property bool rich: !edit.activeFocus && edit.selectionStart === edit.selectionEnd
            readonly property real firstLineCenter: {
                edit.contentHeight;
                const first = edit.positionToRectangle(0);
                return edit.y + first.y + first.height / 2;
            }
            height: edit.y + (rich ? richText.implicitHeight : edit.implicitHeight)

            // Raw offset for a rendered position: rendered characters are matched in order and markup is
            // skipped. A start lands on the next shown character, an end right after the previous one.
            function rawAt(position: int, end: bool): int {
                const shown = richText.getText(0, richText.length);
                const raw = block.content;
                let next = 0;
                for (let i = 0; i < shown.length; ++i) {
                    if (end && i >= position)
                        return next;
                    const found = raw.indexOf(shown[i], next);
                    if (found < 0)
                        continue;
                    if (i >= position)
                        return found;
                    next = found + 1;
                }
                return end ? next : raw.length;
            }
            function richRange(): var {
                if (richText.selectionStart === richText.selectionEnd)
                    return null;
                const start = rawAt(richText.selectionStart, false);
                return {
                    start,
                    end: Math.max(start, rawAt(richText.selectionEnd, true))
                };
            }
            function publishRich(): void {
                if (view.hasRange)
                    return;
                const range = richRange();
                const quote = range ? block.content.substring(range.start, range.end) : "";
                if (!quote.trim().length) {
                    if (view.selection.blockId === block.blockId)
                        view.clearSelection();
                    return;
                }
                const mark = richText.positionToRectangle(richText.selectionStart);
                const at = richText.mapToItem(view.contentItem, mark.x, mark.y);
                const anchor = view.anchorFor(block.blockId, range.start, range.end, quote);
                anchor.x = at.x;
                anchor.y = at.y;
                view.activeBlockId = block.blockId;
                view.selection = anchor;
            }
            // Rendered position -> offset in the block's raw Markdown (prefix included). A selection that
            // starts at 0 or runs to the end takes the whole prefix or suffix.
            function markdownStart(from: int): int {
                return from <= 0 ? 0 : Math.max(0, block.markdown.indexOf(block.content)) + rawAt(from, false);
            }
            function markdownEnd(to: int): int {
                return to < 0 || to >= richText.length ? block.markdown.length : Math.max(0, block.markdown.indexOf(block.content)) + rawAt(to, true);
            }
            function markdownSlice(from: int, to: int): string {
                return block.markdown.substring(markdownStart(from), markdownEnd(to));
            }
            function markdownHead(from: int): string {
                return block.markdown.substring(0, markdownStart(from));
            }
            function markdownTail(to: int): string {
                return block.markdown.substring(markdownEnd(to));
            }
            function contentOffset(from: int): int {
                return from <= 0 ? 0 : rawAt(from, false);
            }
            function textOrigin(from: int): point {
                const mark = richText.positionToRectangle(Math.max(0, from));
                return richText.mapToItem(block, mark.x, mark.y);
            }
            function richPositionAt(scenePoint: point): int {
                const local = richText.mapFromItem(null, scenePoint.x, scenePoint.y);
                return richText.positionAt(local.x, local.y);
            }
            // Shows this block's part of a cross-block selection.
            property bool spanned: false
            function applySpan(): void {
                if (view.inRange(block.index)) {
                    const part = view.spanPart(block.index);
                    spanned = true;
                    richText.select(part.from, part.to < 0 ? richText.length : part.to);
                } else if (spanned) {
                    spanned = false;
                    richText.deselect();
                }
            }
            Connections {
                target: view
                function onRangeRevisionChanged(): void {
                    area.applySpan();
                }
            }
            Component.onCompleted: applySpan()
            // A drag that leaves this block turns into a text selection across blocks.
            function sweep(handler: PointHandler): void {
                if (!handler.active || !view.sweepAnchor)
                    return;
                const at = view.contentItem.mapFromItem(null, handler.point.scenePosition.x, handler.point.scenePosition.y);
                const row = view.indexAt(view.contentInset + view.gutterWidth + 4, at.y);
                const target = row < 0 ? null : view.itemAtIndex(row);
                if (target)
                    view.selectSpan(view.sweepAnchor.row, view.sweepAnchor.pos, row, target.positionAtScene(handler.point.scenePosition));
            }
            function sweepActive(handler: PointHandler): void {
                if (handler.active) {
                    view.clearRange();
                    view.sweepAnchor = {
                        row: block.index,
                        pos: richPositionAt(handler.point.scenePressPosition)
                    };
                    return;
                }
                view.sweepAnchor = null;
                // Keyboard copy and delete act on the view while text across blocks is selected.
                if (view.hasRange)
                    view.forceActiveFocus();
            }
            function shiftSelect(anchorRow: int, text: Item, scenePoint: point): void {
                if (anchorRow < 0 || anchorRow === block.index)
                    return;
                const pos = richPositionAt(scenePoint);
                if (anchorRow < block.index)
                    view.selectSpan(anchorRow, 0, block.index, pos);
                else
                    view.selectSpan(block.index, pos, anchorRow, -1);
                text.deselect();
                view.forceActiveFocus();
            }

            Rich.MarkdownRenderer {
                id: renderer
                source: block.content
                linkColor: view.accent
                codeBackground: view.ruleColor
                monospaceFamily: view.codeFont.family
            }
            Text {
                visible: block.blockType === "task"
                y: edit.y + (edit.positionToRectangle(0).height - height) / 2
                objectName: "taskNumber_" + block.taskId
                text: block.blockType === "task" ? String((view.revision, view.sourceModel.indexOfTask(block.taskId) + 1)).padStart(2, "0") : ""
                font: view.markerFont
                color: view.activeBlockId === block.blockId ? view.accent : view.muted
            }
            // Checklist box from the host style; it toggles through view.blocks.setChecked.
            Loader {
                id: checkBox
                active: block.blockType === "check" && !!view.checkBox
                sourceComponent: view.checkBox
                y: edit.y + (edit.positionToRectangle(0).height - height) / 2
                onLoaded: item.block = block
            }
            TextEdit {
                id: edit
                objectName: "blockEditor_" + block.blockId
                x: block.blockType === "task" ? 44 : checkBox.active ? checkBox.width + 4 : 0
                y: block.blockType === "task" || (block.blockType === "heading" && block.level <= 2) ? 10 : block.blockType === "heading" ? 6 : 0
                width: area.width - x
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.Wrap
                readOnly: !view.blocks.editable
                selectByMouse: true
                persistentSelection: true
                // Stays in place under the rendering so it can take focus at any time.
                color: area.rich ? "transparent" : block.checked ? view.muted : view.foreground
                selectionColor: view.selectionColor
                selectedTextColor: view.selectedTextColor
                // Level 1 is the largest; a task heading is a level 2 heading with a number.
                font: block.blockType === "heading" && block.level === 1 ? view.titleFont : block.blockType === "task" || (block.blockType === "heading" && block.level === 2) ? view.headingFont : block.blockType === "heading" ? view.subheadingFont : area.code ? view.codeFont : view.bodyFont
                Accessible.name: block.blockType === "heading" || block.blockType === "task" ? qsTr("Heading") : qsTr("Text block")

                readonly property bool singleLine: block.blockType === "heading" || block.blockType === "task"
                // Model text when editing began; typing is unsaved while text differs from it.
                property string base
                function commit(): bool {
                    if (text === block.content)
                        return true;
                    if (!view.blocks.setContent(block.blockId, text, view.sourceModel.revision))
                        return false;
                    base = block.content;
                    return true;
                }
                function applyFocus(): void {
                    if (view.focusBlockId !== block.blockId)
                        return;
                    view.focusBlockId = "";
                    forceActiveFocus(Qt.OtherFocusReason);
                    selectAll();
                }
                function applyReveal(): void {
                    const anchor = view.reveal;
                    if (anchor && anchor.blockId === block.blockId && anchor.end <= length && getText(anchor.start, anchor.end) === anchor.quote)
                        select(anchor.start, anchor.end);
                }
                function publishSelection(): void {
                    const quote = getText(selectionStart, selectionEnd);
                    if (!quote.trim().length) {
                        if (view.selection.blockId === block.blockId && !richText.selectedText.length)
                            view.clearSelection();
                        return;
                    }
                    const mark = positionToRectangle(selectionStart);
                    const at = mapToItem(view.contentItem, mark.x, mark.y);
                    const anchor = view.anchorFor(block.blockId, selectionStart, selectionEnd, quote);
                    anchor.x = at.x;
                    anchor.y = at.y;
                    view.activeBlockId = block.blockId;
                    view.selection = anchor;
                }
                Component.onCompleted: {
                    text = base = block.content;
                    applyFocus();
                    applyReveal();
                }
                // The model text wins unless the user has unsaved typing in this block.
                Connections {
                    target: block
                    function onContentChanged(): void {
                        if (!edit.activeFocus || edit.text === edit.base)
                            edit.text = edit.base = block.content;
                    }
                }
                Connections {
                    target: view
                    function onFocusBlockIdChanged(): void {
                        edit.applyFocus();
                    }
                    function onRevealChanged(): void {
                        edit.applyReveal();
                    }
                    function onSelectionChanged(): void {
                        if (view.selection.blockId === block.blockId || view.inRange(block.index))
                            return;
                        if (edit.selectedText.length)
                            edit.deselect();
                        if (richText.selectedText.length)
                            richText.deselect();
                    }
                    function onFormatRequested(marker: string): void {
                        if (edit.activeFocus && edit.selectionStart !== edit.selectionEnd) {
                            const a = edit.selectionStart;
                            const b = edit.selectionEnd;
                            const value = edit.getText(a, b);
                            edit.remove(a, b);
                            edit.insert(a, marker + value + marker);
                            edit.select(a + marker.length, b + marker.length);
                            return;
                        }
                        const range = area.rich ? area.richRange() : null;
                        if (!range)
                            return;
                        const raw = block.content;
                        view.blocks.setContent(block.blockId, raw.slice(0, range.start) + marker + raw.slice(range.start, range.end) + marker + raw.slice(range.end), view.sourceModel.revision);
                    }
                }
                onActiveFocusChanged: {
                    if (activeFocus) {
                        view.clearRange();
                        richText.deselect();
                        base = block.content;
                        view.activeBlockId = block.blockId;
                    } else {
                        commit();
                    }
                }
                onSelectedTextChanged: publishSelection()
                Keys.onEscapePressed: {
                    commit();
                    view.forceActiveFocus();
                }
                Keys.onReturnPressed: event => {
                    if (singleLine || (event.modifiers & (Qt.ControlModifier | Qt.MetaModifier))) {
                        commit();
                        event.accepted = true;
                    } else {
                        event.accepted = false;
                    }
                }
                HoverHandler {
                    cursorShape: Qt.IBeamCursor
                }
                // Taps pass through to this editor under the rendering, so its handlers wait for raw mode.
                TapHandler {
                    enabled: !area.rich
                    acceptedButtons: Qt.LeftButton
                    acceptedModifiers: Qt.ShiftModifier
                    property int anchorRow: -1
                    onPressedChanged: if (pressed)
                        anchorRow = view.blocks.indexOf(view.activeBlockId)
                    onTapped: point => area.shiftSelect(anchorRow, edit, point.scenePosition)
                }
                TapHandler {
                    enabled: !area.rich
                    acceptedButtons: Qt.RightButton
                    onTapped: point => {
                        const hasSelection = edit.selectionStart !== edit.selectionEnd;
                        const start = hasSelection ? edit.selectionStart : 0;
                        const end = hasSelection ? edit.selectionEnd : edit.length;
                        const quote = edit.getText(start, end);
                        if (!quote.trim().length)
                            return;
                        edit.select(start, end);
                        view.activeBlockId = block.blockId;
                        view.annotateRequested(view.anchorFor(block.blockId, start, end, quote), edit.mapToItem(null, point.position.x, point.position.y));
                    }
                }
            }
            // Selectable rendering on top of the editor; a plain click moves the caret into the raw text.
            TextEdit {
                id: richText
                objectName: "blockRich_" + block.blockId
                visible: area.rich
                x: edit.x
                y: edit.y
                width: edit.width
                readOnly: true
                textFormat: TextEdit.RichText
                // The block gap comes from the list, so drop the renderer's paragraph and list margins.
                // A done item reads as done: struck through and muted.
                text: (block.checked ? "<div style=\"text-decoration: line-through\">" + renderer.html + "</div>" : renderer.html) + "<style>p, ul, ol, blockquote { margin-top:0px; margin-bottom:0px; line-height:100%; }</style>"
                wrapMode: TextEdit.Wrap
                selectByMouse: true
                persistentSelection: true
                font: edit.font
                color: block.checked ? view.muted : view.foreground
                selectionColor: view.selectionColor
                selectedTextColor: view.selectedTextColor
                onSelectedTextChanged: area.publishRich()
                HoverHandler {
                    cursorShape: Qt.IBeamCursor
                }
                PointHandler {
                    id: richSweep
                    acceptedButtons: Qt.LeftButton
                    acceptedModifiers: Qt.NoModifier
                    onPointChanged: area.sweep(richSweep)
                    onActiveChanged: area.sweepActive(richSweep)
                }
                TapHandler {
                    acceptedButtons: Qt.LeftButton
                    acceptedModifiers: Qt.NoModifier
                    onTapped: point => {
                        if (richText.selectionStart !== richText.selectionEnd || view.hasRange)
                            return;
                        const position = area.rawAt(richText.positionAt(point.position.x, point.position.y), false);
                        edit.forceActiveFocus(Qt.MouseFocusReason);
                        edit.cursorPosition = position;
                    }
                }
                TapHandler {
                    acceptedButtons: Qt.LeftButton
                    acceptedModifiers: Qt.ShiftModifier
                    property int anchorRow: -1
                    onPressedChanged: if (pressed)
                        anchorRow = view.blocks.indexOf(view.activeBlockId)
                    onTapped: point => area.shiftSelect(anchorRow, richText, point.scenePosition)
                }
                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: point => {
                        // Inside a cross-block selection the note quotes the whole selection.
                        if (view.inRange(block.index)) {
                            view.annotateRequested(view.selection, richText.mapToItem(null, point.position.x, point.position.y));
                            return;
                        }
                        if (richText.selectionStart === richText.selectionEnd)
                            richText.selectAll();
                        const range = area.richRange();
                        const quote = range ? block.content.substring(range.start, range.end) : "";
                        if (!quote.trim().length)
                            return;
                        view.activeBlockId = block.blockId;
                        view.annotateRequested(view.anchorFor(block.blockId, range.start, range.end, quote), richText.mapToItem(null, point.position.x, point.position.y));
                    }
                }
            }
        }
    }
}
