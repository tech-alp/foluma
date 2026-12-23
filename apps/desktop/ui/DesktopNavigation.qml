pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import "searchtext.js" as SearchText
import "icons.js" as Icons

Rectangle {
    id: nav
    required property ViewerController controller
    required property string activeTask
    required property DesktopTheme theme
    signal navigate(string taskId)
    signal planRequested(int index)
    signal openRequested
    property bool settingsOpen: false
    signal settingsRequested(Item button)
    color: "transparent"

    // Task rows of the active plan can be folded away; a search always shows its matches.
    property bool folded: false
    // Read once here; every plan row takes its own entry.
    readonly property var activity: controller.planActivity

    component OutlineItem: SK.ItemDelegate {
        id: row
        property string symbol
        property color symbolColor: highlighted ? nav.theme.secondaryContainerForeground : nav.theme.surfaceVariantForeground
        height: 36
        leftPadding: 12
        rightPadding: 12
        Accessible.selected: highlighted
        background: Rectangle {
            radius: nav.theme.radiusMedium
            color: row.highlighted ? nav.theme.secondaryContainer : row.hovered ? nav.theme.hover : nav.theme.transparent
            border.width: row.visualFocus ? 1 : 0
            border.color: nav.theme.primary
        }
        contentItem: RowLayout {
            spacing: 10
            DesktopGlyph {
                symbol: row.symbol
                size: 18
                color: row.symbolColor
            }
            Text {
                Layout.fillWidth: true
                text: row.text
                textFormat: Text.PlainText
                elide: Text.ElideRight
                // The weight marks the selection too; in the light theme its container is close to the sidebar.
                font: row.highlighted ? nav.theme.uiStrongFont : nav.theme.uiFont
                color: row.highlighted ? nav.theme.secondaryContainerForeground : nav.theme.surfaceForeground
            }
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
            nav.folded = false;
            outline.contentY = 0;
        }
    }
    function matches(text: string): bool {
        return SearchText.key(text).includes(input.query);
    }
    function firstTask(): string {
        const model = controller.model;
        // A new title changes the revision only, so a binding on this result must follow it.
        const revision = model.revision;
        for (let i = 0; i < model.taskCount; ++i) {
            const id = model.idAt(i);
            if (matches(model.task(id).title))
                return id;
        }
        return "";
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        spacing: nav.theme.spacingSmall
        SK.TextField {
            id: input
            objectName: "navigationSearch"
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            SK.StyleVariation.variations: ["searchField"]
            TextFieldSupport.leadingIcon: Icons.source("magnifying-glass")
            font: nav.theme.uiFont
            rightPadding: nav.theme.spacingMedium + (shortcutHint.visible ? shortcutHint.implicitWidth + nav.theme.spacingSmall : 0)
            Text {
                id: shortcutHint
                objectName: "navigationSearchShortcut"
                anchors.right: parent.right
                anchors.rightMargin: nav.theme.spacingMedium
                anchors.verticalCenter: parent.verticalCenter
                text: Qt.platform.os === "osx" ? "⌘K" : "Ctrl+K"
                font: nav.theme.smallFont
                color: nav.theme.surfaceVariantForeground
                visible: input.length === 0 && input.preeditText.length === 0
                Accessible.ignored: true
            }
            placeholderText: qsTr("Search")
            readonly property string query: SearchText.key(text.trim())
            onTextChanged: outline.contentY = 0
            onAccepted: {
                if (!query)
                    return;
                const task = nav.firstTask();
                if (task) {
                    nav.navigate(task);
                    return;
                }
                for (let i = 0; i < plans.count; ++i) {
                    const plan = plans.itemAt(i) as PlanBranch;
                    if (plan.visible) {
                        plan.open();
                        return;
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: nav.theme.spacingSmall
            SK.Label {
                Layout.fillWidth: true
                Layout.leftMargin: 8
                text: qsTr("Plans")
                font: nav.theme.smallFont
                color: nav.theme.surfaceVariantForeground
            }
            SK.Button {
                id: openButton
                objectName: "openFile"
                icon.name: Icons.source("folder-open")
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
                spacing: 2
                Repeater {
                    id: plans
                    model: nav.controller.path ? nav.controller.openPlans : []
                    delegate: PlanBranch {}
                }
                Text {
                    width: list.width
                    leftPadding: 8
                    visible: !!input.query && list.implicitHeight <= implicitHeight
                    text: qsTr("No matches")
                    color: nav.theme.surfaceVariantForeground
                    font: nav.theme.uiFont
                }
            }
        }
        OutlineItem {
            objectName: "openSettings"
            Layout.fillWidth: true
            Layout.preferredHeight: 40
            symbol: "gear-six"
            text: qsTr("Settings")
            highlighted: nav.settingsOpen
            onClicked: nav.settingsRequested(this)
        }
    }
    // A plan with, while it is the open one, its tasks below it.
    component PlanBranch: Column {
        id: branch
        required property int index
        required property var modelData
        readonly property bool active: nav.controller.activePlan === index
        readonly property var activity: nav.activity[index] ?? ({})
        readonly property bool expanded: active && activity.tasks > 0 && (!nav.folded || !!input.query)
        // The folder tells two files with the same name apart.
        readonly property string file: nav.controller.openPlans.some((other, at) => at !== index && other.title === modelData.title) ? modelData.folder + "/" + modelData.title : modelData.title
        function open(): void {
            if (active)
                nav.navigate("");
            else
                nav.planRequested(index);
        }
        width: list.width
        spacing: 2
        visible: !input.query || nav.matches([modelData.heading, modelData.title, modelData.folder].join(" ")) || (active && !!nav.firstTask())
        SK.ItemDelegate {
            id: plan
            objectName: "openPlan_" + branch.index
            readonly property bool quiet: !branch.active && !branch.activity.pending
            readonly property color ink: highlighted ? nav.theme.secondaryContainerForeground : quiet ? nav.theme.surfaceVariantForeground : nav.theme.surfaceForeground
            width: parent.width
            height: 52
            leftPadding: 4
            rightPadding: 12
            text: branch.modelData.heading || branch.modelData.title
            highlighted: branch.active && (!nav.activeTask || !branch.expanded)
            Accessible.name: text + ", " + details.text + (branch.activity.pending ? ", " + qsTr("%1 waiting for you").arg(branch.activity.pending) : "")
            Accessible.description: branch.modelData.path
            Accessible.selected: highlighted
            background: Rectangle {
                radius: nav.theme.radiusMedium
                color: plan.highlighted ? nav.theme.secondaryContainer : plan.hovered ? nav.theme.hover : nav.theme.transparent
                border.width: plan.visualFocus ? 1 : 0
                border.color: nav.theme.primary
            }
            contentItem: RowLayout {
                spacing: 4
                DesktopTool {
                    id: fold
                    objectName: "foldPlan_" + branch.index
                    Layout.preferredWidth: 28
                    Layout.preferredHeight: 28
                    // A plan without tasks keeps the space, so all names start on one line.
                    opacity: branch.activity.tasks ? 1 : 0
                    enabled: opacity > 0
                    hint: branch.expanded ? qsTr("Hide tasks") : qsTr("Show tasks")
                    contentItem: Item {
                        DesktopGlyph {
                            anchors.centerIn: parent
                            symbol: branch.expanded ? "caret-down" : "caret-right"
                            size: 14
                            color: plan.ink
                        }
                    }
                    onClicked: {
                        if (branch.active)
                            nav.folded = !nav.folded;
                        else
                            branch.open();
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0
                    Text {
                        Layout.fillWidth: true
                        text: plan.text
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        font: plan.quiet ? nav.theme.uiFont : nav.theme.uiStrongFont
                        color: plan.ink
                    }
                    Text {
                        id: details
                        Layout.fillWidth: true
                        text: branch.activity.tasks ? qsTr("%1 of %2 done, %3").arg(branch.activity.done).arg(branch.activity.tasks).arg(branch.file) : branch.file
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        font: nav.theme.smallFont
                        color: plan.highlighted ? nav.theme.secondaryContainerForeground : nav.theme.surfaceVariantForeground
                    }
                }
                Material3Badge {
                    objectName: "waiting_" + branch.index
                    count: branch.activity.pending ?? 0
                    SK.StyleVariation.variations: ["badgePrimary"]
                }
            }
            onClicked: branch.open()
        }
        Repeater {
            model: branch.expanded ? nav.controller.model : null
            delegate: OutlineItem {
                required property string title
                required property string taskId
                required property string status
                objectName: "navigate_" + taskId
                width: branch.width
                leftPadding: 36
                text: title
                symbol: ({
                        doing: "circle-half-fill",
                        done: "check-circle-fill"
                    })[status] ?? "circle"
                symbolColor: highlighted ? nav.theme.secondaryContainerForeground : status === "todo" ? nav.theme.surfaceVariantForeground : nav.theme.primary
                Accessible.name: title + ", " + (({
                            doing: qsTr("In progress"),
                            done: qsTr("Done")
                        })[status] ?? qsTr("To do"))
                highlighted: nav.activeTask === taskId
                visible: nav.matches(title)
                onClicked: nav.navigate(taskId)
            }
        }
    }
}
