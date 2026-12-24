import QtQuick
import Qt.labs.StyleKit as SK

// The one main action of a page, floating over it. The small FAB of Material 3.
SK.Button {
    id: button
    required property DesktopTheme theme
    property string symbol
    implicitWidth: 40
    implicitHeight: 40
    padding: 0
    // The surface is the whole button, without the margin of a touch target.
    leftInset: 0
    rightInset: 0
    topInset: 0
    bottomInset: 0
    SK.StyleVariation.variations: ["fabSmall"]
    contentItem: Item {
        DesktopGlyph {
            anchors.centerIn: parent
            symbol: button.symbol
            size: 18
            // A StyleReader misses this colour when the button is created after startup.
            color: button.theme.primaryContainerForeground
        }
    }
}
