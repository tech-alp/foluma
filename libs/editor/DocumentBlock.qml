pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic as Controls
import Foluma.Text as Rich

// One document block. The block type picks the body from a fixed map below.
// As a BlockSweep it hands a drag that leaves the block to the view, whatever the block shows.
BlockSweep {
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
    required property int imageWidth
    required property string imageAlign
    required property string imageCaption
    required property string extensionType
    required property string extensionText
    required property var blockProperties
    readonly property DocumentView view: documentView
    readonly property bool hovered: !view.visualExport && pointer.hovered
    // What the block shows, without its gutter.
    readonly property Item shownItem: body
    readonly property Component customBody: view.blockViewFor(blockType, extensionType)
    readonly property bool editing: !!body.item && !!body.item.editor && body.item.editor.activeFocus
    readonly property bool gutterFocused: !!gutterLoader.item && gutterLoader.item.activeFocus
    // The pointer is on the unsaved line below this block, so the gutter belongs to that line.
    readonly property bool onDraft: !!draft.item && pointer.point.position.y >= rowHeight
    readonly property bool showGutter: !view.visualExport && view.markdownEditing && ((hovered && !view.keyboardUsed) || gutterFocused || view.dragBlockId === blockId)
    readonly property real firstLineCenter: body.y + (body.item ? body.item.firstLineCenter : 12)
    // Set in below the heading of its section.
    readonly property int inset: taskId && blockType !== "task" ? view.sectionInset : 0
    readonly property int notes: view.noteCounts[blockId] || 0

    // Names the type of a line that has no text yet. Quieter than text: smaller, lighter, centred on the caret.
    component EmptyHint: Text {
        required property DocumentView view
        leftPadding: 2
        color: view.muted
        opacity: 0.8
        font.family: view.bodyFont.family
        font.pixelSize: view.bodyFont.pixelSize - 3
    }

    function focusCaret(direction: int, x: real): bool {
        const editor = body.item?.editor;
        if (!editor)
            return false;
        if (body.item.table)
            return body.item.openCell(direction < 0);
        editor.forceActiveFocus(Qt.OtherFocusReason);
        const line = editor.positionToRectangle(direction < 0 ? editor.length : 0);
        const horizontal = editor.mapFromItem(view, x, 0).x;
        editor.deselect();
        editor.cursorPosition = editor.positionAt(horizontal, line.y + line.height / 2, TextEdit.CursorBetweenCharacters);
        // A short line must not pull the caret left for the lines after it.
        view.goalColumn = {
            blockId,
            at: editor.cursorPosition,
            x
        };
        return true;
    }
    function arrow(key: int, extend: bool): bool {
        return !!body.item?.arrow && body.item.arrow(key, extend);
    }
    function newLine(): bool {
        return !!body.item?.newLine && body.item.newLine();
    }

    function focusDraft(): void {
        if (draft.item)
            draft.item.editor.forceActiveFocus(Qt.OtherFocusReason);
    }
    function focusTextOffset(offset: int): bool {
        const editor = body.item?.editor;
        if (!editor)
            return false;
        if (body.item.table)
            return body.item.openCell(offset < 0);
        editor.forceActiveFocus(Qt.OtherFocusReason);
        editor.deselect();
        editor.cursorPosition = offset < 0 ? editor.length : Math.min(offset, editor.length);
        return true;
    }

    function focusBlockContents(): void {
        const contents = body.item as Item;
        if (!contents || focusTextOffset(0))
            return;
        // Enter reaches the first tabbable control in an extension, never another block.
        const next = contents.nextItemInFocusChain(true);
        // When there is no next target, Qt can return contents itself.
        for (let item = next?.parent; item; item = item.parent) {
            if (item === contents) {
                next.forceActiveFocus(Qt.TabFocusReason);
                return;
            }
        }
        // macOS may omit buttons from the normal Tab chain. An explicit Enter still lets
        // the user enter this block, without changing system or application Tab behavior.
        firstKeyboardControl(contents)?.forceActiveFocus(Qt.TabFocusReason);
    }

    function firstKeyboardControl(item: Item): Item {
        if (!item.visible || !item.enabled)
            return null;
        if (item.activeFocusOnTab || (item.focusPolicy & Qt.TabFocus))
            return item;
        for (const child of item.children) {
            const control = firstKeyboardControl(child);
            if (control)
                return control;
        }
        return null;
    }

    function renderedOffset(raw: int): int {
        return body.item.renderedAt(raw);
    }
    function verticalSelectionPosition(previous: int, direction: int, x: real): int {
        return body.item.verticalSelectionPosition(previous, direction, x);
    }
    function selectionEdge(direction: int): int {
        return direction < 0 ? body.item.editor.length : 0;
    }
    function selectionX(raw: int): real {
        const editor = body.item.editor;
        const caret = editor.positionToRectangle(raw);
        return editor.mapToItem(view, caret.x, caret.y).x;
    }
    function horizontalSelectionPosition(previous: int, direction: int): int {
        return body.item.horizontalSelectionPosition(previous, direction);
    }
    function commitEdit(): bool {
        if (body.item?.table)
            return body.item.commitCell();
        if (body.item?.caption)
            return body.item.caption.commit();
        return !body.item || !body.item.editor || body.item.editor.commit();
    }
    function editCaption(): void {
        body.item?.caption?.forceActiveFocus(Qt.OtherFocusReason);
    }
    function releaseEditorFocus(): void {
        body.item.editor.deselect();
        body.item.editor.focus = false;
    }
    function restoreSelection(anchor: int, position: int): void {
        const editor = body.item.editor;
        editor.forceActiveFocus(Qt.OtherFocusReason);
        if (anchor === position) {
            editor.deselect();
            editor.cursorPosition = position;
        } else {
            editor.select(anchor, position);
        }
    }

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

    // Rendered position under a scene point when a sweep starts here. A raw editor gives up its caret and
    // selection, so the block shows its rendering while text across blocks is selected.
    function sweepPositionAt(point: point): int {
        return body.item && body.item.sweepPositionAt ? body.item.sweepPositionAt(point) : 0;
    }
    // Selects rendered [from, to) inside this block, for a sweep that comes back to where it began.
    function selectRendered(from: int, to: int): void {
        if (body.item && body.item.selectRendered)
            body.item.selectRendered(from, to);
    }
    onSweepStarted: (pressScene, scene) => view.beginSweep(index, sweepPositionAt(pressScene), scene)
    onSwept: scene => view.sweepTo(scene)
    onSweepFinished: view.endSweep()

    objectName: "block_" + blockId
    // ListView owns a delegate's x and resets it for some rows only, so the inset is a translation.
    transform: Translate {
        x: block.view.contentInset
    }
    width: view.blockWidth
    // Items of a checklist are blocks of their own, but stand as close as the items of any list.
    readonly property bool tight: blockType === "check" && (draft.active ? view.draftPrefix.startsWith("- [") : (view.revision, view.blocks.blockAt(index + 1).blockType === "check"))
    readonly property real rowHeight: tight ? Math.max(body.height - 1, commentMarker.height) : Math.max(body.height, 28) + 8
    height: rowHeight + (draft.active ? view.spacing + draft.height : 0)
    opacity: view.dragBlockId && index >= view.dragRow && index < view.dragRow + view.dragCount ? 0.4 : 1

    // Covers the gutter too, so the pointer can travel from the text to the icons.
    HoverHandler {
        id: pointer
    }
    Rectangle {
        objectName: "focusedBlock_" + block.blockId
        visible: block.view.hasBlockFocus && block.view.activeBlockId === block.blockId
        x: body.x - 6
        width: block.width - x
        height: block.rowHeight
        radius: block.view.viewTheme.radiusSmall
        color: "transparent"
        border.color: block.view.accent
        border.width: 1
        Accessible.ignored: true
    }
    Rectangle {
        objectName: "blockRange_" + block.blockId
        visible: (block.blockType === "image" || block.blockType === "table" || (block.blockType === "attachment" && !!block.customBody) || (!!block.extensionType && !!block.customBody)) && block.view.inRange(block.index)
        z: 2
        x: body.x - 6
        width: block.width - x
        height: block.height
        radius: view.viewTheme.radiusSmall
        color: view.selectionColor
        opacity: 0.35
    }
    Loader {
        id: body
        x: view.gutterWidth + block.inset
        y: 4
        width: Math.max(0, block.width - x - Math.max(block.notes ? 72 : 0, markers.width ? markers.width + 8 : 0))
        // Text selected in a view of a plugin ends the selection of the document, as in any other block.
        onActiveFocusChanged: {
            if (activeFocus && block.customBody && block.customBody !== block.view.blockViews["view-source"]) {
                block.view.clearRange();
                block.view.clearSelection();
                block.view.activeBlockId = block.blockId;
            }
        }
        sourceComponent: block.customBody ?? (block.blockType === "image" ? imageBody : textBody)
        onLoaded: {
            if (sourceComponent === block.view.blockViews["view-source"]) {
                item.sourceMarkdown = Qt.binding(() => block.markdown);
                item.sourceType = Qt.binding(() => block.extensionType);
                item.sourceId = Qt.binding(() => block.blockId);
            }
            // A view that reads its own text has `property DocumentBlock block: null`.
            if (item.block === null)
                item.block = block;
        }
    }
    Loader {
        id: draft
        active: view.draftAfterId === block.blockId
        x: body.x
        // Where the text of a new block below this one would be, so saving it moves nothing.
        y: block.rowHeight + view.spacing + body.y
        width: body.width
        sourceComponent: FocusScope {
            readonly property alias editor: draftEditor
            readonly property real firstLineCenter: (draftEditor.contentHeight, draftEditor.positionToRectangle(0).height / 2)
            height: Math.max(draftEditor.implicitHeight, 28) + 8
            Rich.MarkdownRenderer {
                id: lines
                paragraphLineHeight: view.paragraphLineHeight
            }
            EmptyHint {
                objectName: "paragraphDraftPlaceholder"
                view: block.view
                visible: draftEditor.activeFocus && !draftEditor.text
                text: view.emptyHint(view.draftPrefix)
                y: (draftEditor.cursorRectangle.height - height) / 2
            }
            TextEdit {
                id: draftEditor
                objectName: "paragraphDraftEditor"
                width: parent.width
                font: view.bodyFont
                color: view.foreground
                selectByMouse: true
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.Wrap
                onTextChanged: view.draftText = text
                onCursorRectangleChanged: {
                    if (activeFocus)
                        view.showCaret(draftEditor);
                }
                onActiveFocusChanged: {
                    // The next draft can take the focus before this one goes away.
                    if (!activeFocus && view.draftAfterId === block.blockId && !view.commandMenuActive)
                        view.closeDraft();
                }
                Keys.onShortcutOverride: event => {
                    view.keyboardUsed = true;
                    if (event.matches(StandardKey.Paste) && view.hasImageToPaste())
                        event.accepted = true;
                }
                Keys.onPressed: event => {
                    if (inputMethodComposing)
                        return;
                    // By its text: on some keyboards the slash is Shift+7.
                    if (event.text === "/" && !text) {
                        view.blockCommandsRequested(block.blockId, draftEditor);
                        event.accepted = true;
                    } else if (event.matches(StandardKey.Paste) && view.hasImageToPaste() && !text && view.pasteImage(block.blockId)) {
                        view.closeDraft();
                        view.focusTextAt(block.blockId, -1);
                        event.accepted = true;
                    } else if (event.key === Qt.Key_Escape || (!text && event.key === Qt.Key_Backspace)) {
                        if (view.closeDraft())
                            view.focusTextAt(block.blockId, -1);
                        event.accepted = true;
                    } else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && !(event.modifiers & ~Qt.KeypadModifier)) {
                        view.continueDraft();
                        event.accepted = true;
                    } else if (view.isArrow(event)) {
                        event.accepted = arrow(event.key, !!(event.modifiers & Qt.ShiftModifier));
                    }
                }
                // Leaves the draft at its edge; movement inside its text belongs to Qt.
                function arrow(key: int, extend: bool): bool {
                    const before = key === Qt.Key_Left || key === Qt.Key_Up;
                    const caret = positionToRectangle(cursorPosition);
                    if (key === Qt.Key_Left || key === Qt.Key_Right) {
                        if ((!extend && selectionStart !== selectionEnd) || cursorPosition !== (before ? 0 : length))
                            return false;
                    } else if (Math.abs(caret.y - positionToRectangle(before ? 0 : length).y) >= 0.5) {
                        return false;
                    }
                    const anchor = cursorPosition === selectionStart ? selectionEnd : selectionStart;
                    view.leaveDraft(anchor, cursorPosition, mapToItem(view, caret.x, caret.y).x, key, extend);
                    return true;
                }
                Component.onCompleted: {
                    text = view.draftText;
                    lines.applyParagraphSpacing(textDocument);
                    forceActiveFocus(Qt.OtherFocusReason);
                    Qt.callLater(() => view.showBlock(block.blockId));
                }
            }
        }
    }
    Loader {
        id: gutterLoader
        x: block.inset
        active: !!view.gutter
        sourceComponent: view.gutter
        y: Math.max(0, (block.onDraft ? draft.y + draft.item.firstLineCenter : block.firstLineCenter) - height / 2)
        opacity: block.showGutter ? 1 : 0
        visible: opacity > 0
        onLoaded: item.block = block
    }
    Row {
        id: markers
        anchors.right: parent.right
        y: Math.max(0, block.firstLineCenter - height / 2)
        spacing: 8
        Text {
            objectName: "blockNotes_" + block.blockId
            visible: block.notes > 0
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("%n note(s)", "", block.notes)
            font: block.view.markerFont
            color: block.view.accent
        }
        Loader {
            id: commentMarker
            active: (block.view.localCommentCounts[block.blockId] || 0) > 0
            anchors.verticalCenter: parent.verticalCenter
            sourceComponent: ViewCommentButton {
                objectName: "blockComments_" + block.blockId
                theme: block.view.viewTheme
                count: block.view.localCommentCounts[block.blockId] || 0
                onClicked: block.view.localCommentsRequested(block.blockId)
            }
        }
    }

    Component {
        id: imageBody
        Item {
            id: frame
            readonly property real firstLineCenter: 12
            readonly property Item editor: null
            readonly property alias caption: caption
            readonly property bool selected: view.selectedImageId === block.blockId
            readonly property url url: view.resolveImage(block.markdown)
            readonly property size natural: view.imageSize(url)
            // A picture of known size keeps its place while it is decoded again for a wider column.
            readonly property bool visualReady: picture.status !== Image.Loading
            readonly property bool shown: picture.status === Image.Ready || (picture.status === Image.Loading && natural.width > 0)
            readonly property bool drawing: String(url).toLowerCase().endsWith(".svg")
            // As many pixels as the screen can show in the whole column, and no more than a photo has.
            // The column counts in steps, so a window that is resized does not decode at every pixel.
            readonly property real decodeWidth: {
                const column = Math.ceil(Math.max(1, frame.width) / 512) * 512 * Screen.devicePixelRatio;
                return natural.width > 0 && !drawing ? Math.min(column, natural.width) : column;
            }
            readonly property real ratio: natural.width > 0 && natural.height > 0 ? natural.width / natural.height : picture.implicitWidth / Math.max(1, picture.implicitHeight)
            // Width while a handle is dragged; -1 shows the stored width.
            property real dragWidth: -1
            readonly property real shownWidth: {
                if (dragWidth > 0)
                    return dragWidth;
                if (block.imageWidth > 0)
                    return Math.min(width, block.imageWidth);
                return Math.min(width, 520, 360 * ratio, natural.width || width);
            }
            height: shown ? picture.height + (caption.visible ? 8 + caption.height : 0) : fallback.implicitHeight
            Image {
                id: picture
                objectName: "blockImage_" + block.blockId
                source: frame.url
                x: block.imageAlign === "center" ? (frame.width - width) / 2 : block.imageAlign === "right" ? frame.width - width : 0
                width: frame.shownWidth
                height: frame.shown ? width / frame.ratio : 0
                sourceSize.width: frame.decodeWidth
                sourceSize.height: frame.decodeWidth / Math.max(0.01, frame.ratio)
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                retainWhileLoading: true
                // A click selects the image; keyboard Delete and Escape then act on it through the view.
                TapHandler {
                    enabled: view.blocks.editable
                    onTapped: {
                        view.clearRange();
                        view.clearSelection();
                        view.takeFocus();
                        view.selectedImageId = block.blockId;
                        view.activeBlockId = block.blockId;
                    }
                }
                Rectangle {
                    objectName: "imageFrame_" + block.blockId
                    visible: frame.selected
                    anchors.fill: parent
                    anchors.margins: -2
                    color: "transparent"
                    border.width: 2
                    border.color: view.accent
                    radius: view.viewTheme.radiusExtraSmall
                }
                Repeater {
                    // Corner handles; the left one grows the image to the left, the right one to the right.
                    model: frame.selected && frame.shown ? [-1, 1] : []
                    delegate: Rectangle {
                        id: handle
                        required property int modelData
                        objectName: "imageHandle_" + (modelData < 0 ? "left_" : "right_") + block.blockId
                        // Inside the corner: input outside the image bounds does not reach the handle.
                        x: modelData < 0 ? 4 : picture.width - width - 4
                        y: picture.height - height - 4
                        width: 12
                        height: 12
                        radius: view.viewTheme.radiusExtraSmall
                        color: view.accent
                        border.width: 2
                        border.color: view.selectedTextColor
                        property real startWidth
                        property real pressX
                        // A MouseArea that keeps the grab, so the list does not take the drag as a flick.
                        MouseArea {
                            anchors.fill: parent
                            anchors.margins: -3
                            preventStealing: true
                            cursorShape: handle.modelData < 0 ? Qt.SizeBDiagCursor : Qt.SizeFDiagCursor
                            onPressed: mouse => {
                                handle.startWidth = picture.width;
                                handle.pressX = mapToItem(null, mouse.x, mouse.y).x;
                            }
                            onPositionChanged: mouse => {
                                // A centred image grows on both sides, so the pointer stays on the handle.
                                const moved = mapToItem(null, mouse.x, mouse.y).x - handle.pressX;
                                const grow = moved * handle.modelData * (block.imageAlign === "center" ? 2 : 1);
                                frame.dragWidth = Math.max(48, Math.min(frame.width, handle.startWidth + grow));
                            }
                            onReleased: {
                                const width = Math.round(frame.dragWidth);
                                frame.dragWidth = -1;
                                if (width > 0 && width !== Math.round(handle.startWidth))
                                    view.blocks.setImageLayout(block.blockId, width, block.imageAlign, view.session.revision);
                            }
                            onCanceled: frame.dragWidth = -1
                        }
                    }
                }
                Loader {
                    objectName: "imageTools_" + block.blockId
                    active: frame.selected && !!view.imageTools
                    sourceComponent: view.imageTools
                    anchors.top: parent.top
                    anchors.right: parent.right
                    anchors.margins: 8
                    onLoaded: item.block = block
                }
            }
            ImageCaption {
                id: caption
                block: block
                x: picture.x
                y: picture.height + 8
                width: picture.width
            }
            Text {
                id: fallback
                visible: !frame.shown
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
            readonly property bool table: block.blockType === "table"
            readonly property bool code: block.blockType === "markdown" && /^ {0,3}(```|~~~)/.test(block.markdown)
            readonly property bool quote: block.blockType === "markdown" && /^ {0,3}>/.test(block.markdown)
            readonly property bool rule: block.blockType === "markdown" && /^ {0,3}([-*_])[ \t]*(?:\1[ \t]*){2,}$/.test(block.markdown.trim())
            readonly property bool task: block.blockType === "task"
            readonly property bool done: block.checked || (!!block.taskId && view.isDone(block.taskId))
            // Space around code on its surface.
            readonly property int inset: code ? 12 : 0
            function openCell(last: bool): bool {
                return !!tablePreview.item?.openEdge(last);
            }
            function commitCell(): bool {
                return !tablePreview.item || tablePreview.item.commit();
            }
            // The editor formats its own text, so what is shown and what is edited are one item and share
            // positions. Tables, code and text that cannot be formatted in place still show a rendering
            // until the caret enters; rawAt and renderedAt map between the two.
            readonly property bool live: formatter.exact && !capped
            readonly property string dropCap: block.blockType === "paragraph" ? view.dropCap(block.content) : ""
            // The editor cannot set lines beside a large letter, so such a paragraph is a rendering until it is written in.
            readonly property bool capped: !!dropCap && !edit.activeFocus && edit.selectionStart === edit.selectionEnd
            // Rendered text has a space for a line end. Same length, so positions stay equal.
            readonly property string written: dropCap ? block.content.replace(/\n/g, " ") : block.content
            readonly property TextEdit shown: live ? edit : richText
            readonly property bool rich: table || (!live && !edit.activeFocus && edit.selectionStart === edit.selectionEnd)
            readonly property real firstLineCenter: {
                if (table)
                    return (tablePreview.item?.sizes.rows[0] ?? 24) / 2;
                edit.contentHeight;
                const first = edit.positionToRectangle(0);
                return edit.y + first.y + first.height / 2;
            }
            height: edit.y + (rich ? (table ? tablePreview.height : Math.max(richText.implicitHeight, capped ? capital.lineStep * capital.lines : 0)) : edit.implicitHeight) + (table ? 8 : inset)

            // Raw offset for a rendered position: rendered characters are matched in order and markup is
            // skipped. A start lands on the next shown character, an end right after the previous one.
            function rawAt(position: int, end: bool): int {
                if (live)
                    return formatter.snap(position, end);
                const shown = richText.getText(0, richText.length);
                const raw = written;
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
            // Link under a point of the text: its target, or its token in the rendering; empty without a link.
            function linkUnder(item: Item, position: point): string {
                const at = item.mapToItem(shown, position);
                if (!live)
                    return richText.linkAt(at.x, at.y);
                // The nearest caret place can be on either side of the character that is under the point.
                let index = edit.positionAt(at.x, at.y);
                const line = edit.positionToRectangle(index);
                if (at.y < line.y || at.y > line.y + line.height)
                    return "";
                const starts = place => {
                    const mark = edit.positionToRectangle(place);
                    return mark.y === line.y ? mark.x : NaN;
                };
                while (index > 0 && starts(index) > at.x && starts(index - 1) >= 0)
                    --index;
                while (index < edit.length && starts(index + 1) <= at.x)
                    ++index;
                return formatter.linkAt(index);
            }
            // Raw range of the selection in this block, or null.
            function selectedRange(): var {
                if (edit.selectionStart !== edit.selectionEnd) {
                    const from = live ? rawAt(edit.selectionStart, false) : edit.selectionStart;
                    return {
                        start: from,
                        end: Math.max(from, live ? rawAt(edit.selectionEnd, true) : edit.selectionEnd)
                    };
                }
                if (live || richText.selectionStart === richText.selectionEnd)
                    return null;
                const start = rawAt(richText.selectionStart, false);
                return {
                    start,
                    end: Math.max(start, rawAt(richText.selectionEnd, true))
                };
            }
            function publishSelection(item: TextEdit): void {
                if (view.hasRange)
                    return;
                const range = selectedRange();
                const quote = range ? edit.source(range.start, range.end) : "";
                if (!quote.trim().length) {
                    if (view.selection.blockId === block.blockId)
                        view.clearSelection();
                    return;
                }
                const mark = item.positionToRectangle(item.selectionStart);
                const at = item.mapToItem(view.contentItem, mark.x, mark.y);
                const anchor = view.anchorFor(block.blockId, range.start, range.end, quote);
                anchor.x = at.x;
                anchor.y = at.y;
                const last = item.positionToRectangle(item.selectionEnd);
                anchor.bottom = at.y + last.y + last.height - mark.y;
                view.selectionFormats = formatter.exact ? formatter.formats(range.start, range.end) : [];
                view.activeBlockId = block.blockId;
                view.selection = anchor;
            }
            // Asks for a note on the selection, or on the whole block when nothing is selected.
            function annotate(item: TextEdit, position: point): void {
                const at = item.mapToItem(null, position.x, position.y);
                // Inside a cross-block selection the note quotes the whole selection.
                if (view.inRange(block.index)) {
                    view.annotateRequested(view.selection, at);
                    return;
                }
                if (item.selectionStart === item.selectionEnd)
                    item.selectAll();
                const range = selectedRange();
                const quote = range ? edit.source(range.start, range.end) : "";
                if (!quote.trim().length)
                    return;
                view.activeBlockId = block.blockId;
                view.annotateRequested(view.anchorFor(block.blockId, range.start, range.end, quote), at);
            }
            // Hidden markup before the first or after the last shown character belongs to that edge.
            function atStart(position: int): bool {
                return position <= 0 || (live && formatter.snap(position, true) <= 0);
            }
            function atEnd(position: int): bool {
                return position < 0 || (live ? formatter.snap(position, false) : position) >= shown.length;
            }
            // Rendered position -> offset in the block's raw Markdown (prefix included). A selection that
            // starts at 0 or runs to the end takes the whole prefix or suffix.
            function markdownStart(from: int): int {
                return atStart(from) ? 0 : Math.max(0, block.markdown.indexOf(block.content)) + rawAt(from, false);
            }
            function markdownEnd(to: int): int {
                return atEnd(to) ? block.markdown.length : Math.max(0, block.markdown.indexOf(block.content)) + rawAt(to, true);
            }
            function markdownSlice(from: int, to: int): string {
                return table ? block.markdown : block.markdown.substring(markdownStart(from), markdownEnd(to));
            }
            function markdownHead(from: int): string {
                return table ? "" : block.markdown.substring(0, markdownStart(from));
            }
            function markdownTail(to: int): string {
                return table ? "" : block.markdown.substring(markdownEnd(to));
            }
            function contentOffset(from: int): int {
                return table || atStart(from) ? 0 : rawAt(from, false);
            }
            function textOrigin(from: int): point {
                const mark = shown.positionToRectangle(Math.max(0, from));
                return shown.mapToItem(block, mark.x, mark.y);
            }
            function richPositionAt(scenePoint: point): int {
                if (table)
                    return 0;
                const local = shown.mapFromItem(null, scenePoint.x, scenePoint.y);
                return shown.positionAt(local.x, local.y);
            }
            // Shows this block's part of a cross-block selection.
            property bool spanned: false
            function applySpan(): void {
                if (view.inRange(block.index)) {
                    const part = view.spanPart(block.index);
                    spanned = true;
                    shown.select(part.from, part.to < 0 ? shown.length : part.to);
                } else if (spanned) {
                    spanned = false;
                    shown.deselect();
                }
            }
            Connections {
                target: view
                function onRangeRevisionChanged(): void {
                    area.applySpan();
                }
            }
            // Rendered position for a raw offset: the inverse of rawAt.
            function renderedAt(raw: int): int {
                if (live)
                    return raw;
                const shown = richText.getText(0, richText.length);
                const content = written;
                let next = 0;
                for (let i = 0; i < shown.length; ++i) {
                    const found = content.indexOf(shown[i], next);
                    if (found < 0)
                        continue;
                    if (found >= raw)
                        return i;
                    next = found + 1;
                }
                return shown.length;
            }
            function horizontalSelectionPosition(previous: int, direction: int): int {
                if (live)
                    return formatter.step(previous, direction);
                const at = renderedAt(previous);
                if (direction < 0 ? at <= 0 : at >= richText.length)
                    return -1;
                // Move in the visible text rather than stopping at hidden Markdown delimiters.
                const text = richText.getText(0, richText.length);
                let next = at + direction;
                const unit = text.charCodeAt(next);
                if (unit >= 0xdc00 && unit <= 0xdfff)
                    next += direction;
                // The letter of a drop cap stands at 1, before the end of its frame and of its paragraph.
                if (direction < 0 && dropCap && next > dropCap.length && next < dropCap.length + 3)
                    next = dropCap.length;
                return rawAt(next, direction > 0);
            }
            function verticalSelectionPosition(previous: int, direction: int, x: real): int {
                const atEnd = previous < 0 ? direction < 0 : direction > 0;
                const edge = edit.positionToRectangle(atEnd ? edit.length : 0);
                let y = edge.y + edge.height / 2;
                if (previous >= 0) {
                    const current = edit.positionToRectangle(previous);
                    if (Math.abs(current.y - edge.y) < 0.5)
                        return -1;
                    y = current.y + current.height * (0.5 + direction);
                }
                const localX = edit.mapFromItem(view, x, 0).x;
                return edit.positionAt(localX, y, TextEdit.CursorBetweenCharacters);
            }
            // A list marker is drawn in the margin and takes no width, so the caret never stops in it.
            function itemStart(position: int): int {
                if (!live || block.blockType !== "markdown")
                    return position;
                const start = lineStart(position);
                const marker = edit.text.substring(start).match(/^[ \t]*(?:[-*+]|\d{1,9}[.)])[ \t]+(?:\[[ xX]\][ \t]+)?/);
                return marker ? Math.max(position, start + marker[0].length) : position;
            }
            function lineStart(position: int): int {
                return position > 0 ? edit.text.lastIndexOf("\n", position - 1) + 1 : 0;
            }
            // Moves the caret, or the moving end of the selection, where Qt cannot: over a list marker and
            // into the next block. False leaves the key to Qt.
            function arrow(key: int, extend: bool): bool {
                const before = key === Qt.Key_Left || key === Qt.Key_Up;
                const direction = before ? -1 : 1;
                const horizontal = key === Qt.Key_Left || key === Qt.Key_Right;
                const at = edit.cursorPosition;
                const caret = edit.positionToRectangle(at);
                if (horizontal) {
                    if (!extend && edit.selectionStart !== edit.selectionEnd)
                        return false;
                    const start = lineStart(at);
                    let next = -1;
                    if (before && start > 0 && at <= itemStart(start))
                        next = start - 1;
                    else if (!before && edit.text[at] === "\n")
                        next = itemStart(at + 1);
                    if (next >= 0) {
                        if (extend)
                            edit.moveCursorSelection(next, TextEdit.SelectCharacters);
                        else
                            edit.cursorPosition = next;
                        return true;
                    }
                    if (before ? at > itemStart(0) : at < edit.length)
                        return false;
                } else if (Math.abs(caret.y - edit.positionToRectangle(before ? 0 : edit.length).y) >= 0.5) {
                    return false;
                }
                const anchor = at === edit.selectionStart ? edit.selectionEnd : edit.selectionStart;
                const goal = view.goalColumn;
                const x = goal && goal.blockId === block.blockId && goal.at === at ? goal.x : edit.mapToItem(view, caret.x, caret.y).x;
                edit.commit();
                if (!edit.saved())
                    return true;
                if (!extend)
                    view.moveCaretToAdjacentBlock(block.blockId, direction, x, horizontal);
                else if (!view.beginKeyboardSelection(block.index, anchor, direction, x, horizontal) && !horizontal)
                    edit.select(anchor, before ? 0 : edit.length);
                return true;
            }
            // Enter: splits the text, continues a list, or opens an empty line. False leaves the key to Qt.
            function newLine(): bool {
                if (code)
                    return leaveCode();
                if (table)
                    return false;
                const row = block.index;
                if (!edit.text && view.count === 1)
                    return true;
                if (edit.selectionStart !== edit.selectionEnd)
                    edit.remove(edit.selectionStart, edit.selectionEnd);
                if (block.blockType === "markdown")
                    return continueList();
                const box = block.blockType === "check" ? "- [ ] " : "";
                const at = edit.cursorPosition;
                const left = edit.source(0, at).replace(/\s+$/, "");
                const right = edit.source(at, edit.length).replace(/^\s+/, "");
                if (left && right) {
                    const split = edit.singleLine ? view.blocks.setContent(block.blockId, left, view.session.revision) && view.blocks.insertAfter(block.blockId, right, view.session.revision) : view.blocks.setContent(block.blockId, left + "\n\n" + box + right, view.session.revision);
                    if (split) {
                        edit.loadModelText();
                        view.focusTextAt(view.blocks.idAt(row + 1), 0);
                    }
                    return true;
                }
                if (!edit.commit())
                    return true;
                // Enter before the first character opens the empty line above the text.
                if (!left && right && row > 0) {
                    view.draftAfterId = view.blocks.idAt(row - 1);
                    return true;
                }
                view.draftPrefix = left ? box : "";
                view.draftAfterId = block.blockId;
                return true;
            }
            // Enter after the closing fence starts a line below the block; elsewhere it is a new line of code.
            function leaveCode(): bool {
                const at = edit.cursorPosition;
                const closed = /^ {0,3}(`{3,}(?!`)|~{3,}(?!~))[^\n]*\n(?:[\s\S]*\n)? {0,3}\1[`~]*\s*$/;
                if (edit.selectionStart !== edit.selectionEnd || edit.getText(at, edit.length).trim() || !closed.test(edit.getText(0, at)))
                    return false;
                if (edit.commit()) {
                    view.draftPrefix = "";
                    view.draftAfterId = block.blockId;
                }
                return true;
            }
            // The next line of a list or quote gets its own marker. Enter on an empty item ends the list; with
            // more lines below, a nested item goes one level up and another one becomes an empty line there.
            function continueList(): bool {
                const start = lineStart(edit.cursorPosition);
                const rest = edit.text.indexOf("\n", start);
                const end = rest < 0 ? edit.length : rest;
                const line = edit.text.substring(start, end);
                const marker = line.match(/^([ \t]*)(?:([-*+>])|(\d{1,9})([.)]))([ \t]+)(\[[ xX]\][ \t]+)?/);
                if (!marker)
                    return false;
                if (!line.substring(marker[0].length).trim()) {
                    if (start === 0)
                        return true;
                    if (rest < 0) {
                        edit.remove(start - 1, end);
                        if (edit.commit())
                            view.draftAfterId = block.blockId;
                    } else if (!indentItem(false)) {
                        const row = block.index;
                        // The extra blank lines are the empty line; without them the two lists are one.
                        if (view.blocks.setContent(block.blockId, edit.text.substring(0, start - 1) + "\n\n\n\n" + edit.text.substring(end + 1), view.session.revision)) {
                            edit.loadModelText();
                            view.focusTextAt(view.blocks.idAt(row + 1), 0);
                        }
                    }
                    return true;
                }
                const at = Math.max(edit.cursorPosition, start + marker[0].length);
                const next = "\n" + marker[1] + (marker[2] || (Number(marker[3]) + 1) + marker[4]) + marker[5] + (marker[6] ? "[ ] " : "");
                edit.insert(at, next);
                edit.cursorPosition = at + next.length;
                return true;
            }
            // Tab puts the list item with the caret, and what is nested in it, one level below the item above;
            // Shift+Tab takes it one level up. False when there is no such level.
            function indentItem(deeper: bool): bool {
                const lines = edit.text.split("\n");
                const read = line => line.match(/^( *)((?:[-*+]|\d{1,9}[.)]) +)/);
                const row = edit.text.substring(0, edit.cursorPosition).split("\n").length - 1;
                const item = read(lines[row]);
                if (!item)
                    return false;
                const indent = item[1].length;
                let above = null;
                for (let i = row - 1; i >= 0 && !above; --i) {
                    const other = read(lines[i]);
                    if (other && (deeper ? other[1].length <= indent : other[1].length < indent))
                        above = other;
                }
                if (!above || (deeper && above[1].length < indent))
                    return false;
                const move = deeper ? above[2].length : indent - above[1].length;
                let end = row + 1;
                while (end < lines.length && (!lines[end].trim() || lines[end].search(/\S/) > indent))
                    ++end;
                const moved = lines.slice(row, end).map(line => !line.trim() ? line : deeper ? " ".repeat(move) + line : line.substring(move));
                // A nested numbered list has to start at 1.
                if (deeper)
                    moved[0] = moved[0].replace(/^( *)\d+/, (all, space) => space + "1");
                const start = lineStart(edit.cursorPosition);
                const fromEnd = start + lines[row].length - edit.cursorPosition;
                edit.remove(start, start + lines.slice(row, end).join("\n").length);
                edit.insert(start, moved.join("\n"));
                edit.cursorPosition = start + moved[0].length - fromEnd;
                return true;
            }
            function sweepPositionAt(scenePoint: point): int {
                if (table) {
                    tablePreview.item?.close();
                    view.forceActiveFocus();
                    return 0;
                }
                if (rich)
                    return richPositionAt(scenePoint);
                // The raw editor had the drag: map its position, then hand the keyboard to the view so the
                // editor commits and the block shows its rendering again.
                const local = edit.mapFromItem(null, scenePoint.x, scenePoint.y);
                const raw = edit.positionAt(local.x, local.y);
                const position = renderedAt(raw);
                edit.deselect();
                // The list is a focus scope: without this, forceActiveFocus would hand focus back to the editor.
                edit.focus = false;
                view.forceActiveFocus();
                // Without the caret a drop cap is a rendering again, with other positions.
                return dropCap ? renderedAt(raw) : position;
            }
            function selectRendered(from: int, to: int): void {
                const clamp = value => Math.max(0, Math.min(shown.length, value));
                if (!table)
                    shown.select(clamp(Math.min(from, to)), clamp(Math.max(from, to)));
            }
            function shiftSelect(anchorRow: int, text: Item, scenePoint: point): void {
                if (anchorRow < 0 || anchorRow === block.index)
                    return;
                const pos = richPositionAt(scenePoint);
                if (anchorRow < block.index)
                    view.selectSpan(anchorRow, 0, block.index, pos);
                else
                    view.selectSpan(block.index, pos, anchorRow, -1);
                view.adoptRange(anchorRow > block.index);
                text.deselect();
                view.forceActiveFocus();
            }

            Rich.MarkdownRenderer {
                id: renderer
                source: area.live ? "" : block.content
                compact: true
                bareCode: true
                paragraphLineHeight: area.code || area.table || edit.singleLine ? 100 : view.paragraphLineHeight
                linkColor: view.accent
                dark: view.dark
                codeBackground: view.codeBackground
                syntaxPalette: view.syntaxPalette
                monospaceFamily: view.codeFont.family
                onLinkRequested: target => view.linkRequested(target)
            }
            Rich.LiveMarkdown {
                id: formatter
                textDocument: edit.textDocument
                kind: view.textKind(block.blockType) || block.blockType
                font: edit.font
                struck: block.checked
                linkColor: view.accent
                markupColor: view.muted
                codeBackground: view.codeBackground
                monospaceFamily: view.codeFont.family
                // While text is being selected markup stays hidden, so nothing moves under the pointer.
                caret: edit.activeFocus && !edit.readOnly && !press.active && edit.selectionStart === edit.selectionEnd ? edit.cursorPosition : -1
            }
            Rectangle {
                objectName: (area.table ? "tableSurface_" : "codeSurface_") + block.blockId
                visible: area.code || area.table
                x: area.table ? tablePreview.x : 0
                width: area.table ? tablePreview.width : parent.width
                height: area.table ? tablePreview.height : parent.height
                radius: view.viewTheme.radius
                color: area.table ? view.viewTheme.surfaceCanvas : view.codeBackground
            }
            Rectangle {
                objectName: "quoteBar_" + block.blockId
                visible: area.quote
                x: 7
                width: 3
                height: parent.height
                radius: 2
                color: view.accent
            }
            Rectangle {
                objectName: "rule_" + block.blockId
                visible: area.rule && area.rich
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                height: 1
                color: view.ruleColor
            }
            Repeater {
                model: area.live ? formatter.guides : []
                delegate: Rectangle {
                    required property var modelData
                    readonly property rect last: {
                        edit.contentHeight;
                        edit.width;
                        return edit.positionToRectangle(modelData.end);
                    }
                    objectName: "listGuide_" + block.blockId
                    x: edit.x + modelData.level * 28 - 20
                    y: edit.y + (last, edit.positionToRectangle(modelData.start).y)
                    width: 1
                    height: edit.y + last.y + last.height - y
                    color: view.ruleColor
                }
            }
            Repeater {
                model: area.live || edit.activeFocus ? formatter.markers : []
                delegate: ListMarker {
                    required property var modelData
                    readonly property rect mark: {
                        edit.contentHeight;
                        edit.width;
                        return edit.positionToRectangle(modelData.position);
                    }
                    objectName: "listMarker_" + block.blockId
                    theme: view.viewTheme
                    label: modelData.label
                    depth: modelData.depth
                    font.family: edit.font.family
                    font.pixelSize: edit.font.pixelSize - 2
                    x: edit.x + mark.x - width
                    y: edit.y + mark.y
                    height: mark.height
                }
            }
            EmptyHint {
                objectName: "emptyHint_" + block.blockId
                view: block.view
                // Markdown prefix of the line with the caret when nothing is written after it, or null.
                readonly property var prefix: {
                    if (!edit.activeFocus || edit.readOnly || area.table || area.code)
                        return null;
                    if (block.blockType !== "markdown")
                        return edit.text ? null : block.blockType === "check" ? "- [ ] " : edit.singleLine ? "#".repeat(block.level) + " " : "";
                    const start = area.lineStart(edit.cursorPosition);
                    const marker = edit.text.substring(start).split("\n", 1)[0].match(/^[ \t]*(?:([-*+])|(>)|\d{1,9}[.)])[ \t]+(\[[ xX]\][ \t]*)?$/);
                    return !marker ? null : marker[3] ? "- [ ] " : marker[1] ? "- " : marker[2] ? "> " : "1. ";
                }
                visible: prefix !== null && !edit.inputMethodComposing
                text: visible ? view.emptyHint(prefix) : ""
                x: edit.x + edit.cursorRectangle.x
                y: edit.y + edit.cursorRectangle.y + (edit.cursorRectangle.height - height) / 2
            }
            Text {
                visible: area.task && !headingMark.item?.visible
                y: edit.y + (edit.positionToRectangle(0).height - height) / 2
                objectName: "taskNumber_" + block.taskId
                text: block.blockType === "task" ? String((view.revision, view.blocks.sectionNumber(block.taskId))).padStart(2, "0") : ""
                font: view.markerFont
                color: view.activeBlockId === block.blockId ? view.accent : view.muted
            }
            // Checklist box from the host style; it toggles through view.blocks.setChecked.
            Loader {
                id: checkBox
                active: block.blockType === "check" && !!view.checkBox
                sourceComponent: view.checkBox
                // The box itself, not its label space, is centred in the marker column.
                x: 9 - (item?.indicator ? item.indicator.x + item.indicator.width / 2 : width / 2)
                y: edit.y + (edit.positionToRectangle(0).height - height) / 2
                onLoaded: item.block = block
            }
            Loader {
                id: headingMark
                active: area.task && !!view.headingMark
                sourceComponent: view.headingMark
                x: -4
                y: edit.y + (edit.positionToRectangle(0).height - height) / 2
                onLoaded: item.block = block
            }
            Loader {
                id: headingTools
                active: area.task && !!view.headingTools
                sourceComponent: view.headingTools
                anchors.right: parent.right
                y: edit.y + (edit.positionToRectangle(0).height - height) / 2
                onLoaded: item.block = block
            }
            TextEdit {
                id: edit
                objectName: "blockEditor_" + block.blockId
                x: area.task ? view.sectionInset : checkBox.active ? 28 : area.code ? 16 : area.quote ? 25 : 0
                y: area.code ? area.inset : !singleLine ? 0 : block.level === 1 ? 10 : block.level === 2 ? 18 : 12
                width: area.width - x - (area.code ? 16 : headingTools.width ? headingTools.width + 12 : 0)
                textFormat: TextEdit.PlainText
                wrapMode: TextEdit.Wrap
                readOnly: !view.blocks.editable
                // A table is written cell by cell; its Markdown is never shown.
                enabled: !area.table
                selectByMouse: true
                persistentSelection: true
                // Stays in place under the rendering so it can take focus at any time.
                color: area.rich ? "transparent" : area.done ? view.muted : singleLine || area.code ? view.foreground : view.bodyForeground
                selectionColor: view.selectionColor
                selectedTextColor: view.selectedTextColor
                // Level 1 is the largest; a task heading is a level 2 heading with a number.
                font: (block.blockType === "heading" || block.blockType === "task") && block.level === 1 ? view.titleFont : block.blockType === "task" || (block.blockType === "heading" && block.level === 2) ? view.headingFont : block.blockType === "heading" ? view.subheadingFont : area.code ? view.codeFont : view.bodyFont
                Accessible.name: block.blockType === "heading" || block.blockType === "task" ? qsTr("Heading") : qsTr("Text block")

                readonly property bool singleLine: block.blockType === "heading" || block.blockType === "task"
                // Model text when editing began; typing is unsaved while text differs from it.
                property string base
                // Part of the text as Markdown; line ends inside a paragraph have a stand-in in the editor.
                function source(from: int, to: int): string {
                    return formatter.toSource(getText(from, to));
                }
                function saved(): bool {
                    return text === formatter.fromSource(block.content);
                }
                function commit(): bool {
                    if (saved())
                        return true;
                    const written = formatter.source();
                    if (!view.blocks.setContent(block.blockId, written, view.session.revision))
                        return false;
                    base = formatter.fromSource(block.content);
                    // Saving may have joined lines or moved some text to new blocks. Show what this block
                    // has now; the old text would be saved a second time.
                    if (text !== base) {
                        const at = cursorPosition;
                        text = base;
                        cursorPosition = Math.min(at, length);
                    }
                    return true;
                }
                function applyFocus(): void {
                    if (view.focusBlockId !== block.blockId)
                        return;
                    view.focusBlockId = "";
                    if (area.table) {
                        area.openCell(false);
                        return;
                    }
                    forceActiveFocus(Qt.OtherFocusReason);
                    selectAll();
                }
                function applyReveal(): void {
                    const anchor = view.reveal;
                    if (anchor && anchor.blockId === block.blockId && anchor.end <= length && source(anchor.start, anchor.end) === anchor.quote)
                        select(anchor.start, anchor.end);
                }
                function loadModelText(): void {
                    text = base = formatter.fromSource(block.content);
                    renderer.applyParagraphSpacing(textDocument);
                    area.applySpan();
                }
                Component.onCompleted: {
                    loadModelText();
                    applyFocus();
                    applyReveal();
                }
                // The model text wins unless the user has unsaved typing in this block.
                Connections {
                    target: block
                    function onContentChanged(): void {
                        if (!edit.activeFocus || edit.text === edit.base)
                            edit.loadModelText();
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
                    function onFormatRequested(format: string, url: string): void {
                        const range = view.hasRange || area.table || area.code || edit.readOnly ? null : area.selectedRange();
                        if (!range)
                            return;
                        const at = formatter.toggleFormat(range.start, range.end, format, url);
                        if (!area.rich)
                            edit.select(at.x, at.y);
                        if (!edit.activeFocus)
                            edit.commit();
                        // The same text can stay selected, and then nothing else reports the new format.
                        area.publishSelection(area.rich ? richText : edit);
                    }
                }
                onActiveFocusChanged: {
                    if (activeFocus) {
                        view.clearRange();
                        // Writing in this block ends a selection left in another one.
                        if (view.selection.blockId !== block.blockId)
                            view.clearSelection();
                        richText.deselect();
                        base = formatter.fromSource(block.content);
                        view.activeBlockId = block.blockId;
                        leaveMarker();
                    } else {
                        commit();
                    }
                }
                function leaveMarker(): void {
                    if (!activeFocus || selectionStart !== selectionEnd)
                        return;
                    const start = area.itemStart(cursorPosition);
                    if (start !== cursorPosition)
                        cursorPosition = start;
                }
                onCursorPositionChanged: leaveMarker()
                // An edit can put a marker around a caret that does not move, and undo places its caret last.
                onTextChanged: Qt.callLater(leaveMarker)
                onCursorRectangleChanged: {
                    if (activeFocus && !press.active)
                        view.showCaret(edit);
                }
                onSelectedTextChanged: area.publishSelection(edit)
                Keys.onShortcutOverride: event => {
                    view.keyboardUsed = true;
                    if (view.blocks.editable && ((event.matches(StandardKey.Paste) && view.hasImageToPaste()) || event.matches(StandardKey.Undo) || event.matches(StandardKey.Redo)))
                        event.accepted = true;
                }
                Keys.onPressed: event => {
                    const cut = event.matches(StandardKey.Cut) && !readOnly;
                    if ((cut || event.matches(StandardKey.Copy)) && selectionStart !== selectionEnd) {
                        // The clipboard gets the Markdown, not the stand-ins for line ends.
                        view.copyText(source(selectionStart, selectionEnd));
                        if (cut)
                            remove(selectionStart, selectionEnd);
                        event.accepted = true;
                        return;
                    }
                    if (!view.blocks.editable)
                        return;
                    // Cocoa can mark dedicated arrow keys as keypad events, even without a modifier held.
                    const navigationModifiers = event.modifiers & ~Qt.KeypadModifier;
                    if (navigationModifiers === Qt.NoModifier && !inputMethodComposing && (event.key === Qt.Key_Backspace || event.key === Qt.Key_Delete)) {
                        const direction = event.key === Qt.Key_Backspace ? -1 : 1;
                        // Backspace at the start of a list item takes it one level up, and at the first level joins
                        // it to the item above.
                        const start = area.lineStart(cursorPosition);
                        if (direction < 0 && selectionStart === selectionEnd && cursorPosition > start && cursorPosition === area.itemStart(start)) {
                            if (!area.live || !area.indentItem(false))
                                remove(Math.max(0, start - 1), cursorPosition);
                            event.accepted = true;
                            return;
                        }
                        // Nothing is left to delete in the block, so the block itself goes; a task heading takes
                        // its task with it. Unsaved typing goes along, so one undo brings it all back.
                        if (length === 0) {
                            view.removeEmptyBlock(block.blockId);
                            event.accepted = true;
                            return;
                        }
                        const whole = length > 0 && selectionStart === 0 && selectionEnd === length;
                        const edge = selectionStart === selectionEnd && cursorPosition === (direction < 0 ? 0 : length);
                        if ((whole || edge) && commit() && view.eraseParagraphBoundary(block.blockId, direction, whole)) {
                            event.accepted = true;
                            return;
                        }
                    }
                    if (block.blockType === "markdown" && area.live && !inputMethodComposing && (event.key === Qt.Key_Backtab || (event.key === Qt.Key_Tab && navigationModifiers === Qt.NoModifier))) {
                        area.indentItem(event.key === Qt.Key_Tab);
                        event.accepted = true;
                        return;
                    }
                    if (event.text === "/" && length === 0 && block.blockType === "paragraph" && !inputMethodComposing) {
                        view.blockCommandsRequested(block.blockId, edit);
                        event.accepted = true;
                        return;
                    }
                    if (view.isArrow(event) && !inputMethodComposing) {
                        // The only block, still empty, has nowhere to go; leaving it would remove it.
                        event.accepted = (!text && view.isOnlyText(block.index)) || area.arrow(event.key, navigationModifiers === Qt.ShiftModifier);
                        return;
                    }
                    const undo = event.matches(StandardKey.Undo);
                    const redo = event.matches(StandardKey.Redo);
                    if (undo || redo) {
                        // An uncommitted change belongs to the editor; committed changes belong to the document.
                        if (!saved() || (redo && canRedo))
                            return;
                        if (undo && view.session.canUndo) {
                            Qt.callLater(view.followCaret);
                            view.session.undo();
                            event.accepted = true;
                        } else if (redo && view.session.canRedo) {
                            Qt.callLater(view.followCaret);
                            view.session.redo();
                            event.accepted = true;
                        }
                        return;
                    }
                    if (!event.matches(StandardKey.Paste) || !view.hasImageToPaste())
                        return;
                    const before = source(0, cursorPosition).replace(/\s+$/, "");
                    const after = source(cursorPosition, length).replace(/^\s+/, "");
                    if (block.blockType === "paragraph" && before && after) {
                        if (view.pasteImage(block.blockId, before, after)) {
                            loadModelText();
                            cursorPosition = length;
                        }
                    } else if (commit()) {
                        view.pasteImage(block.blockId);
                    }
                    event.accepted = true;
                }
                Keys.onEscapePressed: {
                    commit();
                    deselect();
                    focus = false;
                    view.forceActiveFocus(Qt.OtherFocusReason);
                    view.editingEnded();
                }
                function enter(event): void {
                    if (readOnly || inputMethodComposing)
                        return;
                    if (!(event.modifiers & ~Qt.KeypadModifier)) {
                        event.accepted = area.newLine();
                    } else if (singleLine || (event.modifiers & (Qt.ControlModifier | Qt.MetaModifier))) {
                        commit();
                        event.accepted = true;
                    } else {
                        event.accepted = false;
                    }
                }
                Keys.onReturnPressed: event => enter(event)
                Keys.onEnterPressed: event => enter(event)
                HoverHandler {
                    cursorShape: Qt.IBeamCursor
                }
                PointHandler {
                    id: press
                    acceptedButtons: Qt.LeftButton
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
                // Takes the right button before the editor does: its focus would drop a selection across blocks.
                MouseArea {
                    anchors.fill: parent
                    enabled: !area.rich
                    acceptedButtons: Qt.RightButton
                    cursorShape: Qt.IBeamCursor
                    onClicked: mouse => area.annotate(edit, Qt.point(mouse.x, mouse.y))
                }
            }
            Loader {
                id: tablePreview
                active: area.table
                width: area.width
                sourceComponent: DocumentTable {
                    objectName: "blockTable_" + block.blockId
                    view: block.view
                    blockId: block.blockId
                    source: block.content
                    onAnnotationRequested: pos => {
                        view.activeBlockId = block.blockId;
                        view.annotateRequested(view.anchorFor(block.blockId, 0, block.content.length, block.content), pos);
                    }
                }
            }
            TableAdd {
                id: addRow
                objectName: "tableAddRow_" + block.blockId
                view: block.view
                visible: area.table && view.blocks.editable
                opacity: block.hovered || hovered || addColumn.hovered ? 1 : 0
                x: tablePreview.x
                y: tablePreview.height
                width: tablePreview.width
                height: 20
                topInset: 4
                text: qsTr("Add row")
                onClicked: tablePreview.item.addRow()
            }
            // In the margin beside the block, so the pointer goes from one to the other without a gap.
            TableAdd {
                id: addColumn
                objectName: "tableAddColumn_" + block.blockId
                view: block.view
                visible: addRow.visible
                opacity: addRow.opacity
                x: tablePreview.x + tablePreview.width
                width: 20
                height: tablePreview.height
                leftInset: 4
                text: qsTr("Add column")
                onClicked: tablePreview.item.addColumn()
            }
            Rectangle {
                objectName: "blockSelectionCaret_" + block.blockId
                readonly property var endpoint: view.keyboardSelection
                readonly property rect mark: visible && endpoint ? area.shown.positionToRectangle(endpoint.end) : Qt.rect(0, 0, 0, 0)
                visible: area.shown.visible && view.activeFocus && view.hasRange && endpoint !== null && endpoint.row === block.index
                x: edit.x + mark.x
                y: edit.y + mark.y
                width: Math.max(1, mark.width)
                height: mark.height
                color: view.foreground
                z: 1
            }
            // Selectable rendering on top of the editor; a plain click moves the caret into the raw text.
            TextEdit {
                id: richText
                objectName: "blockRich_" + block.blockId
                visible: area.rich && !area.table
                // The rule is drawn on its own; the text under it still takes the click.
                opacity: area.rule ? 0 : 1
                // A quote brings its own indent.
                x: area.quote ? 0 : edit.x
                y: edit.y
                width: edit.x + edit.width - x
                readOnly: true
                textFormat: TextEdit.RichText
                // The block gap comes from the list, so drop the renderer's paragraph and list margins.
                // A done item reads as done: struck through and muted.
                text: area.live ? "" : area.dropCap ? renderer.html.replace("<p>^" + area.dropCap, capital.place + "<p>") : block.checked ? "<div style=\"text-decoration: line-through\">" + renderer.html + "</div>" : renderer.html
                wrapMode: TextEdit.Wrap
                selectByMouse: true
                persistentSelection: true
                font: edit.font
                color: area.done ? view.muted : view.bodyForeground
                selectionColor: view.selectionColor
                selectedTextColor: view.selectedTextColor
                onSelectedTextChanged: area.publishSelection(richText)
                HoverHandler {
                    cursorShape: Qt.IBeamCursor
                }
                TapHandler {
                    acceptedButtons: Qt.LeftButton
                    acceptedModifiers: Qt.NoModifier
                    onTapped: point => {
                        if (view.hasRange)
                            view.clearRange();
                        else if (richText.selectionStart !== richText.selectionEnd)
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
                    onTapped: point => area.annotate(richText, point.position)
                }
            }
            // From the top of the capitals in the first line down to the third line. The text keeps the place free
            // with a frame that holds the letter unseen, so it can still be selected and copied.
            Text {
                id: capital
                readonly property real lineStep: capitalMetrics.lineSpacing * view.paragraphLineHeight / 100
                readonly property real bodyCapital: -capitalMetrics.tightBoundingRect("H").y
                // The ink of the letter at 100 px. An accent counts into its height, so nothing stands above the line.
                readonly property rect ink: hundred.tightBoundingRect(area.dropCap)
                // A tail such as the one of Ç needs the fourth line too.
                readonly property int lines: (ink.y + ink.height) * font.pixelSize / 100 > lineStep / 3 ? 4 : 3
                readonly property string place: "<table style=\"float:left\" cellspacing=\"0\" cellpadding=\"0\" border=\"0\" width=\"" + Math.ceil(implicitWidth + 8) + "\"><tr><td><p style=\"-qt-line-height-type:fixed;line-height:" + Math.round(lineStep * (lines - 0.5)) + "px\"><span style=\"font-size:1px;color:transparent\">" + area.dropCap + "</span></p></td></tr></table>"
                objectName: "dropCap_" + block.blockId
                visible: area.capped
                x: richText.x
                y: richText.y + lineStep * 2 + capitalMetrics.ascent - baselineOffset
                text: area.dropCap
                textFormat: Text.PlainText
                font.family: edit.font.family
                font.weight: Font.Bold
                font.pixelSize: Math.max(1, Math.round((lineStep * 2 + bodyCapital) * 100 / Math.max(-ink.y, -hundred.tightBoundingRect("H").y)))
                color: area.done ? view.muted : view.foreground
                Accessible.ignored: true
                FontMetrics {
                    id: capitalMetrics
                    font: edit.font
                }
                FontMetrics {
                    id: hundred
                    font.family: edit.font.family
                    font.weight: Font.Bold
                    font.pixelSize: 100
                }
            }
            // Ctrl+click opens a link and leaves the caret where it is. Every other press goes to the text below.
            MouseArea {
                id: linkArea
                property string link
                x: edit.x
                width: edit.width
                height: parent.height
                enabled: !area.table && !area.code
                cursorShape: Qt.IBeamCursor
                onPressed: mouse => {
                    link = mouse.modifiers === Qt.ControlModifier ? area.linkUnder(linkArea, Qt.point(mouse.x, mouse.y)) : "";
                    mouse.accepted = !!link;
                }
                onClicked: {
                    if (area.live)
                        view.linkRequested(link);
                    else if (!renderer.requestLink(link))
                        view.linkRequested("");
                }
                HoverHandler {
                    acceptedModifiers: Qt.ControlModifier
                    cursorShape: hovered && area.linkUnder(linkArea, point.position) ? Qt.PointingHandCursor : Qt.IBeamCursor
                }
            }
            Row {
                visible: area.code && area.rich
                anchors.right: parent.right
                anchors.rightMargin: 12
                y: 6
                spacing: 4
                Text {
                    objectName: "codeLanguage_" + block.blockId
                    anchors.verticalCenter: parent.verticalCenter
                    text: block.markdown.match(/^ {0,3}(?:`{3,}|~{3,})[ \t]*([^\s`{]*)/)?.[1] ?? ""
                    textFormat: Text.PlainText
                    font.family: view.bodyFont.family
                    font.pixelSize: 12
                    color: view.muted
                }
                Controls.AbstractButton {
                    id: copyCode
                    objectName: "copyCode_" + block.blockId
                    visible: block.hovered
                    focusPolicy: Qt.NoFocus
                    padding: 6
                    text: qsTr("Copy")
                    onClicked: view.copyText(block.markdown.split("\n").slice(1, -1).join("\n"))
                    background: Rectangle {
                        radius: view.viewTheme.radiusSmall
                        color: copyCode.hovered ? view.viewTheme.surfaceRaised : view.codeBackground
                    }
                    contentItem: Text {
                        text: copyCode.text
                        font.family: view.bodyFont.family
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        color: view.accent
                    }
                }
            }
        }
    }
}
