pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import Foluma.Text as Rich

// A table that is read and written in place: a click opens one cell, and the Markdown around it is never shown.
TableView {
    id: table
    required property DocumentView view
    required property string blockId
    required property string source
    readonly property font cellFont: Qt.font({
        family: view.bodyFont.family,
        pixelSize: view.bodyFont.pixelSize - 1
    })
    readonly property font headerFont: Qt.font({
        family: view.bodyFont.family,
        pixelSize: view.bodyFont.pixelSize - 3,
        weight: Font.DemiBold
    })
    readonly property real sidePadding: 14
    readonly property real linePadding: 9
    readonly property var sizes: (cells.source, cells.measure(width, cellFont, headerFont, sidePadding * 2, linePadding * 2))
    // The open cell; -1 when none is.
    property int editRow: -1
    property int editColumn: -1
    readonly property bool writing: editRow >= 0
    // Text of the open cell as the document has it.
    property string base

    // The column whose menu is open.
    property int menuColumn: -1
    onWritingChanged: {
        if (writing)
            view.openTable = table;
        else if (view.openTable === table)
            view.openTable = null;
    }

    signal annotationRequested(point scenePosition)

    function columnStart(column: int): real {
        return sizes.columns.slice(0, Math.max(0, column)).reduce((sum, size) => sum + size, 0);
    }
    function alignment(column: int): int {
        return cells.alignment(column);
    }
    function align(column: int, alignment: int): void {
        if (commit() && cells.alignment(column) !== alignment)
            save(cells.withAlignment(column, alignment));
    }

    function open(row: int, column: int, atEnd: bool): bool {
        if (!view.blocks.editable || !commit() || row < 0 || column < 0 || row >= cells.rowCount() || column >= cells.columnCount())
            return false;
        editRow = row;
        editColumn = column;
        input.text = base = cells.cellSource(row, column);
        input.cursorPosition = atEnd ? input.length : 0;
        input.forceActiveFocus(Qt.OtherFocusReason);
        positionViewAtCell(Qt.point(column, row), TableView.Contain);
        return true;
    }
    function openEdge(atEnd: bool): bool {
        return atEnd ? open(cells.rowCount() - 1, cells.columnCount() - 1, true) : open(0, 0, false);
    }
    function save(markdown: string): bool {
        return view.blocks.setContent(blockId, markdown, view.session.revision);
    }
    function commit(): bool {
        if (!writing || input.text === base)
            return true;
        if (!save(cells.withCell(editRow, editColumn, input.text)))
            return false;
        base = input.text;
        return true;
    }
    function close(): void {
        commit();
        editRow = editColumn = -1;
        input.focus = false;
    }
    function addRow(): void {
        const row = cells.rowCount() - 1;
        if (commit() && save(cells.withRowAfter(row)))
            open(row + 1, 0, false);
    }
    function addColumn(): void {
        const column = cells.columnCount() - 1;
        if (commit() && save(cells.withColumnAfter(column)))
            open(0, column + 1, false);
    }
    // Backspace in an empty cell takes away its row, or else its column, when that holds no text at all.
    function eraseEmpty(): void {
        const rows = cells.rowCount();
        const left = commit() ? cells.withoutEmpty(editRow, editColumn) : "";
        const row = editRow;
        const column = editColumn;
        if (!left || !save(left))
            return;
        if (cells.rowCount() < rows)
            open(row - 1, column, true);
        else
            open(row, Math.max(0, column - 1), true);
    }
    // Moves to another cell, or out of the table at its edges.
    function move(key: int): bool {
        const line = input.cursorRectangle.y;
        if (key === Qt.Key_Up || key === Qt.Key_Down) {
            const up = key === Qt.Key_Up;
            if (Math.abs(line - input.positionToRectangle(up ? 0 : input.length).y) >= 0.5)
                return false;
            const row = editRow + (up ? -1 : 1);
            if (row < 0 || row >= cells.rowCount())
                return leave(up ? -1 : 1, false);
            return open(row, editColumn, up);
        }
        const back = key === Qt.Key_Left;
        if (input.selectionStart !== input.selectionEnd || input.cursorPosition !== (back ? 0 : input.length))
            return false;
        return step(back ? -1 : 1) || leave(back ? -1 : 1, true);
    }
    function step(direction: int): bool {
        const at = editRow * cells.columnCount() + editColumn + direction;
        return at >= 0 && at < cells.rowCount() * cells.columnCount() && open(Math.floor(at / cells.columnCount()), at % cells.columnCount(), direction < 0);
    }
    function leave(direction: int, horizontal: bool): bool {
        const x = input.mapToItem(view, input.cursorRectangle.x, 0).x;
        if (commit())
            view.moveCaretToAdjacentBlock(blockId, direction, x, horizontal);
        return true;
    }

    clip: true
    // Long tables scroll inside, so only their visible cells exist.
    height: Math.min(640, sizes.height)
    boundsBehavior: Flickable.StopAtBounds
    // A drag selects text across blocks; the wheel and the bars scroll.
    acceptedButtons: Qt.NoButton
    columnWidthProvider: column => sizes.columns[column] ?? 0
    rowHeightProvider: row => row === editRow ? Math.max(sizes.rows[row] ?? 0, Math.ceil(input.implicitHeight) + linePadding * 2) : sizes.rows[row] ?? 0
    onSizesChanged: Qt.callLater(forceLayout)
    Component.onCompleted: Qt.callLater(forceLayout)
    Accessible.name: qsTr("Markdown table")

    model: Rich.MarkdownTableModel {
        id: cells
        source: table.source
        // Undo or an agent can change the open cell or take it away; typing that is not saved stays.
        onSourceChanged: {
            if (!table.writing)
                return;
            if (table.editRow >= rowCount() || table.editColumn >= columnCount())
                table.editRow = table.editColumn = -1;
            else if (input.text === table.base)
                input.text = table.base = cellSource(table.editRow, table.editColumn);
        }
    }
    ScrollBar.horizontal: ScrollBar {}
    ScrollBar.vertical: ScrollBar {}

    delegate: Item {
        id: cell
        required property int row
        required property int column
        required property string display
        required property int cellAlignment
        implicitWidth: 112
        implicitHeight: 40
        Rectangle {
            visible: cell.row > 0
            width: parent.width
            height: 1
            color: table.view.ruleColor
        }
        Rectangle {
            visible: cell.column > 0
            width: 1
            height: parent.height
            color: table.view.ruleColor
        }
        Text {
            anchors.fill: parent
            anchors.leftMargin: table.sidePadding
            anchors.rightMargin: table.sidePadding
            anchors.topMargin: table.linePadding
            text: cell.display
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            horizontalAlignment: cell.cellAlignment
            font: cell.row === 0 ? table.headerFont : table.cellFont
            color: cell.row === 0 ? table.view.muted : table.view.foreground
        }
        HoverHandler {
            cursorShape: Qt.IBeamCursor
        }
        TapHandler {
            onTapped: {
                if (!table.open(cell.row, cell.column, true) || cell.row > 0)
                    return;
                table.menuColumn = cell.column;
                table.view.columnMenuRequested(table, Qt.rect(table.columnStart(cell.column) - table.contentX, 0, cell.width, cell.height));
            }
        }
        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: point => table.annotationRequested(point.scenePosition)
        }
    }

    // The surface of the header and the frame stay in place while the cells scroll sideways.
    Rectangle {
        parent: table
        z: -1
        y: -table.contentY
        width: table.width
        height: table.sizes.rows[0] ?? 0
        topLeftRadius: table.view.viewTheme.radius
        topRightRadius: table.view.viewTheme.radius
        color: table.view.viewTheme.surfaceContainer
    }
    Rectangle {
        parent: table
        z: 1
        width: table.width
        height: table.height
        radius: table.view.viewTheme.radius
        color: "transparent"
        border.color: table.view.ruleColor
    }
    Rectangle {
        parent: table.contentItem
        z: -1
        visible: table.menuColumn >= 0
        x: table.columnStart(table.menuColumn)
        width: table.sizes.columns[table.menuColumn] ?? 0
        height: table.contentHeight
        radius: table.view.viewTheme.radiusSmall
        color: table.view.viewTheme.surfaceContainer
    }
    Rectangle {
        parent: table.contentItem
        z: 2
        visible: table.writing
        x: table.columnStart(table.editColumn)
        y: table.sizes.rows.slice(0, Math.max(0, table.editRow)).reduce((sum, size) => sum + size, 0)
        width: table.sizes.columns[table.editColumn] ?? 0
        height: Math.max(table.sizes.rows[table.editRow] ?? 0, input.implicitHeight + table.linePadding * 2)
        radius: table.view.viewTheme.radiusSmall
        color: table.view.viewTheme.surfaceContainer
        border.width: 2
        border.color: table.view.accent
        TextEdit {
            id: input
            objectName: "tableCell_" + table.blockId
            anchors.fill: parent
            anchors.leftMargin: table.sidePadding
            anchors.rightMargin: table.sidePadding
            anchors.topMargin: table.linePadding
            textFormat: TextEdit.PlainText
            wrapMode: TextEdit.Wrap
            selectByMouse: true
            horizontalAlignment: table.writing ? cells.data(cells.index(table.editRow, table.editColumn), Qt.UserRole + 1) : TextEdit.AlignLeft
            font: table.editRow === 0 ? table.headerFont : table.cellFont
            color: table.view.foreground
            selectionColor: table.view.selectionColor
            selectedTextColor: table.view.selectedTextColor
            Accessible.name: qsTr("Table cell, row %1, column %2").arg(table.editRow + 1).arg(table.editColumn + 1)
            onImplicitHeightChanged: Qt.callLater(table.forceLayout)
            onActiveFocusChanged: {
                if (activeFocus) {
                    table.view.clearRange();
                    table.view.clearSelection();
                    table.view.activeBlockId = table.blockId;
                } else {
                    table.close();
                }
            }
            Keys.onShortcutOverride: event => {
                table.view.keyboardUsed = true;
                if (event.matches(StandardKey.Undo) || event.matches(StandardKey.Redo))
                    event.accepted = true;
            }
            Keys.onPressed: event => {
                if (inputMethodComposing)
                    return;
                const plain = !(event.modifiers & ~Qt.KeypadModifier);
                const undo = event.matches(StandardKey.Undo);
                if (event.key === Qt.Key_Tab && plain) {
                    if (!table.step(1))
                        table.addRow();
                } else if (event.key === Qt.Key_Backtab) {
                    table.step(-1);
                } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
                    // A cell is one line of Markdown.
                    if (!table.open(table.editRow + 1, table.editColumn, true) && table.commit()) {
                        table.view.draftPrefix = "";
                        table.view.draftAfterId = table.blockId;
                    }
                } else if (event.key === Qt.Key_Escape) {
                    table.close();
                    table.view.forceActiveFocus(Qt.OtherFocusReason);
                    table.view.editingEnded();
                } else if (event.key === Qt.Key_Backspace && plain && !length) {
                    table.eraseEmpty();
                } else if (plain && table.view.isArrow(event)) {
                    event.accepted = table.move(event.key);
                    return;
                } else if ((undo || event.matches(StandardKey.Redo)) && text === table.base) {
                    if (undo && table.view.session.canUndo)
                        table.view.session.undo();
                    else if (!undo && table.view.session.canRedo)
                        table.view.session.redo();
                } else {
                    return;
                }
                event.accepted = true;
            }
        }
    }
}
