pragma ComponentBehavior: Bound
import QtQuick
import Qt.labs.StyleKit as SK
import QtQuick.Layouts
import Foluma.Editor

ColumnLayout {
    id: inspector

    required property StoryboardModel storyboard
    required property ViewTheme theme
    required property bool editable
    required property var selected
    readonly property var styles: ["fade", "slide", "wipe", "zoom"]
    readonly property var easings: ["linear", "smooth", "out-cubic"]
    readonly property string kind: selected?.kind ?? ""
    readonly property var options: selected?.settings ?? ({})
    readonly property bool timed: kind === "source" || kind === "transition"

    signal replaceSource(string id)
    signal render
    signal exportVideo
    signal showTimeline
    spacing: 12

    Text {
        text: qsTr("Selected node")
        font.family: inspector.theme.fontFamily
        font.pixelSize: 13
        font.weight: Font.DemiBold
        color: inspector.theme.contentSecondary
    }
    Text {
        Layout.fillWidth: true
        text: inspector.selected?.title ?? qsTr("Select a node")
        color: inspector.theme.contentPrimary
        font.family: inspector.theme.fontFamily
        font.pixelSize: 18
        font.weight: Font.DemiBold
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
    }
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: description.implicitHeight + 20
        radius: inspector.theme.radiusSmall
        color: inspector.theme.surfaceContainer
        Text {
            id: description
            anchors.fill: parent
            anchors.margins: 10
            text: inspector.kind === "source" ? qsTr("A reusable QML scene. Change its source or duration, then add it to the timeline or connect its video output.") : inspector.kind === "transition" ? qsTr("Blend two scenes. Choose scene A and B below, then select the effect and overlap duration.") : inspector.kind === "sequence" ? qsTr("Play the first clip and then the next. Choose both inputs below or rearrange them in Timeline.") : inspector.kind === "output" ? qsTr("Choose the final video input. Render a preview to check it or export an MP4.") : qsTr("Select any node in the graph or a clip in the timeline to edit its settings here.")
            font.family: inspector.theme.fontFamily
            font.pixelSize: 12
            color: inspector.theme.contentBody
            wrapMode: Text.Wrap
        }
    }
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: 1
        color: inspector.theme.outlineSubtle
    }
    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 10
        rowSpacing: 8

        FieldLabel {
            visible: inspector.timed
            text: qsTr("Duration")
        }
        RowLayout {
            Layout.fillWidth: true
            visible: inspector.timed
            spacing: 5
            SK.SpinBox {
                id: duration
                objectName: "storyDuration"
                Layout.preferredWidth: 102
                Layout.minimumWidth: 80
                from: inspector.kind === "transition" ? 2 : 1
                to: inspector.kind === "transition" ? 1200 : 18000
                value: inspector.options.frames ?? from
                enabled: inspector.editable
                editable: enabled
                Accessible.name: qsTr("Duration in frames")
                onValueModified: inspector.storyboard.setFrames(inspector.selected.id, value)
            }
            FieldLabel {
                Layout.fillWidth: true
                text: inspector.storyboard.fps > 0 ? qsTr("%1 s").arg((duration.value / inspector.storyboard.fps).toLocaleString(Qt.locale(), 'f', 2)) : ""
            }
        }

        FieldLabel {
            visible: inspector.kind === "transition"
            text: qsTr("Style")
        }
        SK.ComboBox {
            id: styleBox
            objectName: "storyTransitionStyle"
            Layout.fillWidth: true
            visible: inspector.kind === "transition"
            enabled: inspector.editable
            model: inspector.styles.length
            function label(index: int): string {
                return [qsTr("Fade"), qsTr("Slide"), qsTr("Wipe"), qsTr("Zoom")][index] ?? "";
            }
            currentIndex: inspector.styles.indexOf(inspector.options.style)
            displayText: label(currentIndex)
            delegate: SK.ItemDelegate {
                required property int index
                width: styleBox.width
                text: styleBox.label(index)
            }
            Accessible.name: qsTr("Transition style")
            onActivated: index => inspector.storyboard.setTransition(inspector.selected.id, inspector.styles[index], inspector.options.easing)
        }
        FieldLabel {
            visible: inspector.kind === "transition"
            text: qsTr("Easing")
        }
        SK.ComboBox {
            id: easingBox
            objectName: "storyTransitionEasing"
            Layout.fillWidth: true
            visible: inspector.kind === "transition"
            enabled: inspector.editable
            model: inspector.easings.length
            function label(index: int): string {
                return [qsTr("Linear"), qsTr("Ease in out"), qsTr("Ease out")][index] ?? "";
            }
            currentIndex: inspector.easings.indexOf(inspector.options.easing)
            displayText: label(currentIndex)
            delegate: SK.ItemDelegate {
                required property int index
                width: easingBox.width
                text: easingBox.label(index)
            }
            Accessible.name: qsTr("Transition easing")
            onActivated: index => inspector.storyboard.setTransition(inspector.selected.id, inspector.options.style, inspector.easings[index])
        }
    }
    FieldLabel {
        Layout.fillWidth: true
        visible: inspector.kind === "source"
        text: qsTr("Source file: %1").arg(inspector.options.scene ?? "")
        wrapMode: Text.WrapAnywhere
    }
    ViewButton {
        Layout.fillWidth: true
        theme: inspector.theme
        text: qsTr("Replace QML file…")
        objectName: "storyReplaceSource"
        visible: inspector.kind === "source"
        enabled: inspector.editable
        onClicked: inspector.replaceSource(inspector.selected.id)
    }
    ViewButton {
        Layout.fillWidth: true
        theme: inspector.theme
        role: ViewButton.Primary
        text: qsTr("Add scene to timeline")
        objectName: "storyAddToTimeline"
        visible: inspector.kind === "source"
        enabled: inspector.editable && inspector.storyboard.timelineEditable
        onClicked: {
            if (inspector.storyboard.insertScene(inspector.selected.id, inspector.storyboard.placements.length, inspector.storyboard.generation))
                inspector.showTimeline();
        }
    }
    FieldLabel {
        visible: (inspector.selected?.inputs?.length ?? 0) > 0
        text: qsTr("Inputs")
        font.weight: Font.DemiBold
    }
    Repeater {
        model: inspector.selected?.inputs ?? []
        ColumnLayout {
            id: inputRow
            required property var modelData
            Layout.fillWidth: true
            spacing: 4
            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                Rectangle {
                    implicitWidth: 7
                    implicitHeight: 7
                    radius: 4
                    color: inputRow.modelData.source ? inspector.theme.statusSuccess : inspector.theme.connector
                }
                FieldLabel {
                    Layout.fillWidth: true
                    text: inspector.kind === "sequence" ? (inputRow.modelData.id === "main" ? qsTr("First clip") : qsTr("Next clip")) : inputRow.modelData.label
                    font.weight: Font.DemiBold
                }
                ViewIconButton {
                    theme: inspector.theme
                    symbol: "x"
                    hint: qsTr("Disconnect %1").arg(inputRow.modelData.label)
                    objectName: "storyDisconnect-" + inputRow.modelData.id
                    enabled: inspector.editable && !!inputRow.modelData.source
                    onClicked: inspector.storyboard.disconnectInput(inspector.selected.id, inputRow.modelData.id)
                }
            }
            SK.ComboBox {
                id: sourceChoice
                Layout.fillWidth: true
                objectName: "storyInputChoice-" + inputRow.modelData.id
                readonly property var options: inspector.storyboard.inputChoices(inspector.selected?.id ?? "", inputRow.modelData.id)
                model: options
                textRole: "title"
                valueRole: "id"
                currentIndex: Math.max(0, options.findIndex(option => option.id === inputRow.modelData.sourceId))
                enabled: inspector.editable
                Accessible.name: qsTr("Source for %1").arg(inputRow.modelData.label)
                onActivated: index => inspector.storyboard.setInput(inspector.selected.id, inputRow.modelData.id, options[index].id)
            }
        }
    }
    ViewButton {
        Layout.fillWidth: true
        theme: inspector.theme
        role: ViewButton.Primary
        text: qsTr("Render preview")
        visible: inspector.kind === "output"
        enabled: inspector.storyboard.canRender && !inspector.storyboard.busy
        onClicked: inspector.render()
    }
    ViewButton {
        Layout.fillWidth: true
        theme: inspector.theme
        text: qsTr("Export MP4")
        visible: inspector.kind === "output"
        enabled: inspector.storyboard.canRender && !inspector.storyboard.busy
        onClicked: inspector.exportVideo()
    }
    Image {
        Layout.fillWidth: true
        Layout.preferredHeight: visible ? width * 9 / 16 : 0
        source: inspector.selected?.poster ?? ""
        sourceSize.width: 384
        sourceSize.height: 216
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        visible: status === Image.Ready
    }
    ViewButton {
        theme: inspector.theme
        role: ViewButton.Quiet
        text: qsTr("Remove node")
        visible: inspector.kind !== "" && inspector.kind !== "output"
        enabled: inspector.editable
        onClicked: inspector.storyboard.removeNode(inspector.selected.id)
    }
    Item {
        Layout.fillHeight: true
    }

    component FieldLabel: Text {
        color: inspector.theme.contentSecondary
        font.family: inspector.theme.fontFamily
        font.pixelSize: 12
        textFormat: Text.PlainText
    }
}
