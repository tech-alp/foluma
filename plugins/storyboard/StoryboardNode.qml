pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QuickQanava as Qan
import Foluma.Editor

Qan.NodeItem {
    id: node

    required property ViewTheme theme
    required property StoryboardGraph canvas
    property var record: ({
            settings: {},
            inputs: [],
            outputs: []
        })
    readonly property bool sourceNode: record.kind === "source"
    readonly property bool outputNode: record.kind === "output"
    readonly property bool chosen: !!record.id && canvas.selectedId === record.id
    readonly property bool hasDuration: sourceNode || record.kind === "transition"

    objectName: "storyNode-" + (record.id ?? "")
    width: outputNode ? 100 : 163
    height: sourceNode ? 126 : outputNode ? 44 : record.kind === "transition" ? 105 : 92
    draggable: false
    droppable: false
    resizable: false
    connectable: Qan.NodeItem.UnConnectable
    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: record.title ?? ""
    Accessible.onPressAction: canvas.selectedId = record.id ?? ""
    Keys.onReturnPressed: canvas.selectedId = record.id ?? ""

    Rectangle {
        anchors.fill: parent
        color: node.theme.surfaceCanvas
        radius: node.theme.radius
        border.width: node.chosen || node.activeFocus ? 1.5 : 1
        border.color: node.chosen || node.activeFocus ? node.theme.actionPrimary : node.theme.outlineSubtle
    }
    Rectangle {
        anchors.fill: heading
        anchors.margins: -5
        color: node.theme.currentContainer
        radius: node.theme.radiusSmall
        visible: node.chosen
    }
    RowLayout {
        id: heading
        x: 11
        y: node.outputNode ? (node.height - height) / 2 : 9
        width: node.width - 22
        spacing: 6

        ViewIcon {
            theme: node.theme
            size: 14
            symbol: node.sourceNode ? "film-strip" : node.outputNode ? "monitor" : node.record.kind === "sequence" ? "stack" : "arrows-left-right"
            color: node.chosen ? node.theme.currentContent : node.theme.contentSecondary
        }
        Text {
            Layout.fillWidth: true
            text: node.record.title ?? ""
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font.family: node.theme.fontFamily
            font.pixelSize: 13
            font.weight: Font.DemiBold
            color: node.chosen ? node.theme.currentContent : node.theme.contentPrimary
        }
    }
    Item {
        visible: node.sourceNode
        x: 10
        y: 32
        width: node.width - 20
        height: 67

        Rectangle {
            anchors.fill: parent
            color: node.theme.surfaceContainer
            radius: node.theme.radiusSmall
        }
        Image {
            id: poster
            anchors.fill: parent
            visible: status === Image.Ready
            source: node.record.poster ?? ""
            fillMode: Image.PreserveAspectFit
            sourceSize.width: 300
            sourceSize.height: 170
            asynchronous: true
        }
        ViewIcon {
            anchors.centerIn: parent
            theme: node.theme
            symbol: "film-strip"
            size: 24
            color: node.theme.contentSecondary
            visible: !poster.visible
        }
    }
    Column {
        x: 13
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: 8
        spacing: 7
        visible: !node.outputNode

        Repeater {
            model: node.record.inputs ?? []
            Text {
                required property var modelData
                text: modelData.label
                textFormat: Text.PlainText
                color: node.theme.contentSecondary
                font.family: node.theme.fontFamily
                font.pixelSize: 11
            }
        }
    }
    Text {
        visible: !node.sourceNode && !node.outputNode
        anchors.right: parent.right
        anchors.rightMargin: 12
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: 8
        text: qsTr("Video")
        color: node.theme.contentSecondary
        font.family: node.theme.fontFamily
        font.pixelSize: 11
    }
    Text {
        visible: node.hasDuration
        x: 11
        y: node.height - height - 8
        text: node.sourceNode ? qsTr("Scene · %1 fr").arg(node.record.settings?.frames ?? 0) : qsTr("Overlap · %1 fr").arg(node.record.settings?.frames ?? 0)
        color: node.theme.contentSecondary
        font.family: node.theme.fontFamily
        font.pixelSize: 11
    }
    TapHandler {
        onTapped: node.canvas.selectedId = node.record.id
    }
    DragHandler {
        id: mover
        enabled: node.canvas.editable
        target: node
        xAxis.minimum: 0
        xAxis.maximum: 20000
        yAxis.minimum: 0
        yAxis.maximum: 20000
        onActiveChanged: {
            if (active)
                node.canvas.selectedId = node.record.id;
            else
                node.canvas.storyboard.moveNode(node.record.id, Math.round(node.x), Math.round(node.y));
        }
    }
}
