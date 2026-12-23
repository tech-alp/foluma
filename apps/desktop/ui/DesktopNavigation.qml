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
        property int iconSize: 18
        height: 30
        leftPadding: 8
        rightPadding: 8
        topPadding: 0
        bottomPadding: 0
        Accessible.selected: highlighted
        background: Rectangle {
            radius: 8
            color: row.highlighted ? nav.theme.secondaryContainer : row.hovered ? nav.theme.hover : nav.theme.transparent
            border.width: row.visualFocus ? 1 : 0
            border.color: nav.theme.primary
        }
        contentItem: RowLayout {
            spacing: 8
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
        anchors.topMargin: 4
        anchors.bottomMargin: 8
        spacing: 0
        SK.TextField {
            id: input
            objectName: "navigationSearch"
            Layout.fillWidth: true
            Layout.preferredHeight: 30
            SK.StyleVariation.variations: ["textFieldFilledExtraSmall"]
            Accessible.name: placeholderText
            color: nav.theme.surfaceForeground
            placeholderTextColor: nav.theme.bodyForeground
            leftPadding: 34
            topPadding: 0
            bottomPadding: 0
            verticalAlignment: TextInput.AlignVCenter
            background: Rectangle {
                radius: 8
                color: input.activeFocus ? nav.theme.surface : input.hovered ? nav.theme.hover : nav.theme.transparent
                border.width: input.activeFocus ? 1 : 0
                border.color: nav.theme.primary
            }
            DesktopGlyph {
                x: 8
                anchors.verticalCenter: parent.verticalCenter
                symbol: "magnifying-glass"
                size: 18
                color: nav.theme.bodyForeground
            }
            font: nav.theme.uiFont
            rightPadding: 8 + (shortcutHint.visible ? shortcutHint.implicitWidth + nav.theme.spacingSmall : 0)
            Text {
                id: shortcutHint
                objectName: "navigationSearchShortcut"
                anchors.right: parent.right
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                text: Qt.platform.os === "osx" ? "⌘K" : "Ctrl+K"
                font: nav.theme.uiFont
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
            Layout.preferredHeight: 28
            Layout.topMargin: 14
            Layout.bottomMargin: 4
            SK.Label {
                Layout.fillWidth: true
                Layout.leftMargin: 8
                text: qsTr("Plans")
                font: nav.theme.face(13, 500)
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
                spacing: 1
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
            Layout.preferredHeight: 30
            Layout.topMargin: 8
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
        spacing: 1
        visible: !input.query || nav.matches([modelData.heading, modelData.title, modelData.folder].join(" ")) || (active && !!nav.firstTask())
        SK.ItemDelegate {
            id: plan
            objectName: "openPlan_" + branch.index
            readonly property color ink: highlighted ? nav.theme.secondaryContainerForeground : nav.theme.bodyForeground
            readonly property string progress: branch.activity.tasks ? qsTr("%1 of %2 done").arg(branch.activity.done).arg(branch.activity.tasks) : ""
            width: parent.width
            height: 30
            leftPadding: 3
            rightPadding: 8
            topPadding: 0
            bottomPadding: 0
            text: branch.modelData.heading || branch.modelData.title
            highlighted: branch.active && (!nav.activeTask || !branch.expanded)
            Accessible.name: [text, progress, branch.file, branch.activity.pending ? qsTr("%1 waiting for you").arg(branch.activity.pending) : ""].filter(part => part).join(", ")
            Accessible.description: branch.modelData.path
            Accessible.selected: highlighted
            background: Rectangle {
                radius: 8
                color: plan.highlighted ? nav.theme.secondaryContainer : plan.hovered ? nav.theme.hover : nav.theme.transparent
                border.width: plan.visualFocus ? 1 : 0
                border.color: nav.theme.primary
            }
            contentItem: RowLayout {
                spacing: 3
                // Folds the tasks away; the arrow takes the place of the file icon under the pointer.
                DesktopTool {
                    objectName: "foldPlan_" + branch.index
                    theme: nav.theme
                    readonly property bool arrow: enabled && (plan.hovered || hovered || visualFocus)
                    enabled: !!branch.activity.tasks
                    opacity: 1
                    radius: 6
                    symbol: !arrow ? "file-text" : branch.expanded ? "caret-down" : "caret-right"
                    iconSize: arrow ? 14 : 18
                    ink: plan.ink
                    hint: branch.expanded ? qsTr("Hide tasks") : qsTr("Show tasks")
                    onClicked: {
                        if (branch.active)
                            nav.folded = !nav.folded;
                        else
                            branch.open();
                    }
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
                    Layout.maximumWidth: 90
                    visible: nav.controller.openPlans.some((other, at) => at !== branch.index && (other.heading || other.title) === plan.text)
                    text: branch.file
                    textFormat: Text.PlainText
                    elide: Text.ElideLeft
                    font: nav.theme.smallFont
                    color: nav.theme.surfaceVariantForeground
                }
                Rectangle {
                    objectName: "waiting_" + branch.index
                    Layout.rightMargin: 4
                    visible: branch.activity.pending > 0
                    implicitWidth: 7
                    implicitHeight: 7
                    radius: 3.5
                    color: nav.theme.primary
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
                leftPadding: 26
                iconSize: 16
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
