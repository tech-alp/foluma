pragma ComponentBehavior: Bound
import QtQuick
import Foluma.Editor

// The document editor with task numbers, task moves and the listed plan views plugged in.
DocumentView {
    id: view
    required property PlanListModel sourceModel
    // Views of the plan the host puts in this document.
    property list<PlanViewBlock> views

    signal selectTask(string taskId)
    signal linkRequested(url target)

    session: sourceModel.document
    taskNumber: taskId => sourceModel.indexOfTask(taskId) + 1
    moveTask: (taskId, nearId, down) => {
        // A task moves with its whole section, so its neighbour is the task around the drop point.
        const target = nearId || (down ? sourceModel.idAt(sourceModel.rowCount() - 1) : sourceModel.firstId());
        return target !== taskId && sourceModel.moveTask(taskId, target, sourceModel.revision);
    }
    embeddedViews: {
        const found = {};
        for (const block of views)
            found[block.type] = block.view;
        return found;
    }
}
