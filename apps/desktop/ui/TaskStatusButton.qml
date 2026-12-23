import QtQuick
import Foluma.Editor as Editor
import Foluma.Plan as Plan

// The status of a plan task, in front of its heading; a click sets the next one.
DesktopTool {
    id: root
    required property Plan.PlanListModel model
    property Editor.DocumentBlock block
    readonly property var task: block && model.editable ? (model.revision, model.task(block.taskId)) : ({})
    readonly property var look: ({
            todo: ["circle", qsTr("To do")],
            doing: ["circle-half-fill", qsTr("In progress")],
            done: ["check-circle-fill", qsTr("Done")]
        })[task.status] ?? null
    objectName: "taskStatus_" + (block?.taskId ?? "")
    // A flow step has no status.
    visible: !!look
    // Keep the caret in the document.
    focusPolicy: Qt.NoFocus
    symbol: look?.[0] ?? ""
    iconSize: 20
    ink: task.status === "todo" ? theme.surfaceVariantForeground : theme.primary
    hint: look?.[1] ?? ""
    Accessible.name: qsTr("Status: %1").arg(hint)
    onClicked: model.setStatus(block.taskId, ({
            todo: "doing",
            doing: "done"
        })[task.status] ?? "todo", model.revision)
}
