import QtQuick
import QtQuick.Layouts
import Qavsi.Material3.Style

// Names the control it belongs to, and its keys.
Material3ToolTip {
    id: tip
    required property DesktopTheme theme
    // Only shown; the owner of the control declares the working Shortcut.
    property string shortcut
    property string shortcutText
    objectName: "toolTip"
    font: theme.smallFont
    // Above the control, or below it at the top of the window.
    y: !parent ? 0 : parent.mapToItem(null, 0, 0).y < implicitHeight + 12 ? parent.height + 4 : -implicitHeight - 4
    contentItem: RowLayout {
        spacing: tip.theme.spacingSmall
        Text {
            text: tip.text
            font: tip.font
            color: tip.theme.inverseSurfaceForeground
        }
        Text {
            objectName: "toolTipKeys"
            visible: !!text
            text: tip.shortcutText || (tip.shortcut ? keys.nativeText : "")
            font: tip.font
            opacity: 0.7
            color: tip.theme.inverseSurfaceForeground
        }
    }
    // Never active; it only turns the sequence into the text of this platform.
    Shortcut {
        id: keys
        enabled: false
        sequence: tip.shortcut
    }
}
