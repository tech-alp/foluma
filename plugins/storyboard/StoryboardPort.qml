pragma ComponentBehavior: Bound
import QtQuick
import QuickQanava as Qan
import Foluma.Editor

Qan.PortItem {
    id: port

    required property ViewTheme theme
    required property StoryboardGraph canvas
    property string sceneId: ""
    property string portId: ""
    property bool connected: false
    // Qanava fills its constant type after constructing the port delegate.
    property bool output: false
    readonly property bool armed: output && canvas.sourcePort === port
    readonly property bool available: !output && !connected && canvas.sourcePort !== null && canvas.storyboard.inputChoices(sceneId, portId).some(choice => choice.id === canvas.sourcePort.sceneId)

    objectName: "storyPort-" + sceneId + "-" + portId
    width: 18
    height: 18
    draggable: false
    resizable: false
    activeFocusOnTab: canvas.editable
    Accessible.role: Accessible.Button
    Accessible.name: output ? qsTr("Output %1").arg(label) : qsTr("Input %1").arg(label)
    Accessible.onPressAction: canvas.usePort(port)
    Keys.onReturnPressed: canvas.usePort(port)
    Keys.onSpacePressed: canvas.usePort(port)

    Rectangle {
        anchors.centerIn: parent
        width: port.armed || port.activeFocus || port.available ? 13 : 10
        height: width
        radius: width / 2
        color: port.connected || port.armed ? port.theme.actionPrimary : port.theme.surfaceCanvas
        border.color: port.available || port.connected || port.output ? port.theme.actionPrimary : port.theme.connector
        border.width: 1.5
    }
    MouseArea {
        anchors.fill: parent
        enabled: port.canvas.editable
        cursorShape: Qt.CrossCursor
        onClicked: port.canvas.usePort(port)
    }
    DragHandler {
        enabled: port.canvas.editable && port.output
        target: null
        onActiveChanged: {
            if (active) {
                port.canvas.sourcePort = port;
                port.canvas.draggingPort = true;
            } else if (port.canvas.draggingPort) {
                port.canvas.dropAt(centroid.scenePosition);
                port.canvas.draggingPort = false;
            }
        }
        onCentroidChanged: if (active)
            port.canvas.dragPoint = port.canvas.mapFromItem(null, centroid.scenePosition)
    }
}
