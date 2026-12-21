pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import Qavsi.Icons.Material
import Qavsi.Material3.Theme

Rectangle {
    id: nav
    required property ViewerController controller
    required property string fileName
    required property string activeTask
    required property Material3Theme theme
    signal navigate(string taskId)
    signal agentSessionRequested
    signal planRequested(int index)
    signal openRequested
    signal settingsRequested(Item button)
    color: "transparent"

    component OutlineItem: SK.ItemDelegate {
        id: row
        property string sectionNumber: ""
        property string supportingText: ""
        height: supportingText ? 56 : 40
        leftPadding: nav.theme.spacingMedium
        rightPadding: nav.theme.spacingMedium
        icon.name: sectionNumber ? "" : "material:description"
        SK.StyleVariation.variations: [supportingText ? "listTwoLine" : "listOneLine"]
        Accessible.name: supportingText ? text + ", " + supportingText : text
        Accessible.selected: highlighted
        background: Rectangle {
            radius: height / 2
            color: row.highlighted ? nav.theme.secondaryContainer : row.hovered ? nav.theme.surfaceContainerHigh : nav.theme.transparent
            border.width: row.visualFocus ? 1 : 0
            border.color: nav.theme.primary
        }
        contentItem: DesktopNavigationRow {
            theme: nav.theme
            title: row.text
            subtitle: row.supportingText
            symbol: row.icon.name.replace("material:", "")
            trailing: row.sectionNumber
            selected: row.highlighted
        }
    }

    function search(): void {
        input.forceActiveFocus();
        input.selectAll();
    }
    Connections {
        target: nav.controller
        function onModelChanged(): void {
            input.clear();
            outline.contentY = 0;
        }
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: nav.theme.spacingMedium
        anchors.topMargin: 10
        spacing: nav.theme.spacingSmall
        Text {
            objectName: "headerBrand"
            Layout.leftMargin: 1
            Layout.bottomMargin: 6
            text: qsTr("Fomula")
            color: nav.theme.surfaceForeground
            font: nav.theme.titleLarge
        }
        SK.TextField {
            id: input
            objectName: "navigationSearch"
            Layout.fillWidth: true
            SK.StyleVariation.variations: ["textFieldFilledExtraSmall"]
            TextFieldSupport.leadingIcon: "material:search"
            rightPadding: nav.theme.spacingMedium + (shortcutHint.visible ? shortcutHint.implicitWidth + nav.theme.spacingSmall : 0)
            Text {
                id: shortcutHint
                objectName: "navigationSearchShortcut"
                anchors.right: parent.right
                anchors.rightMargin: nav.theme.spacingMedium
                anchors.verticalCenter: parent.verticalCenter
                text: Qt.platform.os === "osx" ? "⌘K" : "Ctrl+K"
                font: nav.theme.labelMedium
                color: nav.theme.surfaceVariantForeground
                visible: input.length === 0 && input.preeditText.length === 0
                Accessible.ignored: true
            }
            placeholderText: qsTr("Search plan")
            readonly property string query: text.trim().toLocaleLowerCase()
            onTextChanged: outline.contentY = 0
            onAccepted: {
                for (let i = 0; i < sections.count; ++i) {
                    const item = sections.itemAt(i);
                    if (item.visible) {
                        nav.navigate(item.taskId);
                        return;
                    }
                }
                if (file.visible)
                    nav.navigate("");
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: nav.theme.spacingMedium
            SK.Label {
                Layout.fillWidth: true
                Layout.leftMargin: 9
                text: qsTr("Plans")
                font: nav.theme.labelMedium
                color: nav.theme.surfaceVariantForeground
            }
            SK.Button {
                id: openButton
                objectName: "openFile"
                icon.name: "material:folder_open"
                icon.color: nav.theme.surfaceVariantForeground
                Accessible.name: qsTr("Open file…")
                display: SK.Button.IconOnly
                SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
                contentItem: Material3ButtonContent {
                    control: openButton
                }
                onClicked: nav.openRequested()
            }
        }
        Flickable {
            id: outline
            Layout.fillHeight: true
            Layout.fillWidth: true
            clip: true
            contentWidth: width
            contentHeight: list.height
            boundsBehavior: Flickable.StopAtBounds
            SK.ScrollBar.vertical: SK.ScrollBar {}
            Column {
                id: list
                width: outline.width
                spacing: nav.theme.spacingUnit
                Repeater {
                    model: nav.controller.openPlans.length > 1 ? nav.controller.openPlans : []
                    delegate: OutlineItem {
                        required property int index
                        required property var modelData
                        objectName: "openPlan_" + index
                        width: list.width
                        text: modelData.heading || modelData.title
                        supportingText: modelData.folder ? modelData.folder + " / " + modelData.title : modelData.title
                        Accessible.description: modelData.path
                        highlighted: nav.controller.activePlan === index
                        visible: !input.query || (text + " " + supportingText).toLocaleLowerCase().includes(input.query)
                        onClicked: nav.planRequested(index)
                    }
                }
                OutlineItem {
                    id: file
                    objectName: "navigateTop"
                    width: list.width
                    text: nav.fileName
                    Accessible.description: nav.fileName
                    highlighted: nav.activeTask === ""
                    visible: nav.controller.openPlans.length <= 1 && (text.toLocaleLowerCase().includes(input.query) || branches.height > 0)
                    onClicked: nav.navigate("")
                }
                RowLayout {
                    width: list.width
                    visible: !!nav.controller.path && !input.query
                    SK.Label {
                        Layout.fillWidth: true
                        Layout.leftMargin: 9
                        text: qsTr("Agent sessions")
                        font: nav.theme.labelMedium
                        color: nav.theme.surfaceVariantForeground
                    }
                    SK.Button {
                        id: addAgent
                        objectName: "addAgentSession"
                        icon.name: "material:add"
                        Accessible.name: qsTr("New agent session")
                        display: SK.Button.IconOnly
                        SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
                        contentItem: Material3ButtonContent {
                            control: addAgent
                        }
                        onClicked: {
                            nav.controller.addAgentSession();
                            nav.agentSessionRequested();
                        }
                    }
                }
                Repeater {
                    model: nav.controller.agentSessions
                    delegate: OutlineItem {
                        required property int index
                        required property string modelData
                        objectName: "agentSession_" + index
                        width: list.width
                        visible: !!nav.controller.path && !input.query
                        icon.name: "material:chat"
                        text: modelData
                        highlighted: nav.controller.activeAgentSession === index
                        onClicked: {
                            nav.controller.selectAgentSession(index);
                            nav.agentSessionRequested();
                        }
                    }
                }
                Column {
                    id: branches
                    topPadding: 4
                    spacing: 2
                    x: nav.theme.spacingSmall
                    width: list.width - x
                    Repeater {
                        id: sections
                        model: nav.controller.model
                        delegate: OutlineItem {
                            id: branch
                            required property int index
                            required property string title
                            required property string taskId
                            objectName: "navigate_" + taskId
                            width: branches.width
                            text: title
                            sectionNumber: String(index + 1).padStart(2, "0")
                            highlighted: nav.activeTask === taskId
                            visible: title.toLocaleLowerCase().includes(input.query)
                            onClicked: nav.navigate(taskId)
                        }
                    }
                }
                Text {
                    visible: !!input.query && !nav.controller.openPlans.some(plan => [plan.heading, plan.title, plan.folder].join(" ").toLocaleLowerCase().includes(input.query)) && !nav.controller.model.source.toLocaleLowerCase().includes(input.query)
                    text: qsTr("No matching sections")
                    color: nav.theme.surfaceVariantForeground
                    font: nav.theme.bodyMedium
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 3
            Layout.topMargin: 8
            Text {
                Layout.fillWidth: true
                text: qsTr("Local workspace")
                color: nav.theme.surfaceVariantForeground
                font: nav.theme.labelMedium
            }
            SK.Button {
                id: settingsButton
                objectName: "openSettings"
                icon.name: "material:settings"
                display: SK.Button.IconOnly
                SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
                contentItem: Material3ButtonContent {
                    control: settingsButton
                }
                Accessible.name: qsTr("Settings")
                onClicked: nav.settingsRequested(settingsButton)
            }
        }
    }
}
