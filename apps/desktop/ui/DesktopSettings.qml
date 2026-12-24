pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import Qavsi.Material3.Theme

// Appearance settings, above the button that opens them. The window owns and persists the values.
// The window is not dimmed, so a colour change shows on the document right away.
SK.Popup {
    id: popup
    objectName: "settingsPopup"
    required property DesktopTheme theme
    required property QtObject target
    // Text size of the page now, and the font family that each text face stands for.
    required property int bodySize
    required property var families
    // Free space below the panel, for the button that opened it.
    property real bottomGap: 8
    // Widest text column in pixels; 0 is the full page.
    readonly property list<int> widths: [560, 640, 720, 0]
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
    topPadding: 0
    bottomPadding: 0
    width: 320
    x: 8
    y: Math.max(8, parent.height - height - bottomGap)

    component SettingRow: RowLayout {
        property alias label: name.text
        property alias labelFont: name.font
        Layout.fillWidth: true
        Layout.preferredHeight: 44
        spacing: 0
        Text {
            id: name
            Layout.fillWidth: true
            font: popup.theme.uiFont
            color: popup.theme.surfaceForeground
        }
    }
    component SectionLabel: Text {
        Layout.topMargin: 8
        Layout.bottomMargin: 6
        font: popup.theme.smallFont
        color: popup.theme.surfaceVariantForeground
    }
    component Divider: Rectangle {
        Layout.fillWidth: true
        Layout.topMargin: 10
        Layout.bottomMargin: 6
        implicitHeight: 1
        color: popup.theme.outlineVariant
    }
    component StepValue: Text {
        Layout.preferredWidth: 36
        horizontalAlignment: Text.AlignHCenter
        font: popup.theme.uiFont
        color: popup.theme.surfaceForeground
    }
    // One of a few choices, side by side in a track.
    component Segments: Rectangle {
        id: segments
        // { value, name, family }
        required property var options
        required property var value
        required property string prefix
        signal chosen(var value)
        implicitHeight: 36
        radius: popup.theme.radiusMedium
        color: popup.theme.surfaceContainer
        Row {
            anchors.fill: parent
            anchors.margins: 4
            Repeater {
                model: segments.options.length
                delegate: T.AbstractButton {
                    id: segment
                    required property int index
                    readonly property var modelData: segments.options[index]
                    objectName: segments.prefix + modelData.value
                    width: parent.width / segments.options.length
                    height: parent.height
                    text: modelData.name
                    checked: segments.value === modelData.value
                    focusPolicy: Qt.TabFocus
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: text
                    Accessible.checked: checked
                    onClicked: segments.chosen(modelData.value)
                    background: Rectangle {
                        radius: popup.theme.radiusSmall
                        color: segment.checked ? popup.theme.secondaryContainer : segment.hovered ? popup.theme.hover : popup.theme.transparent
                        border.width: segment.visualFocus ? 2 : 0
                        border.color: popup.theme.primary
                    }
                    contentItem: Text {
                        text: segment.text
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                        font.family: segment.modelData.family || popup.theme.uiStrongFont.family
                        font.pixelSize: popup.theme.uiStrongFont.pixelSize
                        font.weight: popup.theme.uiStrongFont.weight
                        color: segment.checked ? popup.theme.secondaryContainerForeground : popup.theme.surfaceForeground
                    }
                }
            }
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

    background: RaisedCard {
        theme: popup.theme
    }
    // The StyleKit popup ignores padding for a custom contentItem, so the margin lives here.
    contentItem: Item {
        implicitHeight: rows.implicitHeight + 24
        ColumnLayout {
            id: rows
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            anchors.topMargin: 8
            anchors.bottomMargin: 16
            spacing: 0
            SettingRow {
                label: qsTr("Settings")
                labelFont: popup.theme.chatStrongFont
                StepButton {
                    objectName: "settingsClose"
                    Layout.rightMargin: -10
                    icon.name: "phosphor:x"
                    Accessible.name: qsTr("Close settings")
                    onClicked: popup.close()
                }
            }
            SettingRow {
                label: qsTr("Theme")
                Segments {
                    Layout.preferredWidth: 148
                    prefix: "settingsTheme_"
                    options: [
                        {
                            value: "light",
                            name: qsTr("Light")
                        },
                        {
                            value: "dark",
                            name: qsTr("Dark")
                        }
                    ]
                    value: popup.target.darkTheme ? "dark" : "light"
                    // The button must finish its click before the style rebuilds its theme.
                    onChosen: value => Qt.callLater(() => popup.target.darkTheme = value === "dark")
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
                    // A count, so that a new language changes the text and keeps the buttons. StyleKit draws
                    // rebuilt ones wrongly and can crash later; other lists with translated text do the same.
                    model: popup.schemes.length
                    delegate: SK.Button {
                        id: chip
                        required property int index
                        readonly property var modelData: popup.schemes[index]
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
            Divider {}
            SectionLabel {
                text: qsTr("Font")
            }
            Segments {
                Layout.fillWidth: true
                Layout.bottomMargin: 6
                implicitHeight: 44
                prefix: "settingsFace_"
                options: [
                    {
                        value: "sans",
                        name: qsTr("Sans")
                    },
                    {
                        value: "serif",
                        name: qsTr("Serif"),
                        family: popup.families.serif
                    },
                    {
                        value: "mono",
                        name: qsTr("Mono"),
                        family: popup.families.mono
                    }
                ]
                value: popup.target.textFace
                onChosen: value => popup.target.textFace = value
            }
            SettingRow {
                label: qsTr("Text size")
                StepButton {
                    objectName: "settingsTextSmaller"
                    icon.name: "phosphor:minus"
                    Accessible.name: qsTr("Smaller text")
                    enabled: popup.target.textOffset > -2
                    onClicked: popup.target.textOffset -= 1
                }
                StepValue {
                    text: popup.bodySize
                }
                StepButton {
                    objectName: "settingsTextLarger"
                    Layout.rightMargin: -10
                    icon.name: "phosphor:plus"
                    Accessible.name: qsTr("Larger text")
                    enabled: popup.target.textOffset < 6
                    onClicked: popup.target.textOffset += 1
                }
            }
            SettingRow {
                id: widthRow
                readonly property int step: popup.widths.indexOf(popup.target.textWidth)
                label: qsTr("Text width")
                StepButton {
                    objectName: "settingsNarrower"
                    icon.name: "phosphor:minus"
                    Accessible.name: qsTr("Narrower text")
                    enabled: widthRow.step > 0
                    onClicked: popup.target.textWidth = popup.widths[widthRow.step - 1]
                }
                StepValue {
                    objectName: "settingsWidth"
                    text: popup.target.textWidth || qsTr("Full")
                }
                StepButton {
                    objectName: "settingsWider"
                    Layout.rightMargin: -10
                    icon.name: "phosphor:plus"
                    Accessible.name: qsTr("Wider text")
                    enabled: widthRow.step < popup.widths.length - 1
                    onClicked: popup.target.textWidth = popup.widths[widthRow.step + 1]
                }
            }
            Divider {}
            SettingRow {
                label: qsTr("Show conversation")
                SK.Switch {
                    Layout.rightMargin: -8
                    checked: popup.target.showConversation
                    Accessible.name: qsTr("Show conversation")
                    onToggled: popup.target.showConversation = checked
                }
            }
            SettingRow {
                label: qsTr("Language")
                Segments {
                    Layout.preferredWidth: 212
                    prefix: "settingsLanguage_"
                    // Each language is written in its own words, so everyone finds theirs.
                    options: [
                        {
                            value: "",
                            name: qsTr("System")
                        },
                        {
                            value: "en",
                            name: "English"
                        },
                        {
                            value: "tr",
                            name: "Türkçe"
                        }
                    ]
                    value: popup.target.language
                    // The new language rebuilds these buttons, so the click must finish first.
                    onChosen: value => Qt.callLater(() => popup.target.language = value)
                }
            }
        }
    }
}
