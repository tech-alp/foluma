import QtQuick
import Qt.labs.StyleKit as SK

// The key action of a surface as an icon alone, in the accent colour.
SK.Button {
    id: button
    required property DesktopTheme theme
    property string symbol
    property int size: 32
    implicitWidth: size
    implicitHeight: size
    padding: 0
    // The surface is the whole button, without the margin of a touch target.
    leftInset: 0
    rightInset: 0
    topInset: 0
    bottomInset: 0
    SK.StyleVariation.variations: ["square", "iconFilled"]
    contentItem: Item {
        DesktopGlyph {
            anchors.centerIn: parent
            symbol: button.symbol
            size: 16
            color: button.enabled ? button.theme.primaryForeground : button.theme.surfaceVariantForeground
        }
    }
}
