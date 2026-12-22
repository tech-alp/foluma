pragma ComponentBehavior: Bound
import QtQuick
import Foluma.Editor

// The document editor with the plan's views, task numbers and task moves plugged in.
DocumentView {
    id: view
    required property PlanListModel sourceModel
    property bool kanbanColumnBorder: false
    property bool kanbanProgress: false
    property real kanbanActionSpacing: 4
    property color kanbanColumnSurface: codeBackground

    signal selectTask(string taskId)
    signal linkRequested(url target)

    session: sourceModel.document
    taskNumber: taskId => sourceModel.indexOfTask(taskId) + 1
    moveTask: (taskId, nearId, down) => {
        // A task moves with its whole section, so its neighbour is the task around the drop point.
        const target = nearId || (down ? sourceModel.idAt(sourceModel.rowCount() - 1) : sourceModel.firstId());
        return target !== taskId && sourceModel.moveTask(taskId, target, sourceModel.revision);
    }
    embeddedViews: ({
            "kanban": kanbanView,
            "plan-map": mapView
        })

    Component {
        id: kanbanView
        Item {
            readonly property real firstLineCenter: 12
            readonly property Item editor: null
            height: kanban.implicitHeight
            KanbanView {
                id: kanban
                fitContents: true
                showColumnBorder: view.kanbanColumnBorder
                showProgress: view.kanbanProgress
                onColumnBorderChangedByUser: value => view.kanbanColumnBorder = value
                onProgressChangedByUser: value => view.kanbanProgress = value
                headingFont: view.subheadingFont
                actionSpacing: view.kanbanActionSpacing
                columnSurface: view.kanbanColumnSurface
                outline: view.ruleColor
                objectName: "documentKanban"
                anchors.fill: parent
                sourceModel: view.sourceModel
                palette.window: view.codeBackground
                palette.windowText: view.foreground
                palette.base: view.codeBackground
                palette.text: view.foreground
                palette.button: view.codeBackground
                palette.buttonText: view.foreground
                palette.placeholderText: view.muted
                palette.highlight: view.selectionColor
                palette.highlightedText: view.selectedTextColor
                foreground: view.foreground
                accent: view.accent
                onSelectTask: taskId => view.selectTask(taskId)
            }
        }
    }
    Component {
        id: mapView
        Item {
            readonly property real firstLineCenter: 12
            readonly property Item editor: null
            height: 560
            PlanMapView {
                objectName: "documentPlanMap"
                anchors.fill: parent
                sourceModel: view.sourceModel
                onSelectTask: taskId => view.selectTask(taskId)
                onLinkRequested: target => view.linkRequested(target)
            }
        }
    }
}
