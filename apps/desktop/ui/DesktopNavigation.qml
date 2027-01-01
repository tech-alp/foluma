pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import "searchtext.js" as SearchText

Rectangle {
    id: nav
    required property ViewerController controller
    required property string activeTask
    required property DesktopTheme theme
    property var storyboardScenes: []
    property var storyboardAssets: []
    property string storyboardSelection: ""
    signal storyboardSceneRequested(string id)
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
    readonly property int rowHeight: theme.spacingExtraLarge

    component OutlineItem: SK.ItemDelegate {
        id: row
        property string symbol
        property color symbolColor: highlighted ? nav.theme.secondaryContainerForeground : nav.theme.surfaceVariantForeground
        property int iconSize: 18
        height: nav.rowHeight
        leftPadding: nav.theme.spacingSmall
        rightPadding: nav.theme.spacingSmall
        topPadding: 0
        bottomPadding: 0
        Accessible.selected: highlighted
        background: Rectangle {
            radius: nav.theme.radiusSmall
            color: row.highlighted ? nav.theme.secondaryContainer : row.hovered ? nav.theme.hover : nav.theme.transparent
            border.width: row.visualFocus ? 1 : 0
            border.color: nav.theme.primary
        }
        contentItem: RowLayout {
            spacing: nav.theme.spacingSmall
            DesktopGlyph {
                symbol: row.symbol
                size: row.iconSize
                color: row.symbolColor
            }
            Text {
                Layout.fillWidth: true
                text: row.text
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font: row.highlighted ? nav.theme.uiStrongFont : nav.theme.uiFont
                color: row.highlighted ? nav.theme.secondaryContainerForeground : nav.theme.bodyForeground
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
        anchors.topMargin: nav.theme.spacingUnit
        anchors.bottomMargin: nav.theme.spacingSmall
        spacing: 0
        SK.TextField {
            id: input
            objectName: "navigationSearch"
            Layout.fillWidth: true
            Layout.preferredHeight: nav.rowHeight
            SK.StyleVariation.variations: ["textFieldFilledExtraSmall"]
            Accessible.name: placeholderText
            color: nav.theme.surfaceForeground
            placeholderTextColor: nav.theme.bodyForeground
            leftPadding: searchIcon.x + searchIcon.size + nav.theme.spacingSmall
            topPadding: 0
            bottomPadding: 0
            verticalAlignment: TextInput.AlignVCenter
            background: Rectangle {
                radius: nav.theme.radiusSmall
                color: input.activeFocus ? nav.theme.surface : input.hovered ? nav.theme.surfaceContainerHighest : nav.theme.surfaceContainerHigh
                border.width: input.activeFocus ? 1 : 0
                border.color: nav.theme.primary
            }
            DesktopGlyph {
                id: searchIcon
                x: nav.theme.spacingSmall
                anchors.verticalCenter: parent.verticalCenter
                symbol: "magnifying-glass"
                size: 18
                color: nav.theme.bodyForeground
            }
            font: nav.theme.uiFont
            rightPadding: nav.theme.spacingSmall + (shortcutHint.visible ? shortcutHint.width + nav.theme.spacingSmall : 0)
            Rectangle {
                id: shortcutHint
                objectName: "navigationSearchShortcut"
                anchors.right: parent.right
                anchors.rightMargin: nav.theme.spacingSmall
                anchors.verticalCenter: parent.verticalCenter
                width: shortcutText.implicitWidth + 2 * nav.theme.spacingUnit
                height: shortcutText.implicitHeight + nav.theme.spacingUnit
                radius: nav.theme.radiusExtraSmall
                color: nav.theme.surfaceContainerHighest
                visible: input.length === 0 && input.preeditText.length === 0
                Accessible.ignored: true
                Text {
                    id: shortcutText
                    anchors.centerIn: parent
                    text: Qt.platform.os === "osx" ? "⌘K" : "Ctrl+K"
                    font: nav.theme.smallFont
                    color: nav.theme.surfaceVariantForeground
                    Accessible.ignored: true
                }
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
            Layout.preferredHeight: nav.rowHeight
            Layout.topMargin: nav.theme.spacingMedium
            Layout.bottomMargin: nav.theme.spacingUnit
            SK.Label {
                Layout.fillWidth: true
                Layout.leftMargin: nav.theme.spacingSmall
                text: qsTr("Plans")
                font: nav.theme.uiStrongFont
                Accessible.role: Accessible.Heading
                color: nav.theme.surfaceVariantForeground
            }
            DesktopTool {
                objectName: "openFile"
                theme: nav.theme
                symbol: "folder-open"
                hint: qsTr("Open file…")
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
                    id: plans
                    model: nav.controller.path || nav.controller.model.dirty ? nav.controller.openPlans : []
                    delegate: PlanBranch {}
                }
                Text {
                    width: list.width
                    leftPadding: nav.theme.spacingSmall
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
            Layout.preferredHeight: nav.rowHeight
            Layout.topMargin: nav.theme.spacingSmall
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
        readonly property string progress: activity.tasks > 0 ? qsTr("%1 of %2 done").arg(activity.done).arg(activity.tasks) : ""
        // The folder tells two files with the same name apart.
        readonly property string file: nav.controller.openPlans.some((other, at) => at !== index && other.title === modelData.title) ? modelData.folder + "/" + modelData.title : modelData.title
        function open(): void {
            if (active)
                nav.navigate("");
            else
                nav.planRequested(index);
        }
        width: list.width
        spacing: nav.theme.spacingUnit / 2
        visible: !input.query || nav.matches([modelData.heading, modelData.title, modelData.folder].join(" ")) || (active && !!nav.firstTask())
        SK.ItemDelegate {
            id: plan
            objectName: "openPlan_" + branch.index
            readonly property color ink: highlighted ? nav.theme.secondaryContainerForeground : nav.theme.bodyForeground
            width: branch.width
            height: nav.rowHeight
            leftPadding: nav.theme.spacingSmall
            rightPadding: nav.theme.spacingSmall
            topPadding: 0
            bottomPadding: 0
            text: branch.modelData.heading || branch.modelData.title
            highlighted: branch.active && (!nav.activeTask || !branch.expanded)
            Accessible.name: [text, branch.progress, branch.file, branch.activity.pending ? qsTr("%1 waiting for you").arg(branch.activity.pending) : ""].filter(part => part).join(", ")
            Accessible.description: branch.modelData.path
            Accessible.selected: highlighted
            background: Rectangle {
                radius: nav.theme.radiusSmall
                color: plan.highlighted ? nav.theme.secondaryContainer : plan.hovered ? nav.theme.hover : nav.theme.transparent
                border.width: plan.visualFocus ? 1 : 0
                border.color: nav.theme.primary
            }
            contentItem: RowLayout {
                spacing: nav.theme.spacingSmall
                DesktopGlyph {
                    symbol: branch.activity.tasks > 0 ? "list-checks" : "file-text"
                    size: 18
                    color: plan.ink
                }
                Text {
                    Layout.fillWidth: true
                    text: plan.text
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font: branch.active ? nav.theme.uiStrongFont : nav.theme.uiFont
                    color: plan.ink
                }
                // Tells plans with one title apart.
                Text {
                    Layout.maximumWidth: 80
                    visible: nav.controller.openPlans.some((other, at) => at !== branch.index && (other.heading || other.title) === plan.text)
                    text: branch.file
                    textFormat: Text.PlainText
                    elide: Text.ElideLeft
                    font: nav.theme.smallFont
                    color: nav.theme.surfaceVariantForeground
                }
                Rectangle {
                    objectName: "waiting_" + branch.index
                    visible: branch.activity.pending > 0
                    implicitWidth: nav.theme.spacingSmall
                    implicitHeight: implicitWidth
                    radius: implicitWidth / 2
                    color: nav.theme.primary
                    Accessible.ignored: true
                }
                // A stable, separate fold control keeps the document icon visible.
                DesktopTool {
                    objectName: "foldPlan_" + branch.index
                    theme: nav.theme
                    enabled: branch.activity.tasks > 0
                    visible: enabled
                    size: 24
                    iconSize: 14
                    symbol: branch.expanded ? "caret-down" : "caret-right"
                    ink: plan.ink
                    hint: branch.expanded ? qsTr("Hide tasks") : qsTr("Show tasks")
                    onClicked: {
                        if (branch.active)
                            nav.folded = !nav.folded;
                        else
                            branch.open();
                    }
                }
            }
            onClicked: branch.open()
        }
        Column {
            width: branch.width
            visible: branch.active && nav.storyboardScenes.length > 0
            spacing: 2
            Text {
                x: 14
                text: qsTr("Scenes")
                color: nav.theme.surfaceVariantForeground
                font: nav.theme.uiFont
                topPadding: 10
                bottomPadding: 4
                Accessible.role: Accessible.Heading
            }
            Repeater {
                model: branch.active ? nav.storyboardScenes : []
                delegate: OutlineItem {
                    required property var modelData
                    x: 26
                    width: branch.width - x - 2
                    text: modelData.title
                    symbol: "film-strip"
                    symbolColor: highlighted ? nav.theme.accentTintForeground : nav.theme.surfaceVariantForeground
                    objectName: "storyNavScene-" + modelData.id
                    highlighted: nav.storyboardSelection === modelData.id
                    background: Rectangle {
                        radius: nav.theme.radiusSmall
                        color: parent.highlighted ? nav.theme.accentTint : parent.hovered ? nav.theme.hover : "transparent"
                        border.width: parent.visualFocus ? 1 : 0
                        border.color: nav.theme.primary
                    }
                    visible: nav.matches(text)
                    onClicked: nav.storyboardSceneRequested(modelData.id)
                }
            }
            Text {
                x: 14
                text: qsTr("Scene files")
                color: nav.theme.surfaceVariantForeground
                font: nav.theme.uiFont
                topPadding: 14
                bottomPadding: 4
                Accessible.role: Accessible.Heading
            }
            Repeater {
                model: branch.active ? nav.storyboardAssets : []
                delegate: OutlineItem {
                    required property var modelData
                    x: 26
                    width: branch.width - x - 2
                    text: modelData.title
                    symbol: "code"
                    iconSize: 16
                    visible: nav.matches(text)
                    Accessible.description: modelData.title
                    onClicked: nav.storyboardSceneRequested(modelData.id)
                }
            }
        }
        RowLayout {
            id: progressRow
            x: nav.theme.spacingLarge
            width: branch.width - x - nav.theme.spacingSmall
            height: 24
            spacing: nav.theme.spacingSmall
            visible: branch.expanded && !input.query
            // The containing plan row already announces this value.
            Accessible.ignored: true
            Text {
                objectName: "navigationProgressText_" + branch.index
                text: branch.progress
                font: nav.theme.smallFont
                color: nav.theme.surfaceVariantForeground
                elide: Text.ElideRight
                Layout.maximumWidth: Math.max(0, progressRow.width - nav.theme.spacingLarge)
                Accessible.ignored: true
            }
            Rectangle {
                Layout.fillWidth: true
                implicitHeight: nav.theme.spacingUnit
                radius: height / 2
                color: nav.theme.surfaceContainerHighest
                Accessible.ignored: true
                Rectangle {
                    objectName: "navigationProgressFill_" + branch.index
                    width: branch.activity.tasks > 0 ? parent.width * branch.activity.done / branch.activity.tasks : 0
                    height: parent.height
                    radius: parent.radius
                    color: nav.theme.primary
                    Accessible.ignored: true
                }
            }
        }
        Item {
            id: taskArea
            width: branch.width
            height: tasks.implicitHeight
            visible: branch.expanded && height > 0
            Rectangle {
                x: nav.theme.spacingMedium
                y: nav.theme.spacingUnit
                width: 1
                height: Math.max(0, taskArea.height - 2 * y)
                color: nav.theme.outlineVariant
                Accessible.ignored: true
            }
            Column {
                id: tasks
                x: nav.theme.spacingLarge
                width: taskArea.width - x
                spacing: nav.theme.spacingUnit / 2
                Repeater {
                    model: branch.expanded ? nav.controller.model : null
                    delegate: OutlineItem {
                        required property string title
                        required property string taskId
                        required property string status
                        objectName: "navigate_" + taskId
                        width: tasks.width
                        iconSize: 16
                        text: title
                        symbol: ({
                                doing: "circle-half-fill",
                                done: "check-circle-fill"
                            })[status] ?? "circle"
                        symbolColor: status === "done" ? nav.theme.primary : status === "doing" ? nav.theme.tertiary : highlighted ? nav.theme.secondaryContainerForeground : nav.theme.surfaceVariantForeground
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
    }
}
