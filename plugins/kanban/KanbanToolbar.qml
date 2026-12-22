pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import Qt.labs.StyleKit as SK
import QtQuick.Layouts

RowLayout {
    id: root
    required property font headingFont
    required property color menuSurface
    required property color menuOutline
    required property color selectedSurface
    required property color selectedForeground
    required property color foreground
    required property real actionSpacing
    spacing: actionSpacing
    required property bool readOnly
    required property bool canEdit
    required property bool editable
    required property bool showColumnBorder
    required property bool showProgress
    signal addRequested(string status)
    signal columnBorderRequested(bool value)
    signal progressRequested(bool value)
    signal readOnlyRequested(bool value)

    component ToolbarMenu: SK.Menu {
        popupType: Popup.Item
        padding: root.actionSpacing * 2
        background: Rectangle {
            color: root.menuSurface
            border.color: root.menuOutline
            border.width: 1
            radius: root.actionSpacing * 3
        }
    }

    component ToolbarMenuItem: SK.MenuItem {
        id: row
        implicitHeight: root.actionSpacing * 10
        leftPadding: root.actionSpacing * 3
        rightPadding: root.actionSpacing * 3
        indicator: null
        contentItem: RowLayout {
            spacing: root.actionSpacing * 2
            Rectangle {
                id: marker
                visible: row.checkable
                Layout.preferredWidth: root.actionSpacing * 4
                Layout.preferredHeight: Layout.preferredWidth
                radius: root.actionSpacing / 2
                color: "transparent"
                border.color: row.highlighted ? root.selectedForeground : root.foreground
                Text {
                    anchors.centerIn: parent
                    text: row.checked ? "✓" : ""
                    font: row.font
                    color: marker.border.color
                }
            }
            Text {
                Layout.fillWidth: true
                text: row.text
                font: row.font
                color: row.highlighted ? root.selectedForeground : root.foreground
                elide: Text.ElideRight
            }
        }
        background: Rectangle {
            color: row.highlighted ? root.selectedSurface : "transparent"
            radius: root.actionSpacing * 2
        }
    }

    component SettingsRow: RowLayout {
        id: row
        required property string label
        required property string switchName
        property alias checked: control.checked
        property alias switchEnabled: control.enabled
        signal toggled(bool value)
        function focusSwitch(): void {
            control.forceActiveFocus();
        }
        spacing: root.actionSpacing * 3

        SK.Label {
            Layout.fillWidth: true
            text: row.label
            color: root.foreground
            opacity: row.switchEnabled ? 1 : 0.55
            elide: Text.ElideRight
            Accessible.ignored: true
        }
        SK.Switch {
            id: control
            objectName: row.switchName
            Accessible.name: row.label
            onToggled: row.toggled(checked)
        }
    }

    SK.Label {
        Layout.fillWidth: true
        text: qsTr("Kanban")
        font: root.headingFont
        color: root.foreground
        elide: Text.ElideRight
    }
    SK.Button {
        id: addButton
        objectName: "kanbanAddTask"
        SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
        display: SK.Button.IconOnly
        icon.source: Qt.resolvedUrl("icons/kanban-add.svg")
        icon.width: 22
        icon.height: 22
        enabled: root.editable
        Accessible.name: qsTr("Görev eklemek için sütun seçin")
        ToolTip.text: Accessible.name
        ToolTip.visible: hovered
        onClicked: addMenu.popup(addButton, addButton.width - addMenu.width, addButton.height + root.actionSpacing)
        ToolbarMenu {
            id: addMenu
            width: 216
            ToolbarMenuItem {
                text: qsTr("Açık sütununa ekle")
                onTriggered: root.addRequested("todo")
            }
            ToolbarMenuItem {
                text: qsTr("Yapılıyor sütununa ekle")
                onTriggered: root.addRequested("doing")
            }
            ToolbarMenuItem {
                objectName: "kanbanAddMenuDone"
                text: qsTr("Tamamlandı sütununa ekle")
                onTriggered: root.addRequested("done")
            }
        }
    }
    SK.Button {
        id: settingsButton
        objectName: "kanbanBoardSettings"
        SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
        display: SK.Button.IconOnly
        icon.source: Qt.resolvedUrl("icons/kanban-settings.svg")
        icon.width: 22
        icon.height: 22
        Accessible.name: qsTr("Pano ayarları")
        ToolTip.text: Accessible.name
        ToolTip.visible: hovered
        onClicked: settings.visible ? settings.close() : settings.open()
        SK.Popup {
            id: settings
            popupType: Popup.Item
            width: 236
            x: settingsButton.width - width
            y: settingsButton.height + root.actionSpacing
            padding: root.actionSpacing * 3
            focus: true
            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
            onOpened: progressSwitch.focusSwitch()
            onClosed: settingsButton.forceActiveFocus()
            background: Rectangle {
                color: root.menuSurface
                border.color: root.menuOutline
                border.width: 1
                radius: root.actionSpacing * 3
            }

            contentItem: ColumnLayout {
                spacing: root.actionSpacing
                SettingsRow {
                    id: progressSwitch
                    Layout.fillWidth: true
                    switchName: "kanbanToggleProgress"
                    label: qsTr("İlerleme çubuğu")
                    checked: root.showProgress
                    onToggled: value => root.progressRequested(value)
                }
                SettingsRow {
                    Layout.fillWidth: true
                    switchName: "kanbanToggleColumnBorder"
                    label: qsTr("Sütun çerçeveleri")
                    checked: root.showColumnBorder
                    onToggled: value => root.columnBorderRequested(value)
                }
                SettingsRow {
                    Layout.fillWidth: true
                    switchName: "kanbanToggleReadOnly"
                    label: qsTr("Salt okunur mod")
                    switchEnabled: root.canEdit
                    checked: root.readOnly || !root.canEdit
                    onToggled: value => root.readOnlyRequested(value)
                }
            }
        }
    }
}
