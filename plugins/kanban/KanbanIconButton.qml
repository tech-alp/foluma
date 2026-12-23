import QtQuick
import QtQuick.Controls.Basic as Controls

// An icon that shows its surface under the pointer.
Controls.AbstractButton {
    id: root
    required property string symbol
    property int iconSize: 18
    required property int radius
    property color ink: palette.text
    implicitWidth: 28
    implicitHeight: 28
    hoverEnabled: true
    padding: 0
    display: Controls.AbstractButton.IconOnly
    opacity: enabled ? 1 : 0.4
    background: Rectangle {
        radius: root.radius
        color: root.hovered || root.down ? Qt.alpha(root.palette.text, 0.07) : Qt.alpha(root.palette.text, 0)
        border.width: root.visualFocus ? 2 : 0
        border.color: root.palette.highlight
    }
    // The label of a Basic button tints the icon.
    contentItem: Controls.Button {
        focusPolicy: Qt.NoFocus
        enabled: false
        padding: 0
        display: Controls.AbstractButton.IconOnly
        icon.source: Qt.resolvedUrl("icons/" + root.symbol + ".svg")
        icon.width: root.iconSize
        icon.height: root.iconSize
        icon.color: root.ink
        background: null
        Accessible.ignored: true
    }
}
