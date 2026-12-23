import QtQuick
import QtQuick.Layouts

// What every line of a menu shows, in a popup or in a native menu.
RowLayout {
    id: content
    required property DesktopTheme theme
    property string symbol
    property string text
    property string keys
    property string trailing
    property font labelFont: theme.uiFont
    spacing: theme.spacingSmall
    DesktopGlyph {
        symbol: content.symbol
        size: 18
        color: content.theme.bodyForeground
    }
    Text {
        Layout.fillWidth: true
        text: content.text
        textFormat: Text.PlainText
        elide: Text.ElideRight
        font: content.labelFont
        color: content.theme.surfaceForeground
    }
    Text {
        visible: !!text
        text: content.keys
        font: content.theme.smallFont
        color: content.theme.surfaceVariantForeground
    }
    DesktopGlyph {
        visible: !!content.trailing
        symbol: content.trailing
        size: 14
        color: content.theme.surfaceVariantForeground
    }
}
