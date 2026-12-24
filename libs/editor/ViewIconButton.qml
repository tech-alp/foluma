import QtQuick
import QtQuick.Controls.Basic as Controls

// A button that is only an icon. It is quiet and shows its surface under the pointer; `filled` marks the
// one main action of a view. Say what it does in `text` or Accessible.name.
Controls.AbstractButton {
    id: root
    required property ViewTheme theme
    required property string symbol
    property bool filled: false
    property int size: 28
    property int iconSize: 18
    property color ink: filled ? theme.actionForeground : theme.contentPrimary
    implicitWidth: size
    implicitHeight: size
    padding: 0
    hoverEnabled: true
    opacity: enabled ? 1 : 0.4
    Accessible.name: text
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    contentItem: ViewIcon {
        theme: root.theme
        symbol: root.symbol
        size: root.iconSize
        color: root.ink
    }
    background: Rectangle {
        radius: root.theme.radiusSmall
        color: root.filled ? root.theme.actionPrimary : Qt.alpha(root.theme.contentPrimary, root.hovered || root.down ? 0.07 : 0)
        border.width: root.visualFocus ? 2 : 0
        border.color: root.filled ? root.theme.contentPrimary : root.theme.actionPrimary
    }
}
