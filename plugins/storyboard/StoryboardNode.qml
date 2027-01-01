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
    width: outputNode ? 104 : 177
    height: sourceNode ? 140 : outputNode ? 44 : record.kind === "transition" ? 114 : 102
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
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 2
        height: node.outputNode ? parent.height - 4 : 31
        radius: node.theme.radiusSmall
        color: node.chosen ? node.theme.currentContainer : node.theme.surfaceContainer
        visible: !node.sourceNode || node.chosen
    }
    RowLayout {
        id: heading
        x: 11
        y: node.outputNode ? (node.height - height) / 2 : 8
        width: node.width - 22
        spacing: 6

        ViewIcon {
            theme: node.theme
            size: 16
            symbol: node.sourceNode ? "film-strip" : node.outputNode ? "monitor" : node.record.kind === "sequence" ? "stack" : "arrows-left-right"
            color: node.chosen ? node.theme.currentContent : node.theme.contentSecondary
        }
        Text {
            Layout.fillWidth: true
            text: node.sourceNode ? qsTr("Source") : node.record.title ?? ""
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font.family: node.theme.fontFamily
            font.pixelSize: node.sourceNode ? 12 : 13
            font.weight: node.sourceNode ? Font.Normal : Font.DemiBold
            color: node.chosen ? node.theme.currentContent : node.theme.contentPrimary
        }
    }
    Text {
        visible: node.sourceNode
        x: 11
        y: 30
        width: node.width - 22
        text: node.record.title ?? ""
        textFormat: Text.PlainText
        font.family: node.theme.fontFamily
        font.pixelSize: 13
        font.weight: Font.DemiBold
        color: node.theme.contentPrimary
        elide: Text.ElideRight
    }
    Rectangle {
        visible: node.sourceNode
        x: 10
        y: 49
        width: node.width - 20
        height: 70
        color: node.theme.surfaceContainer
        radius: node.theme.radiusExtraSmall
        clip: true

        Image {
            id: poster
            anchors.fill: parent
            visible: status === Image.Ready
            source: node.record.poster ?? ""
            fillMode: Image.PreserveAspectCrop
            sourceSize.width: 360
            sourceSize.height: 202
            asynchronous: true
        }
        Text {
            anchors.centerIn: parent
            visible: !poster.visible
            text: qsTr("QML")
            font.family: node.theme.codeFamily
            font.pixelSize: 12
            color: node.theme.contentSecondary
        }
    }
    Column {
        x: 13
        anchors.verticalCenter: parent.verticalCenter
        anchors.verticalCenterOffset: 8
        spacing: 7
        visible: !node.outputNode && !node.sourceNode

        Repeater {
            model: node.record.inputs ?? []
            Text {
                required property var modelData
                text: modelData.label
                textFormat: Text.PlainText
                color: node.theme.contentSecondary
                font.family: node.theme.fontFamily
                font.pixelSize: 12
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
        color: node.theme.contentPrimary
        font.family: node.theme.fontFamily
        font.pixelSize: 12
    }
    Text {
        visible: node.hasDuration
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 5
        anchors.leftMargin: 11
        anchors.rightMargin: 11
        horizontalAlignment: node.sourceNode ? Text.AlignLeft : Text.AlignHCenter
        text: qsTr("%1 frames").arg(node.record.settings?.frames ?? 0)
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
