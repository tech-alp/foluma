import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK

SK.MenuItem {
    id: item
    required property DesktopTheme theme
    property string symbol
    implicitWidth: 200
    implicitHeight: 30
    leftPadding: 8
    rightPadding: 8
    topPadding: 0
    bottomPadding: 0
    background: Rectangle {
        radius: 6
        color: item.highlighted || item.down ? item.theme.hover : item.theme.transparent
    }
    contentItem: RowLayout {
        opacity: item.enabled ? 1 : 0.4
        spacing: 9
        DesktopGlyph {
            symbol: item.symbol
            size: 17
            color: item.theme.bodyForeground
        }
        Text {
            Layout.fillWidth: true
            text: item.text
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font: item.theme.uiFont
            color: item.theme.surfaceForeground
        }
    }
}
