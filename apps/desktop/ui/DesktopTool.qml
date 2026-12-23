pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style

// A quiet button: an icon, with or without text, that shows its surface under the pointer.
SK.Button {
    id: tool
    required property DesktopTheme theme
    property string symbol
    // Icon after the text.
    property string trailing
    property string hint
    // Only named in the tooltip; the owner declares the working Shortcut.
    property string shortcut
    property string shortcutText
    property bool active: false
    property int size: 28
    property int iconSize: 18
    property color ink: theme.bodyForeground
    implicitWidth: text ? contentItem.implicitWidth + leftPadding + rightPadding : size
    implicitHeight: size
    leftPadding: text ? 8 : 0
    rightPadding: leftPadding
    topPadding: 0
    bottomPadding: 0
    opacity: enabled ? 1 : 0.4
    Accessible.name: hint || text
    // Only the plate of the tool takes room, so tools can stand close together.
    leftInset: 0
    rightInset: 0
    topInset: 0
    bottomInset: 0
    SK.StyleVariation.variations: ["square", "iconStandard"]
    contentItem: Item {
        implicitWidth: row.implicitWidth
        implicitHeight: row.implicitHeight
        // Qavsi shows a chosen quiet button by its ink alone.
        Rectangle {
            visible: tool.active
            x: -tool.leftPadding
            width: tool.width
            height: tool.height
            radius: tool.theme.radiusSmall
            color: tool.theme.secondaryContainer
        }
        RowLayout {
            id: row
            anchors.centerIn: parent
            spacing: 6
            DesktopGlyph {
                visible: !!tool.symbol
                symbol: tool.symbol
                size: tool.iconSize
                color: tool.ink
            }
            Text {
                visible: !!text
                text: tool.text
                textFormat: Text.PlainText
                Layout.maximumWidth: tool.width - tool.leftPadding - tool.rightPadding - (tool.trailing ? 20 : 0) - (tool.symbol ? tool.iconSize + 6 : 0)
                elide: Text.ElideRight
                font: tool.theme.uiStrongFont
                color: tool.ink
            }
            DesktopGlyph {
                visible: !!tool.trailing
                symbol: tool.trailing
                size: 14
                color: tool.theme.surfaceVariantForeground
            }
        }
    }
    // A press ends the tooltip until the pointer comes back, so it never lies over a menu the tool opens.
    onHoveredChanged: tip.active = hovered && !!(hint || shortcut || shortcutText)
    onPressed: tip.active = false
    Loader {
        id: tip
        active: false
        sourceComponent: Material3ToolTip {
            id: toolTip
            objectName: "toolTip"
            parent: tool
            visible: true
            text: tool.hint || tool.text
            font: tool.theme.smallFont
            // Above the tool, or below it at the top of the window.
            y: tool.mapToItem(null, 0, 0).y < implicitHeight + 12 ? tool.height + 4 : -implicitHeight - 4
            contentItem: RowLayout {
                spacing: tool.theme.spacingSmall
                Text {
                    text: toolTip.text
                    font: toolTip.font
                    color: tool.theme.inverseSurfaceForeground
                }
                Text {
                    objectName: "toolTipKeys"
                    visible: !!text
                    text: tool.shortcutText || (tool.shortcut ? keys.nativeText : "")
                    font: toolTip.font
                    opacity: 0.7
                    color: tool.theme.inverseSurfaceForeground
                }
            }
            // Never active; it only turns the sequence into the text of this platform.
            Shortcut {
                id: keys
                enabled: false
                sequence: tool.shortcut
            }
        }
    }
}
