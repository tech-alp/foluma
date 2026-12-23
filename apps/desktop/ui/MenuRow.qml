import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK

// One line of a menu: symbol, name and its keys. Takes no focus, so the caret stays in the document.
SK.ItemDelegate {
    id: row
    required property DesktopTheme theme
    property string symbol
    property string keys
    // Icon at the end of the row.
    property string trailing
    property font labelFont: theme.uiFont
    implicitWidth: contentItem.implicitWidth + leftPadding + rightPadding
    implicitHeight: 30
    focusPolicy: Qt.NoFocus
    leftPadding: 8
    rightPadding: 8
    topPadding: 0
    bottomPadding: 0
    background: Rectangle {
        radius: 6
        color: row.highlighted || row.hovered || row.down ? row.theme.hover : row.theme.transparent
    }
    contentItem: RowLayout {
        spacing: 9
        DesktopGlyph {
            symbol: row.symbol
            size: 17
            color: row.theme.bodyForeground
        }
        Text {
            Layout.fillWidth: true
            text: row.text
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font: row.labelFont
            color: row.theme.surfaceForeground
        }
        Text {
            visible: !!text
            text: row.keys
            font: row.theme.smallFont
            color: row.theme.surfaceVariantForeground
        }
        DesktopGlyph {
            visible: !!row.trailing
            symbol: row.trailing
            size: 14
            color: row.theme.surfaceVariantForeground
        }
    }
}
