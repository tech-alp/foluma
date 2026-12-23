import QtQuick
import Foluma.Editor as Editor
import Foluma.Plan as Plan

// The subtask count of a plan task, at the end of its heading.
Text {
    id: root
    required property Plan.PlanListModel model
    required property DesktopTheme theme
    property Editor.DocumentBlock block
    readonly property var task: block && model.editable ? (model.revision, model.task(block.taskId)) : ({})
    objectName: "taskSubtasks_" + (block?.taskId ?? "")
    visible: !!task.subtasks?.length
    width: visible ? implicitWidth : 0
    text: visible ? qsTr("%1 of %2").arg(task.completedSubtasks).arg(task.subtasks.length) : ""
    font: theme.smallFont
    color: theme.surfaceVariantForeground
}
