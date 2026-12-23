import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK

// A button that carries a decision. The key one, at most one per surface, stands out in the accent colour.
SK.Button {
    id: button
    required property DesktopTheme theme
    property bool key: false
    // Throws work away.
    property bool danger: false
    property string symbol
    property int iconSize: 16
    property int radius: 8
    readonly property color base: danger ? theme.error : theme.primary
    readonly property color ink: !enabled ? theme.surfaceVariantForeground : key ? (danger ? theme.errorForeground : theme.primaryForeground) : danger ? theme.error : theme.bodyForeground
    implicitWidth: text ? contentItem.implicitWidth + leftPadding + rightPadding : implicitHeight
    implicitHeight: 30
    leftPadding: text ? 13 : 0
    rightPadding: leftPadding
    topPadding: 0
    bottomPadding: 0
    background: Rectangle {
        radius: button.radius
        color: button.key ? (button.enabled ? Qt.darker(button.base, 1.35) : button.theme.secondaryContainer) : button.hovered || button.down ? button.theme.hover : button.theme.transparent
        // The face lies one pixel inside its darker edge.
        Rectangle {
            visible: button.key && button.enabled
            anchors.fill: parent
            anchors.margins: 1
            radius: button.radius - 1
            gradient: Gradient {
                GradientStop {
                    position: 0
                    color: Qt.lighter(button.base, (button.down ? 1 : button.hovered ? 1.28 : 1.18) - (button.theme.dark && !button.down ? 0.11 : 0))
                }
                GradientStop {
                    position: 1
                    color: button.hovered && !button.down ? button.base : Qt.darker(button.base, 1.06)
                }
            }
        }
        Rectangle {
            visible: button.visualFocus
            anchors.fill: parent
            anchors.margins: button.key ? -3 : 0
            radius: button.radius + (button.key ? 3 : 0)
            color: "transparent"
            border.width: 2
            border.color: button.theme.primary
        }
    }
    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight
        RowLayout {
            id: row
            anchors.centerIn: parent
            spacing: 6
            DesktopGlyph {
                visible: !!button.symbol
                symbol: button.symbol
                size: button.iconSize
                color: button.ink
            }
            Text {
                visible: !!text
                text: button.text
                textFormat: Text.PlainText
                font: button.theme.uiStrongFont
                color: button.ink
            }
        }
    }
}
