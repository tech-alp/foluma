pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import Qavsi.Material3.Theme

// Appearance settings opened from the sidebar. The window owns and persists the values.
SK.Popup {
    id: popup
    objectName: "settingsPopup"
    required property Material3Theme theme
    required property QtObject target
    focus: true
    padding: 0
    width: 280

    function openAt(button: Item): void {
        parent = button.Window.window.contentItem;
        const at = button.mapToItem(parent, 0, 0);
        x = 8;
        y = Math.max(8, at.y - implicitHeight - 8);
        open();
    }

    component SettingRow: RowLayout {
        property alias label: name.text
        Layout.fillWidth: true
        Layout.preferredHeight: 40
        Text {
            id: name
            Layout.fillWidth: true
            font: popup.theme.bodyMedium
            color: popup.theme.surfaceForeground
        }
    }
    component StepButton: SK.Button {
        id: step
        display: SK.Button.IconOnly
        SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
        contentItem: Material3ButtonContent {
            control: step
        }
    }

    background: Rectangle {
        color: popup.theme.surfaceContainerHigh
        border.color: popup.theme.outlineVariant
        radius: popup.theme.radiusLarge
    }
    // The StyleKit popup ignores padding for a custom contentItem, so the margin lives here.
    contentItem: Item {
        implicitWidth: rows.implicitWidth + 32
        implicitHeight: rows.implicitHeight + 32
        ColumnLayout {
            id: rows
            anchors.fill: parent
            anchors.margins: 16
            spacing: 0
            Text {
                Layout.bottomMargin: popup.theme.spacingSmall
                text: qsTr("Settings")
                font: popup.theme.titleSmall
                color: popup.theme.surfaceVariantForeground
            }
            SettingRow {
                label: qsTr("Dark theme")
                SK.Switch {
                    objectName: "settingsDarkTheme"
                    checked: popup.target.darkTheme
                    Accessible.name: qsTr("Dark theme")
                    // The Switch must finish its update before the style rebuilds its theme.
                    onToggled: Qt.callLater(() => popup.target.darkTheme = checked)
                }
            }
            SettingRow {
                label: qsTr("Text size")
                StepButton {
                    objectName: "settingsTextSmaller"
                    icon.name: "material:remove"
                    Accessible.name: qsTr("Smaller text")
                    enabled: popup.target.textOffset > -2
                    onClicked: popup.target.textOffset -= 1
                }
                StepButton {
                    objectName: "settingsTextLarger"
                    icon.name: "material:add"
                    Accessible.name: qsTr("Larger text")
                    enabled: popup.target.textOffset < 6
                    onClicked: popup.target.textOffset += 1
                }
            }
            SettingRow {
                label: qsTr("Show conversation")
                SK.Switch {
                    checked: popup.target.showConversation
                    Accessible.name: qsTr("Show conversation")
                    onToggled: popup.target.showConversation = checked
                }
            }
        }
    }
}
