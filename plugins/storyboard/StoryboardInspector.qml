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
    readonly property string typeLabel: kind === "source" ? qsTr("Scene") : kind === "transition" ? qsTr("Transition") : kind === "sequence" ? qsTr("Sequence") : kind === "output" ? qsTr("Output") : ""
    readonly property var range: storyboard.timeline.find(entry => entry.id === selected?.id)
    readonly property var firstScene: kind === "transition" ? storyboard.nodes.find(node => node.id === selected.inputs?.find(port => port.id === "a")?.sourceId) : selected

    signal replaceSource(string id)
    signal render
    signal exportVideo
    signal showTimeline
    signal previewFrame(int frame)
    spacing: 12
    objectName: "storyInspector"

    RowLayout {
        Layout.fillWidth: true
        Text {
            Layout.fillWidth: true
            text: qsTr("Inspector")
            color: inspector.theme.contentPrimary
            font.family: inspector.theme.fontFamily
            font.pixelSize: 16
            font.weight: Font.DemiBold
        }
        ViewIcon {
            theme: inspector.theme
            symbol: "sliders-horizontal"
            size: 18
            color: inspector.theme.contentSecondary
        }
    }
    SeparatorLine {}
    RowLayout {
        Layout.fillWidth: true
        spacing: 10
        ViewIcon {
            theme: inspector.theme
            size: 21
            symbol: inspector.kind === "source" ? "film-strip" : inspector.kind === "transition" ? "arrows-left-right" : inspector.kind === "sequence" ? "stack" : inspector.kind === "output" ? "monitor" : ""
            visible: inspector.kind !== ""
            color: inspector.theme.contentPrimary
        }
        Text {
            Layout.fillWidth: true
            text: inspector.selected?.title ?? qsTr("Select a node")
            font.family: inspector.theme.fontFamily
            font.pixelSize: 18
            font.weight: Font.DemiBold
            color: inspector.theme.contentPrimary
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: 2
        columnSpacing: 10
        rowSpacing: 10
        visible: inspector.kind !== ""

        FieldLabel {
            text: qsTr("Type")
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 32
            color: inspector.theme.surfaceContainer
            radius: inspector.theme.radiusSmall
            border.color: inspector.theme.outlineSubtle
            Text {
                anchors.fill: parent
                anchors.leftMargin: 9
                anchors.rightMargin: 9
                verticalAlignment: Text.AlignVCenter
                text: inspector.typeLabel
                font.family: inspector.theme.fontFamily
                font.pixelSize: 13
                color: inspector.theme.contentPrimary
            }
        }
        FieldLabel {
            visible: inspector.timed
            text: qsTr("Duration")
        }
        RowLayout {
            Layout.fillWidth: true
            visible: inspector.timed
            spacing: 6
            SK.SpinBox {
                id: duration
                objectName: "storyDuration"
                Layout.preferredWidth: 96
                Layout.minimumWidth: 70
                Layout.preferredHeight: 32
                from: inspector.kind === "transition" ? 2 : 1
                to: inspector.kind === "transition" ? 1200 : 18000
                value: inspector.options.frames ?? from
                enabled: inspector.editable
                editable: enabled
                Accessible.name: qsTr("Duration in frames")
                onValueModified: inspector.storyboard.setFrames(inspector.selected.id, value)
            }
            FieldLabel {
                text: qsTr("frames")
            }
            Item {
                Layout.fillWidth: true
            }
            Rectangle {
                implicitWidth: 57
                implicitHeight: 32
                radius: inspector.theme.radiusSmall
                color: inspector.theme.surfaceContainer
                Text {
                    anchors.centerIn: parent
                    text: inspector.storyboard.fps > 0 ? qsTr("%1 s").arg((duration.value / inspector.storyboard.fps).toLocaleString(Qt.locale(), 'f', 2)) : ""
                    font.family: inspector.theme.fontFamily
                    color: inspector.theme.contentPrimary
                    font.pixelSize: 12
                }
            }
        }
        FieldLabel {
            visible: inspector.kind === "transition"
            text: qsTr("Effect")
        }
        FieldCombo {
            id: styleBox
            objectName: "storyTransitionStyle"
            Layout.fillWidth: true
            visible: inspector.kind === "transition"
            enabled: inspector.editable
            model: [qsTr("Fade"), qsTr("Slide"), qsTr("Wipe"), qsTr("Zoom")]
            currentIndex: inspector.styles.indexOf(inspector.options.style)
            Accessible.name: qsTr("Transition style")
            onActivated: index => inspector.storyboard.setTransition(inspector.selected.id, inspector.styles[index], inspector.options.easing)
        }
        FieldLabel {
            visible: inspector.kind === "transition"
            text: qsTr("Easing")
        }
        FieldCombo {
            objectName: "storyTransitionEasing"
            Layout.fillWidth: true
            visible: inspector.kind === "transition"
            enabled: inspector.editable
            model: [qsTr("Linear"), qsTr("Ease in out"), qsTr("Ease out")]
            currentIndex: inspector.easings.indexOf(inspector.options.easing)
            Accessible.name: qsTr("Transition easing")
            onActivated: index => inspector.storyboard.setTransition(inspector.selected.id, inspector.options.style, inspector.easings[index])
        }
    }

    Text {
        Layout.fillWidth: true
        text: inspector.kind === "source" ? qsTr("Reusable QML scene. Change its duration or file, then connect its output.") : inspector.kind === "transition" ? qsTr("Overlap scene A and B; the effect blends both.") : inspector.kind === "sequence" ? qsTr("Play the first clip, then the next.") : inspector.kind === "output" ? qsTr("Choose the final input to preview or export.") : qsTr("Select a graph node or timeline clip.")
        font.family: inspector.theme.fontFamily
        font.pixelSize: 12
        color: inspector.theme.contentSecondary
        wrapMode: Text.Wrap
    }
    SeparatorLine {
        visible: inspector.kind === "source" || (inspector.selected?.inputs?.length ?? 0) > 0
    }
    FieldLabel {
        Layout.fillWidth: true
        visible: inspector.kind === "source"
        text: qsTr("Scene file")
        font.weight: Font.DemiBold
    }
    Rectangle {
        Layout.fillWidth: true
        implicitHeight: fileName.implicitHeight + 16
        radius: inspector.theme.radiusSmall
        color: inspector.theme.surfaceContainer
        visible: inspector.kind === "source"
        Text {
            id: fileName
            anchors.fill: parent
            anchors.margins: 8
            text: inspector.options.scene ?? ""
            textFormat: Text.PlainText
            font.family: inspector.theme.codeFamily
            font.pixelSize: 12
            wrapMode: Text.WrapAnywhere
            color: inspector.theme.contentPrimary
        }
    }
    RowLayout {
        Layout.fillWidth: true
        visible: inspector.kind === "source"
        ViewButton {
            theme: inspector.theme
            Layout.fillWidth: true
            text: qsTr("Replace QML…")
            objectName: "storyReplaceSource"
            enabled: inspector.editable
            onClicked: inspector.replaceSource(inspector.selected.id)
        }
        StoryboardAccentButton {
            Layout.fillWidth: true
            theme: inspector.theme
            text: qsTr("Add to timeline")
            objectName: "storyAddToTimeline"
            enabled: inspector.editable && inspector.storyboard.timelineEditable
            onClicked: {
                if (inspector.storyboard.insertScene(inspector.selected.id, inspector.storyboard.placements.length, inspector.storyboard.generation))
                    inspector.showTimeline();
            }
        }
    }
    FieldLabel {
        visible: (inspector.selected?.inputs?.length ?? 0) > 0
        text: qsTr("Inputs")
        font.weight: Font.DemiBold
        color: inspector.theme.contentPrimary
    }
    Repeater {
        model: inspector.selected?.inputs ?? []
        RowLayout {
            id: inputRow
            required property var modelData
            Layout.fillWidth: true
            spacing: 8
            Rectangle {
                implicitWidth: 10
                implicitHeight: 10
                radius: 5
                color: inputRow.modelData.source ? inspector.theme.statusSuccess : inspector.theme.connector
            }
            FieldLabel {
                Layout.preferredWidth: inspector.kind === "sequence" ? 32 : 16
                text: inspector.kind === "sequence" ? (inputRow.modelData.id === "main" ? qsTr("First") : qsTr("Next")) : inputRow.modelData.label
                font.weight: Font.DemiBold
            }
            FieldCombo {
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
            ViewIconButton {
                theme: inspector.theme
                symbol: "x"
                size: 24
                iconSize: 14
                hint: qsTr("Disconnect %1").arg(inputRow.modelData.label)
                objectName: "storyDisconnect-" + inputRow.modelData.id
                enabled: inspector.editable && !!inputRow.modelData.source
                onClicked: inspector.storyboard.disconnectInput(inspector.selected.id, inputRow.modelData.id)
            }
        }
    }
    StoryboardAccentButton {
        Layout.fillWidth: true
        theme: inspector.theme
        symbol: "play-fill"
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
    SeparatorLine {
        visible: inspector.kind === "transition" || inspector.kind === "source"
    }
    FieldLabel {
        visible: inspector.kind === "transition" || inspector.kind === "source"
        text: inspector.kind === "transition" ? qsTr("Source A preview") : qsTr("Scene preview")
        color: inspector.theme.contentPrimary
        font.weight: Font.DemiBold
    }
    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: width * 9 / 16
        visible: inspector.kind === "transition" || inspector.kind === "source"
        radius: inspector.theme.radiusSmall
        color: inspector.theme.surfaceContainer
        clip: true
        Image {
            id: sceneStill
            anchors.fill: parent
            source: inspector.firstScene?.poster ?? ""
            sourceSize.width: 480
            sourceSize.height: 270
            fillMode: Image.PreserveAspectFit
            asynchronous: true
        }
        Text {
            anchors.centerIn: parent
            visible: sceneStill.status !== Image.Ready
            text: inspector.firstScene ? qsTr("QML scene") : qsTr("Choose scene A")
            font.family: inspector.theme.fontFamily
            font.pixelSize: 13
            color: inspector.theme.contentSecondary
        }
    }
    ViewButton {
        Layout.fillWidth: true
        theme: inspector.theme
        role: ViewButton.Quiet
        text: inspector.kind === "transition" ? qsTr("Go to transition in preview") : qsTr("Go to scene in preview")
        visible: !!inspector.range && inspector.timed
        enabled: inspector.storyboard.previewCurrent
        onClicked: inspector.previewFrame(inspector.range.start)
    }
    Item {
        Layout.fillHeight: true
    }
    SeparatorLine {
        visible: inspector.kind !== "" && inspector.kind !== "output"
    }
    ViewButton {
        theme: inspector.theme
        role: ViewButton.Quiet
        text: qsTr("Remove node")
        objectName: "storyRemoveNode"
        visible: inspector.kind !== "" && inspector.kind !== "output"
        enabled: inspector.editable
        onClicked: inspector.storyboard.removeNode(inspector.selected.id)
    }

    component SeparatorLine: Rectangle {
        Layout.fillWidth: true
        implicitHeight: 1
        color: inspector.theme.outlineSubtle
    }
    component FieldLabel: Text {
        color: inspector.theme.contentSecondary
        font.family: inspector.theme.fontFamily
        font.pixelSize: 13
        textFormat: Text.PlainText
    }
    component FieldCombo: SK.ComboBox {
        id: field
        implicitHeight: 32
        SK.StyleVariation.variations: ["comboBoxExtraSmall"]
        background: Rectangle {
            radius: inspector.theme.radiusSmall
            color: inspector.theme.surfaceContainer
            border.color: field.visualFocus ? inspector.theme.actionPrimary : inspector.theme.outlineSubtle
        }
    }
}
