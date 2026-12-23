pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import Qavsi.Icons.Material

SK.Button {
    id: tool
    property string symbol
    property string hint
    // Only named in the tooltip; the owner declares the working Shortcut.
    property string shortcut
    property string shortcutText
    icon.name: symbol ? "material:" + symbol : ""
    display: text.length ? SK.Button.TextBesideIcon : SK.Button.IconOnly
    Accessible.name: hint || text
    SK.StyleVariation.variations: ["buttonSmall", "ghost"]
    contentItem: Material3ButtonContent {
        control: tool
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
            // Above the tool, or below it at the top of the window.
            y: tool.mapToItem(null, 0, 0).y < implicitHeight + 12 ? tool.height + 4 : -implicitHeight - 4
            contentItem: RowLayout {
                spacing: 10
                Text {
                    text: toolTip.text
                    font: toolTip.font
                    color: toolTip.tokens.inverseSurfaceForeground
                }
                Text {
                    objectName: "toolTipKeys"
                    visible: !!text
                    text: tool.shortcutText || (tool.shortcut ? keys.nativeText : "")
                    font.family: toolTip.font.family
                    font.pixelSize: toolTip.font.pixelSize
                    font.weight: Font.DemiBold
                    color: toolTip.tokens.inverseSurfaceForeground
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
