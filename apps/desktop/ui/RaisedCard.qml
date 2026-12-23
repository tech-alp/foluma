import QtQuick
import QtQuick.Effects

// Surface of a card that lies over the window.
Rectangle {
    id: card
    required property DesktopTheme theme
    color: theme.popup
    border.color: theme.outlineVariant
    radius: theme.radiusMedium
    RectangularShadow {
        z: -1
        anchors.fill: parent
        radius: card.radius
        blur: 24
        offset.y: 8
        color: Qt.rgba(0, 0, 0, card.theme.dark ? 0.4 : 0.14)
    }
}
