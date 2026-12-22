pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import Qavsi.Icons.Material

// Sidebar part of the title band. The window owns dragging; this only places the toggle
// next to the macOS traffic lights.
Item {
    id: header
    required property bool nativeMacControls
    readonly property Item toggleButton: navigationButton
    signal toggleNavigation
    implicitHeight: 48

    RowLayout {
        anchors.fill: parent
        anchors.rightMargin: 12
        spacing: 0
        Item {
            Layout.preferredWidth: Math.max(header.nativeMacControls ? 96 : 16, header.width - navigationButton.implicitWidth - 13)
        }
        SK.Button {
            id: navigationButton
            objectName: "toggleNavigation"
            // The name tells where the content goes; the strip in the icon is on the left, like the sidebar.
            icon.name: "material:dock_to_right"
            Accessible.name: qsTr("Toggle sidebar")
            display: SK.Button.IconOnly
            SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
            contentItem: Material3ButtonContent {
                control: navigationButton
            }
            onClicked: header.toggleNavigation()
        }
        Item {
            Layout.fillWidth: true
        }
    }
}
