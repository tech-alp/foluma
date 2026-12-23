import QtQuick

// The mark of an agent.
Rectangle {
    required property DesktopTheme theme
    implicitWidth: 20
    implicitHeight: 20
    radius: width / 2
    color: theme.primaryContainer
    DesktopGlyph {
        anchors.centerIn: parent
        symbol: "agent"
        size: parent.width
        color: parent.theme.primary
    }
}
