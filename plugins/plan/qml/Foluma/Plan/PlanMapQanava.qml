pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic as Controls
import QuickQanava as Qan
import Foluma.Editor

PlanQanavaGraph {
    id: root
    property ViewTheme mapTheme: ViewTheme {}
    property string selectedId: ""
    property string connectionFrom: ""
    property string connectionError: ""
    signal selectTask(string id)
    signal statusRequested(string id, string status)
    signal navigate(int direction)
    signal moveStarted
    objectName: "qanavaGraph"
    connectorEnabled: false
    connectorCreateDefaultEdge: false
    onSourceModelChanged: {
        connectionFrom = "";
        connectionError = "";
    }
    function connectTo(id: string): void {
        if (!connectionFrom)
            return;
        if (sourceModel.setDependency(connectionFrom, id, true, sourceModel.revision)) {
            connectionFrom = "";
            connectionError = "";
        }
    }
    Connections {
        target: root.sourceModel
        function onErrorOccurred(message) {
            root.connectionError = message;
        }
    }
    Keys.onEscapePressed: {
        connectionFrom = "";
        connectionError = "";
    }
    Repeater {
        model: root.presentation.stages || []
        Rectangle {
            required property var modelData
            required property int index
            readonly property var members: (root.presentation.nodes || []).filter(n => n.stageId === modelData.id)
            visible: members.length > 0
            x: members.reduce((v, n) => Math.min(v, n.x), Infinity) - 14
            y: members.reduce((v, n) => Math.min(v, n.y), Infinity) - 12
            width: members.reduce((v, n) => Math.max(v, n.x + 284), 0) - x + 14
            height: members.reduce((v, n) => Math.max(v, n.y + 126), 0) - y + 12
            z: -2
            radius: root.mapTheme.radius
            readonly property color tint: [root.mapTheme.statusSuccess, root.mapTheme.actionPrimary, root.mapTheme.statusWarning, root.mapTheme.contentSecondary][index % 4]
            color: Qt.alpha(tint, 0.04)
            border.color: Qt.alpha(tint, 0.2)
            Accessible.ignored: true
        }
    }
    nodeDelegate: Component {
        Qan.NodeItem {
            id: nodeItem
            property var taskData: ({
                    id: "",
                    title: "",
                    status: "todo",
                    description: "",
                    number: 0,
                    blocked: 0
                })
            width: 284
            height: 126
            draggable: false
            droppable: false
            resizable: false
            connectable: Qan.NodeItem.UnConnectable
            PlanMapCard {
                id: card
                node: nodeItem.taskData
                mapTheme: root.mapTheme
                selected: root.selectedId === node.id
                editable: root.sourceModel ? root.sourceModel.editable : false
                onClicked: root.selectTask(node.id)
                onNavigate: direction => root.navigate(direction)
                onStatusRequested: status => root.statusRequested(node.id, status)
                DragHandler {
                    id: mover
                    target: nodeItem
                    xAxis.minimum: 0
                    xAxis.maximum: 100000
                    yAxis.minimum: 0
                    yAxis.maximum: 100000
                    onActiveChanged: {
                        if (active) {
                            root.moveStarted();
                            root.selectTask(card.node.id);
                        } else
                            root.moveTask(card.node.id, nodeItem.x, nodeItem.y);
                    }
                }
            }
            Controls.Button {
                id: input
                objectName: "map-port-in-" + nodeItem.taskData.id
                x: 126
                y: -14
                width: 32
                height: 28
                enabled: root.connectionFrom.length > 0 && root.sourceModel && root.sourceModel.editable
                text: "+"
                background: Rectangle {
                    anchors.centerIn: parent
                    width: 10
                    height: 10
                    radius: 5
                    color: root.mapTheme.surfaceContainer
                    border.color: input.visualFocus ? root.mapTheme.contentPrimary : root.mapTheme.actionPrimary
                    border.width: input.visualFocus ? 3 : 1.5
                }
                contentItem: Item {}
                Accessible.name: qsTr("Finish the connection at %1").arg(nodeItem.taskData.title)
                onClicked: root.connectTo(nodeItem.taskData.id)
            }
            Controls.Button {
                id: output
                objectName: "map-port-out-" + nodeItem.taskData.id
                x: 126
                y: 112
                width: 32
                height: 28
                enabled: root.sourceModel && root.sourceModel.editable
                background: Rectangle {
                    anchors.centerIn: parent
                    width: 10
                    height: 10
                    radius: 5
                    color: root.connectionFrom === nodeItem.taskData.id ? root.mapTheme.actionPrimary : root.mapTheme.surfaceContainer
                    border.color: output.visualFocus ? root.mapTheme.contentPrimary : root.mapTheme.actionPrimary
                    border.width: output.visualFocus ? 3 : 1.5
                }
                contentItem: Item {}
                Accessible.name: qsTr("Start a connection from %1").arg(nodeItem.taskData.title)
                onClicked: {
                    root.connectionFrom = nodeItem.taskData.id;
                    root.connectionError = "";
                }
                Controls.ToolTip.visible: hovered
                Controls.ToolTip.text: qsTr("Start a connection, then select the top port of the target. Escape cancels.")
            }
        }
    }
    edgeDelegate: Component {
        Qan.EdgeItem {
            id: edgeItem
            property var linkData: ({
                    from: "",
                    to: "",
                    done: false
                })
            // Reuse Foluma's curve and semantic colours; endpoints follow Qanava node items live.
            PlanMapEdges {
                x: -edgeItem.x
                y: -edgeItem.y
                width: root.width
                height: root.height
                z: -1
                mapTheme: root.mapTheme
                selectedId: root.selectedId
                edges: edgeItem.sourceItem && edgeItem.destinationItem ? [
                    {
                        from: edgeItem.linkData.from,
                        to: edgeItem.linkData.to,
                        done: edgeItem.linkData.done,
                        x1: edgeItem.sourceItem.x + 142,
                        y1: edgeItem.sourceItem.y + 126,
                        x2: edgeItem.destinationItem.x + 142,
                        y2: edgeItem.destinationItem.y
                    }
                ] : []
            }
        }
    }
    Controls.Label {
        visible: root.connectionFrom.length > 0
        x: 12
        y: 4
        z: 3
        text: root.connectionError || qsTr("Select the top port of the target. Esc cancels.")
        color: root.connectionError ? root.mapTheme.statusWarning : root.mapTheme.actionContent
        background: Rectangle {
            color: root.mapTheme.surfaceContainer
            radius: root.mapTheme.radiusSmall
        }
        padding: 6
    }
}
