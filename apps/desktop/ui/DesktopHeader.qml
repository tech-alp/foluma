pragma ComponentBehavior: Bound
import QtQuick

// Left end of the title band. The toggle stands next to the macOS window buttons and keeps
// its place when the sidebar opens or closes. The window owns dragging.
Item {
    id: header
    required property DesktopTheme theme
    // Whether macOS draws its window buttons here; it hides them in full screen.
    required property bool windowButtons
    readonly property Item toggleButton: navigationButton
    signal toggleNavigation
    implicitWidth: navigationButton.x + navigationButton.width
    implicitHeight: 44

    DesktopTool {
        id: navigationButton
        theme: header.theme
        objectName: "toggleNavigation"
        x: header.windowButtons ? 76 : 12
        anchors.verticalCenter: parent.verticalCenter
        // The name tells where the content goes; the strip in the icon is on the left, like the sidebar.
        symbol: "sidebar-simple"
        hint: qsTr("Toggle sidebar")
        onClicked: header.toggleNavigation()
    }
}
