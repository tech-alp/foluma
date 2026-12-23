pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// Sidebar part of the title band. The window owns dragging; this only places the toggle
// next to the macOS traffic lights.
Item {
    id: header
    required property DesktopTheme theme
    required property bool nativeMacControls
    readonly property Item toggleButton: navigationButton
    signal toggleNavigation
    implicitHeight: 44

    RowLayout {
        anchors.fill: parent
        spacing: 0
        Item {
            Layout.preferredWidth: Math.max(header.nativeMacControls ? 96 : 16, header.width - navigationButton.implicitWidth)
        }
        DesktopTool {
            id: navigationButton
            theme: header.theme
            objectName: "toggleNavigation"
            // The name tells where the content goes; the strip in the icon is on the left, like the sidebar.
            symbol: "sidebar-simple"
            hint: qsTr("Toggle sidebar")
            onClicked: header.toggleNavigation()
        }
        Item {
            Layout.fillWidth: true
        }
    }
}
