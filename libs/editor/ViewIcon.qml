pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic as Controls

// An icon of a view by its Phosphor name; the ending "-fill" or "-bold" picks that style.
// The host draws it with its own icon set through ViewTheme.icon.
Item {
    id: root
    required property ViewTheme theme
    required property string symbol
    property int size: 18
    property color color: theme.contentPrimary
    implicitWidth: size
    implicitHeight: size
    Accessible.ignored: true

    Loader {
        // Read by the host's icon.
        readonly property string symbol: root.symbol
        readonly property int size: root.size
        readonly property color color: root.color
        anchors.centerIn: parent
        sourceComponent: root.theme.icon ?? plain
    }
    // A host without an icon set gets the files of this module.
    Component {
        id: plain
        // The label of a Basic button tints the icon.
        Controls.Button {
            enabled: false
            focusPolicy: Qt.NoFocus
            padding: 0
            display: Controls.AbstractButton.IconOnly
            icon.source: root.symbol ? Qt.resolvedUrl("icons/" + root.symbol + ".svg") : ""
            icon.width: root.size
            icon.height: root.size
            icon.color: root.color
            background: null
            Accessible.ignored: true
        }
    }
}
