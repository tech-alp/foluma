pragma ComponentBehavior: Bound
import QtQuick
import Foluma.Editor

// The document editor with task moves and the listed plugin views plugged in.
DocumentView {
    id: view
    required property PlanListModel sourceModel

    signal selectTask(string taskId)

    session: sourceModel.document
    moveTask: (taskId, nearId, down) => {
        // A task moves with its whole section, so its neighbour is the task around the drop point.
        const target = nearId || (down ? sourceModel.idAt(sourceModel.rowCount() - 1) : sourceModel.firstId());
        return target !== taskId && sourceModel.moveTask(taskId, target, sourceModel.revision);
    }
}
