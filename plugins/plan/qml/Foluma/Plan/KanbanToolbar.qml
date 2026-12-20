pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import Qt.labs.StyleKit as SK
import QtQuick.Layouts

RowLayout {
    id: root
    required property bool editable
    required property bool showColumnBorder
    required property bool showProgress
    signal addRequested
    signal columnBorderRequested(bool value)
    signal progressRequested(bool value)

    SK.Label {
        Layout.fillWidth: true
        text: qsTr("Kanban")
        font.bold: true
        font.pixelSize: 18
    }
    SK.Button {
        flat: true
        Layout.preferredWidth: 34
        Layout.preferredHeight: 32
        objectName: "kanbanAddTask"
        text: "+"
        enabled: root.editable
        Accessible.name: qsTr("Görev ekle")
        ToolTip.text: Accessible.name
        ToolTip.visible: hovered
        onClicked: root.addRequested()
    }
    SK.Button {
        flat: true
        Layout.preferredWidth: 34
        Layout.preferredHeight: 32
        objectName: "kanbanBoardSettings"
        text: "⚙"
        Accessible.name: qsTr("Pano ayarları")
        ToolTip.text: Accessible.name
        ToolTip.visible: hovered
        onClicked: settings.popup(this, 0, height)
        SK.Menu {
            id: settings
            SK.MenuItem {
                objectName: "kanbanToggleColumnBorder"
                text: qsTr("Kolon çerçevesini göster")
                checkable: true
                checked: root.showColumnBorder
                onTriggered: root.columnBorderRequested(checked)
            }
            SK.MenuItem {
                objectName: "kanbanToggleProgress"
                text: qsTr("İlerlemeyi göster")
                checkable: true
                checked: root.showProgress
                onTriggered: root.progressRequested(checked)
            }
        }
    }
}
