pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import Qavsi.Icons.Material

Rectangle {
    id: header
    property bool windowKitActive: false
    required property bool nativeMacControls
    readonly property Item dragRegion: dragSurface
    signal toggleNavigation
    implicitHeight: 48
    color: "transparent"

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
            icon.name: "material:dock_to_left"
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
    Item {
        id: dragSurface
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        x: header.nativeMacControls ? 78 : 0
        width: Math.max(1, navigationButton.x - x)
        DragHandler {
            enabled: !header.windowKitActive
            target: null
            onActiveChanged: if (active)
                header.Window.window.startSystemMove()
        }
        TapHandler {
            enabled: !header.windowKitActive
            onDoubleTapped: {
                const window = header.Window.window;
                if (window.visibility === Window.Maximized)
                    window.showNormal();
                else
                    window.showMaximized();
            }
        }
    }
}
