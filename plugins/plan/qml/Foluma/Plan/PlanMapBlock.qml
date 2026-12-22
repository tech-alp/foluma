pragma ComponentBehavior: Bound
import QtQuick

PlanViewBlock {
    id: block
    type: "plan-map"
    title: qsTr("Plan Map")
    view: Component {
        Item {
            readonly property real firstLineCenter: 12
            readonly property Item editor: null
            height: 560
            PlanMapView {
                objectName: "documentPlanMap"
                anchors.fill: parent
                sourceModel: block.host.sourceModel
                onSelectTask: taskId => block.host.selectTask(taskId)
                onLinkRequested: target => block.host.linkRequested(target)
            }
        }
    }
}
