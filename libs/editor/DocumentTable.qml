pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import Foluma.Text as Rich

TableView {
    id: table

    required property string source
    required property color foreground
    required property color headerForeground
    required property color headerBackground
    required property color gridColor
    required property font cellFont

    signal editRequested
    signal annotationRequested(point scenePosition)

    readonly property int cellHeight: Math.max(36, (cellFont.pixelSize > 0 ? cellFont.pixelSize : 14) + 16)
    clip: true
    // Size from the data, not TableView.rows, which can be zero until the first layout.
    height: Math.min(320, cells.tableRowCount * cellHeight + Math.max(0, cells.tableRowCount - 1))
    columnSpacing: 1
    rowSpacing: 1
    boundsBehavior: Flickable.StopAtBounds
    columnWidthProvider: () => Math.max(112, (width - Math.max(0, columns - 1)) / Math.max(1, columns))
    rowHeightProvider: () => cellHeight
    onWidthChanged: forceLayout()
    onHeightChanged: forceLayout()
    Component.onCompleted: Qt.callLater(forceLayout)
    Accessible.name: qsTr("Markdown table")

    model: Rich.MarkdownTableModel {
        id: cells
        source: table.source
        onSourceChanged: Qt.callLater(table.forceLayout)
    }
    ScrollBar.horizontal: ScrollBar {}
    ScrollBar.vertical: ScrollBar {}

    delegate: Rectangle {
        id: cell
        required property int row
        required property string display
        required property int cellAlignment
        implicitWidth: 112
        implicitHeight: table.cellHeight
        color: row === 0 ? table.headerBackground : "transparent"
        border.width: row === 0 ? 0 : 1
        border.color: table.gridColor
        Text {
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 10
            text: cell.display
            textFormat: Text.PlainText
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: cell.cellAlignment
            font.family: table.cellFont.family
            font.pixelSize: table.cellFont.pixelSize > 0 ? table.cellFont.pixelSize : 14
            font.weight: cell.row === 0 ? Font.DemiBold : table.cellFont.weight
            font.letterSpacing: table.cellFont.letterSpacing
            color: cell.row === 0 ? table.headerForeground : table.foreground
        }
        TapHandler {
            onTapped: table.editRequested()
        }
        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: point => table.annotationRequested(point.scenePosition)
        }
    }
}
