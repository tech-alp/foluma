pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import Qt.labs.StyleKit as SK
import QtQuick.Layouts
import Foluma.Editor

RowLayout {
    id: root
    required property font headingFont
    required property color foreground
    required property real actionSpacing
    required property ViewTheme theme
    property bool visualExport: false
    required property bool stacked
    required property bool readOnly
    required property bool canEdit
    required property bool editable
    required property bool showColumnBorder
    required property bool showProgress
    spacing: actionSpacing
    signal addRequested(string status)
    signal columnBorderRequested(bool value)
    signal progressRequested(bool value)
    signal readOnlyRequested(bool value)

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
    ViewIconButton {
        id: addButton
        // A group has its own button.
        visible: !root.visualExport && !root.stacked
        objectName: "kanbanAddTask"
        symbol: "plus"
        theme: root.theme
        enabled: root.editable
        hint: qsTr("Add a task")
        onClicked: addMenu.popup(addButton, addButton.width - addMenu.width, addButton.height + root.actionSpacing)
        SK.Menu {
            id: addMenu
            popupType: Popup.Item
            width: 216
            leftPadding: 4
            rightPadding: 4
            topPadding: 4
            bottomPadding: 4
            background: ViewCard {
                theme: root.theme
            }
            ViewMenuItem {
                theme: root.theme
                text: qsTr("Add to To do")
                onTriggered: root.addRequested("todo")
            }
            ViewMenuItem {
                theme: root.theme
                text: qsTr("Add to In progress")
                onTriggered: root.addRequested("doing")
            }
            ViewMenuItem {
                theme: root.theme
                objectName: "kanbanAddMenuDone"
                text: qsTr("Add to Done")
                onTriggered: root.addRequested("done")
            }
        }
    }
    ViewIconButton {
        id: settingsButton
        visible: !root.visualExport
        objectName: "kanbanBoardSettings"
        symbol: "sliders-horizontal"
        theme: root.theme
        hint: qsTr("Board settings")
        onClicked: settings.visible ? settings.close() : settings.open()
        SK.Popup {
            id: settings
            popupType: Popup.Item
            width: 236
            x: settingsButton.width - width
            y: settingsButton.height + root.actionSpacing
            leftPadding: root.actionSpacing * 3
            rightPadding: root.actionSpacing * 3
            topPadding: root.actionSpacing * 2
            bottomPadding: root.actionSpacing * 2
            focus: true
            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
            onOpened: progressSwitch.focusSwitch()
            onClosed: settingsButton.forceActiveFocus()
            background: ViewCard {
                theme: root.theme
            }

            contentItem: ColumnLayout {
                spacing: root.actionSpacing
                SettingsRow {
                    id: progressSwitch
                    Layout.fillWidth: true
                    switchName: "kanbanToggleProgress"
                    label: qsTr("Progress bar")
                    checked: root.showProgress
                    onToggled: value => root.progressRequested(value)
                }
                SettingsRow {
                    Layout.fillWidth: true
                    switchName: "kanbanToggleColumnBorder"
                    label: qsTr("Column borders")
                    switchEnabled: !root.stacked
                    checked: root.showColumnBorder
                    onToggled: value => root.columnBorderRequested(value)
                }
                SettingsRow {
                    Layout.fillWidth: true
                    switchName: "kanbanToggleReadOnly"
                    label: qsTr("Read-only")
                    switchEnabled: root.canEdit
                    checked: root.readOnly || !root.canEdit
                    onToggled: value => root.readOnlyRequested(value)
                }
            }
        }
    }
}
