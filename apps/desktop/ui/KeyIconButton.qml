import QtQuick
import Qt.labs.StyleKit as SK

// The key action of a surface as an icon alone, in the accent colour.
SK.Button {
    id: button
    required property DesktopTheme theme
    property string symbol
    property int iconSize: 16
    property int radius: 8
    implicitWidth: implicitHeight
    implicitHeight: 30
    leftPadding: 0
    rightPadding: 0
    topPadding: 0
    bottomPadding: 0
    background: Rectangle {
        radius: button.radius
        color: button.enabled ? Qt.darker(button.theme.primary, 1.35) : button.theme.secondaryContainer
        // The face lies one pixel inside its darker edge.
        Rectangle {
            visible: button.enabled
            anchors.fill: parent
            anchors.margins: 1
            radius: button.radius - 1
            gradient: Gradient {
                GradientStop {
                    position: 0
                    color: Qt.lighter(button.theme.primary, (button.down ? 1 : button.hovered ? 1.28 : 1.18) - (button.theme.dark && !button.down ? 0.11 : 0))
                }
                GradientStop {
                    position: 1
                    color: button.hovered && !button.down ? button.theme.primary : Qt.darker(button.theme.primary, 1.06)
                }
            }
        }
        Rectangle {
            visible: button.visualFocus
            anchors.fill: parent
            anchors.margins: -3
            radius: button.radius + 3
            color: "transparent"
            border.width: 2
            border.color: button.theme.primary
        }
    }
    contentItem: Item {
        DesktopGlyph {
            anchors.centerIn: parent
            symbol: button.symbol
            size: button.iconSize
            color: button.enabled ? button.theme.primaryForeground : button.theme.surfaceVariantForeground
        }
    }
}
