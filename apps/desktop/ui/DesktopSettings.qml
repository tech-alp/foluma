pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import Qavsi.Material3.Theme

// Appearance settings, centred over the window. The window owns and persists the values.
// The window is not dimmed, so a colour change shows on the document right away.
SK.Popup {
    id: popup
    objectName: "settingsPopup"
    required property Material3Theme theme
    required property QtObject target
    // Seed colours: the brand colour first, then a hue circle. Material3 derives every role from the seed.
    readonly property list<color> seeds: ["#a7e9c8", "#e53935", "#d81b60", "#8e24aa", "#3949ab", "#1e88e5", "#43a047", "#ffb300", "#fb8c00"]
    // Schemes that suit a document app; image-based and extreme ones stay out.
    readonly property var schemes: [
        {
            scheme: MaterialColorScheme.TonalSpot,
            name: qsTr("Soft")
        },
        {
            scheme: MaterialColorScheme.Vibrant,
            name: qsTr("Vivid")
        },
        {
            scheme: MaterialColorScheme.Expressive,
            name: qsTr("Expressive")
        },
        {
            scheme: MaterialColorScheme.Neutral,
            name: qsTr("Neutral")
        },
        {
            scheme: MaterialColorScheme.Monochrome,
            name: qsTr("Mono")
        }
    ]
    focus: true
    modal: true
    dim: false
    padding: 0
    width: 340
    x: Math.round((parent.width - width) / 2)
    y: Math.round((parent.height - height) / 2)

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
    component SectionLabel: Text {
        Layout.topMargin: popup.theme.spacingSmall
        Layout.bottomMargin: popup.theme.spacingSmall
        font: popup.theme.bodyMedium
        color: popup.theme.surfaceForeground
    }
    component StepButton: SK.Button {
        id: step
        display: SK.Button.IconOnly
        SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
        contentItem: Material3ButtonContent {
            control: step
        }
    }
    // A round colour button; the chosen one has a ring and a check mark.
    component Swatch: T.AbstractButton {
        id: swatch
        required property color seed
        required property int index
        readonly property bool chosen: Qt.colorEqual(popup.target.seedColor, seed)
        objectName: "settingsSeed_" + index
        implicitWidth: 32
        implicitHeight: 32
        focusPolicy: Qt.TabFocus
        Accessible.role: Accessible.RadioButton
        Accessible.name: qsTr("Theme colour %1").arg(index + 1)
        Accessible.checked: chosen
        onClicked: popup.target.seedColor = seed
        background: Rectangle {
            radius: width / 2
            color: "transparent"
            border.width: swatch.chosen || swatch.visualFocus ? 2 : 0
            border.color: popup.theme.surfaceForeground
            Rectangle {
                anchors.centerIn: parent
                width: 24
                height: 24
                radius: 12
                color: swatch.seed
                opacity: swatch.hovered && !swatch.chosen ? 0.85 : 1
                Text {
                    anchors.centerIn: parent
                    visible: swatch.chosen
                    text: "✓"
                    font.pixelSize: 14
                    font.bold: true
                    // Readable on light and dark seeds alike.
                    color: Qt.colorEqual(swatch.seed, "#ffb300") || Qt.colorEqual(swatch.seed, "#a7e9c8") ? "#1c1b1f" : "#ffffff"
                }
            }
        }
    }

    background: Rectangle {
        color: popup.theme.surfaceContainerHigh
        border.color: popup.theme.outlineVariant
        radius: popup.theme.radiusLarge
    }
    // The StyleKit popup ignores padding for a custom contentItem, so the margin lives here.
    contentItem: Item {
        implicitWidth: rows.implicitWidth + 40
        implicitHeight: rows.implicitHeight + 40
        ColumnLayout {
            id: rows
            anchors.fill: parent
            anchors.margins: 20
            spacing: 0
            Text {
                Layout.bottomMargin: popup.theme.spacingSmall
                text: qsTr("Settings")
                font: popup.theme.titleMedium
                color: popup.theme.surfaceForeground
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
            SectionLabel {
                text: qsTr("Colour")
            }
            Grid {
                objectName: "settingsSeeds"
                Layout.alignment: Qt.AlignHCenter
                columns: 9
                spacing: 0
                Repeater {
                    model: popup.seeds
                    delegate: Swatch {
                        required property color modelData
                        seed: modelData
                    }
                }
            }
            SectionLabel {
                text: qsTr("Style")
            }
            Flow {
                Layout.fillWidth: true
                spacing: 8
                Repeater {
                    model: popup.schemes
                    delegate: SK.Button {
                        id: chip
                        required property var modelData
                        objectName: "settingsScheme_" + modelData.scheme
                        text: modelData.name
                        checkable: true
                        checked: popup.target.colorScheme === modelData.scheme
                        SK.StyleVariation.variations: ["chipFilter"]
                        contentItem: Material3ChipContent {
                            control: chip
                        }
                        // One scheme is always chosen; the binding comes back after the window updates.
                        onClicked: {
                            popup.target.colorScheme = modelData.scheme;
                            checked = Qt.binding(() => popup.target.colorScheme === chip.modelData.scheme);
                        }
                    }
                }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.topMargin: popup.theme.spacingLarge
                Layout.bottomMargin: popup.theme.spacingSmall
                implicitHeight: 1
                color: popup.theme.outlineVariant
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
