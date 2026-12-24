pragma ComponentBehavior: Bound
import QtQuick

PlanViewBlock {
    id: block
    property string selectedId
    type: "plan-map"
    title: qsTr("Plan Map")
    view: Component {
        Item {
            readonly property real firstLineCenter: 20
            readonly property Item editor: null
            height: map.height
            PlanNextView {
                id: map
                objectName: "documentPlanMap"
                width: parent.width
                sourceModel: block.host.sourceModel
                mapTheme: block.host.viewTheme
                onSelectTask: taskId => block.host.selectTask(taskId)
                onLinkRequested: target => block.host.linkRequested(target)
                Component.onCompleted: selectedId = block.selectedId
                onSelectedIdChanged: block.selectedId = selectedId
            }
        }
    }
}
