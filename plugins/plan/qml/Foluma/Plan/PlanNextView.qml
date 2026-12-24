pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import Foluma.Editor
import Foluma.Text as Rich

// The plan map inside a document. It answers one question: what can start now?
Column {
    id: root
    required property PlanListModel sourceModel
    required property ViewTheme mapTheme
    property string selectedId
    signal selectTask(string id)
    signal linkRequested(url target)

    // Tasks point to each other by index: before, waits (before and not done) and after are direct;
    // unlocks counts all open tasks that come later.
    readonly property var tasks: {
        const graph = sourceModel.graph, at = {};
        const found = graph.nodes.map((node, index) => {
            at[node.id] = index;
            return {
                id: node.id,
                title: node.title,
                description: node.description,
                status: node.status,
                depth: node.depth,
                before: [],
                after: []
            };
        });
        for (const edge of graph.edges) {
            found[at[edge.to]].before.push(at[edge.from]);
            found[at[edge.from]].after.push(at[edge.to]);
        }
        found.forEach((task, index) => {
            task.waits = task.before.filter(other => found[other].status !== "done");
            task.ready = task.status === "todo" && !task.waits.length;
            task.unlocks = reach(found, index, "after").filter(other => found[other].status !== "done").length;
        });
        return found;
    }
    readonly property int current: tasks.findIndex(task => task.id === selectedId)
    readonly property var task: tasks[current] ?? null
    readonly property var chain: current < 0 ? [] : [current, ...reach(tasks, current, "before"), ...reach(tasks, current, "after")]
    readonly property int doneCount: tasks.filter(task => task.status === "done").length
    // The task that opens the most comes first.
    readonly property var ready: tasks.map((task, index) => index).filter(index => tasks[index].ready).sort((a, b) => tasks[b].unlocks - tasks[a].unlocks)

    // Every task that can be reached from one task along "before" or "after".
    function reach(all: var, from: int, way: string): var {
        const seen = new Set(all[from][way]);
        for (const next of seen)
            all[next][way].forEach(other => seen.add(other));
        return [...seen];
    }
    function pick(index: int): void {
        selectedId = tasks[index].id;
        map.focusTask(index);
    }
    function setStatus(status: string): void {
        const index = current;
        if (!sourceModel.setStatus(task.id, status, sourceModel.revision))
            return;
        // The button that was pressed goes away, so the focus returns to the card.
        map.focusTask(index);
        if (status === "done")
            selectedId = "";
    }

    Keys.onEscapePressed: event => {
        event.accepted = current >= 0;
        selectedId = "";
    }

    Item {
        width: parent.width
        height: 40
        Label {
            objectName: "planNextHeadline"
            anchors.left: parent.left
            anchors.right: progress.left
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            strong: true
            text: !root.tasks.length ? qsTr("This document has no tasks to show.") : root.doneCount === root.tasks.length ? qsTr("All tasks are done") : root.ready.length ? qsTr("%n task(s) can start now", "", root.ready.length) : qsTr("Finish what is in progress to open the next task")
        }
        Label {
            id: progress
            objectName: "planNextProgress"
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            visible: root.tasks.length > 0
            color: root.mapTheme.contentSecondary
            text: qsTr("%1 of %2 done").arg(root.doneCount).arg(root.tasks.length)
        }
    }
    PlanNextMap {
        id: map
        objectName: "planNextMap"
        width: parent.width
        visible: root.tasks.length > 0
        theme: root.mapTheme
        tasks: root.tasks
        current: root.current
        chain: root.chain
        onPicked: index => root.pick(index)
        onCleared: root.selectedId = ""
    }
    Column {
        width: parent.width
        topPadding: 16
        spacing: 8
        visible: !root.task && root.ready.length > 0
        Label {
            strong: true
            text: qsTr("Start with")
        }
        GridLayout {
            width: parent.width
            columns: width < 520 ? 1 : 3
            columnSpacing: 8
            rowSpacing: 8
            uniformCellWidths: true
            Repeater {
                model: Math.min(3, root.ready.length)
                Choice {
                    required property int index
                    readonly property var task: root.tasks[root.ready[index]] ?? null
                    objectName: "planNextStart_" + index
                    Layout.fillWidth: true
                    text: task?.title ?? ""
                    detail: task?.unlocks ? qsTr("Unlocks %n task(s)", "", task.unlocks) : qsTr("Nothing waits for it")
                    onClicked: root.pick(root.ready[index])
                }
            }
            // Keep the width of a third when there are fewer choices.
            Repeater {
                model: Math.max(0, 3 - root.ready.length)
                Item {
                    Layout.fillWidth: true
                }
            }
        }
    }
    Column {
        objectName: "planNextDetails"
        width: parent.width
        topPadding: 16
        spacing: 8
        visible: !!root.task
        RowLayout {
            width: parent.width
            spacing: 8
            Text {
                Layout.fillWidth: true
                text: root.task?.title ?? ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font.family: root.mapTheme.fontFamily
                font.pixelSize: 18
                font.weight: Font.DemiBold
                color: root.mapTheme.contentPrimary
            }
            ViewButton {
                objectName: "planNextGoTo"
                Layout.alignment: Qt.AlignTop
                theme: root.mapTheme
                role: ViewButton.Quiet
                text: qsTr("Go to text")
                onClicked: root.selectTask(root.task.id)
            }
            ViewButton {
                objectName: "planNextReopen"
                Layout.alignment: Qt.AlignTop
                visible: root.task?.status === "done"
                enabled: root.sourceModel.editable
                theme: root.mapTheme
                role: ViewButton.Normal
                text: qsTr("Reopen")
                onClicked: root.setStatus("todo")
            }
            ViewButton {
                objectName: "planNextAction"
                Layout.alignment: Qt.AlignTop
                visible: !!root.task && (root.task.ready || root.task.status === "doing")
                enabled: root.sourceModel.editable
                theme: root.mapTheme
                role: ViewButton.Primary
                text: root.task?.status === "doing" ? qsTr("Mark done") : qsTr("Start")
                onClicked: root.setStatus(root.task.status === "doing" ? "done" : "doing")
            }
        }
        Item {
            // Only the start of a long text; the button leads to the rest.
            width: parent.width
            height: Math.min(description.implicitHeight, 88)
            visible: !!root.task?.description
            clip: description.implicitHeight > height
            Rich.MarkdownView {
                id: description
                width: parent.width
                font.family: root.mapTheme.fontFamily
                font.pixelSize: 14
                markdown: root.task?.description ?? ""
                color: root.mapTheme.contentBody
                linkColor: root.mapTheme.actionPrimary
                codeBackground: root.mapTheme.surfaceRaised
                onLinkRequested: target => root.linkRequested(target)
            }
        }
        Tasks {
            title: qsTr("Waits for")
            indices: root.task?.waits ?? []
        }
        Tasks {
            title: qsTr("Then")
            indices: (root.task?.after ?? []).filter(index => root.tasks[index]?.status !== "done")
        }
    }

    component Label: Text {
        property bool strong: false
        textFormat: Text.PlainText
        elide: Text.ElideRight
        font.family: root.mapTheme.fontFamily
        font.pixelSize: strong ? 14 : 13
        font.weight: strong ? Font.DemiBold : Font.Normal
        color: root.mapTheme.contentPrimary
    }
    // A task to go to: a tile with a reason, or a chip without one.
    component Choice: Controls.AbstractButton {
        id: choice
        property string detail
        implicitWidth: caption.implicitWidth + 20
        implicitHeight: detail ? 56 : 28
        leftPadding: detail ? 12 : 10
        rightPadding: leftPadding
        Accessible.name: detail ? text + ", " + detail : text
        Keys.onReturnPressed: click()
        Keys.onEnterPressed: click()
        contentItem: Item {
            Column {
                width: parent.width
                anchors.verticalCenter: parent.verticalCenter
                Label {
                    id: caption
                    width: parent.width
                    strong: !!choice.detail
                    text: choice.text
                }
                Label {
                    width: parent.width
                    visible: !!choice.detail
                    font.pixelSize: 12
                    color: root.mapTheme.contentSecondary
                    text: choice.detail
                }
            }
        }
        background: Rectangle {
            radius: choice.detail ? root.mapTheme.radius : root.mapTheme.radiusSmall
            color: !choice.detail || choice.hovered ? root.mapTheme.surfaceRaised : "transparent"
            border.width: choice.visualFocus ? 2 : choice.detail ? 1 : 0
            border.color: choice.visualFocus ? root.mapTheme.actionPrimary : root.mapTheme.outlineSubtle
        }
    }
    component Tasks: Flow {
        id: list
        property string title
        property var indices
        width: parent?.width ?? 0
        spacing: 8
        visible: indices.length > 0
        Label {
            height: 28
            verticalAlignment: Text.AlignVCenter
            color: root.mapTheme.contentSecondary
            text: list.title
        }
        Repeater {
            model: list.indices
            Choice {
                required property int modelData
                objectName: "planNextLink_" + (root.tasks[modelData]?.id ?? "")
                width: Math.min(implicitWidth, list.width)
                text: root.tasks[modelData]?.title ?? ""
                onClicked: root.pick(modelData)
            }
        }
    }
}
