import QtQuick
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
        radius: row.theme.radiusSmall
        color: row.highlighted || row.hovered || row.down ? row.theme.hover : row.theme.transparent
    }
    contentItem: MenuRowContent {
        theme: row.theme
        symbol: row.symbol
        text: row.text
        keys: row.keys
        trailing: row.trailing
        labelFont: row.labelFont
    }
}
