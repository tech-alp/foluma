import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import Foluma.Editor as Editor
import Foluma.Plan as Plan

// The subtask count and the status of a plan task, at the end of its heading.
RowLayout {
    id: root
    required property Plan.PlanListModel model
    required property Material3Theme theme
    property Editor.DocumentBlock block
    readonly property var task: block && model.editable ? (model.revision, model.task(block.taskId)) : ({})
    readonly property bool done: task.status === "done"
    readonly property var look: ({
            todo: ["radio_button_unchecked", qsTr("To do"), theme.surfaceContainerHighest, theme.surfaceVariantForeground],
            doing: ["clock_loader_40", qsTr("In progress"), theme.secondaryContainer, theme.secondaryContainerForeground],
            done: ["check_circle", qsTr("Done"), theme.primaryContainer, theme.primaryContainerForeground]
        })[task.status] ?? null
    // A flow step has no status.
    visible: !!look
    width: look ? implicitWidth : 0
    spacing: 12
    Text {
        objectName: "taskSubtasks_" + (root.block?.taskId ?? "")
        visible: !!root.task.subtasks?.length
        text: visible ? qsTr("%1 of %2").arg(root.task.completedSubtasks).arg(root.task.subtasks.length) : ""
        font: root.theme.labelMedium
        color: root.theme.surfaceVariantForeground
    }
    SK.Button {
        id: status
        objectName: "taskStatus_" + (root.block?.taskId ?? "")
        // Keep the caret in the document.
        focusPolicy: Qt.NoFocus
        implicitHeight: 28
        leftPadding: 8
        rightPadding: 12
        topPadding: 0
        bottomPadding: 0
        text: root.look?.[1] ?? ""
        Accessible.name: qsTr("Status: %1").arg(text)
        onClicked: root.model.setStatus(root.block.taskId, ({
                todo: "doing",
                doing: "done"
            })[root.task.status] ?? "todo", root.model.revision)
        background: Rectangle {
            radius: height / 2
            color: root.look?.[2] ?? "transparent"
            border.width: status.hovered ? 1 : 0
            border.color: root.theme.outline
        }
        contentItem: RowLayout {
            spacing: 6
            DesktopGlyph {
                symbol: root.look?.[0] ?? ""
                size: 18
                color: root.look?.[3] ?? "transparent"
            }
            Text {
                text: status.text
                font: root.theme.labelLarge
                color: root.look?.[3] ?? "transparent"
            }
        }
    }
}
