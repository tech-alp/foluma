import QtQuick
import QtQuick.Effects
import Qavsi.Material3.Theme

// Surface of a card that lies over the window. The page is surfaceContainer, so the card needs another one.
Rectangle {
    id: card
    required property Material3Theme theme
    color: theme.dark ? theme.surfaceContainerHighest : theme.surfaceContainerLowest
    border.color: theme.outlineVariant
    radius: theme.radiusMedium
    RectangularShadow {
        z: -1
        anchors.fill: parent
        radius: card.radius
        blur: 24
        offset.y: 8
        color: Qt.rgba(0, 0, 0, 0.3)
    }
}
