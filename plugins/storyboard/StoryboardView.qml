pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls as QQC
import Qt.labs.StyleKit as SK
import QtQuick.Dialogs
import QtQuick.Layouts
import Foluma.Editor

BlockExtensionView {
    id: body

    property string documentPath: ""
    readonly property bool editable: session?.editable ?? false
    readonly property bool wide: width >= 800
    property bool timelineVisible: false
    property string editError: ""
    property string replacingSource: ""
    readonly property StoryboardModel storyboard: model
    readonly property alias sourceDialog: selectSource
    readonly property alias renderConfirmation: trustRender
    objectName: "qraftStoryboard"
    height: workspace.implicitHeight
    firstLineCenter: 30

    StoryboardModel {
        id: model
        text: body.text
        documentPath: body.documentPath
        onNodeAdded: id => {
            body.timelineVisible = false;
            graph.selectedId = id;
            Qt.callLater(() => {
                graph.synchronize();
                graph.fitNodes();
            });
        }
        onEditRequested: text => {
            body.editError = body.replaceText(text, body.session?.revision) ? "" : qsTr("The source changed. Try the edit again.");
        }
    }

    ColumnLayout {
        id: workspace
        anchors.fill: parent
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            spacing: 6

            ViewButton {
                theme: body.theme
                text: qsTr("Graph")
                role: !body.timelineVisible ? ViewButton.Normal : ViewButton.Quiet
                onClicked: body.timelineVisible = false
            }
            ViewButton {
                theme: body.theme
                text: qsTr("Timeline")
                role: body.timelineVisible ? ViewButton.Normal : ViewButton.Quiet
                objectName: "storyTimelineTab"
                onClicked: body.timelineVisible = true
            }
            Item {
                Layout.fillWidth: true
            }
            ViewButton {
                theme: body.theme
                role: ViewButton.Primary
                text: model.busy ? qsTr("Cancel render") : qsTr("Render preview")
                objectName: "storyRenderPreview"
                enabled: model.canRender || model.busy
                onClicked: model.busy ? model.cancelRender() : body.confirmRender("")
            }
            ViewButton {
                theme: body.theme
                text: qsTr("Export MP4")
                objectName: "storyExport"
                enabled: model.canRender && !model.busy
                onClicked: exportPath.open()
            }
        }

        GridLayout {
            Layout.fillWidth: true
            columns: body.wide ? 2 : 1
            columnSpacing: 12
            rowSpacing: 12

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 8

                StoryboardPreview {
                    Layout.fillWidth: true
                    storyboard: model
                    theme: body.theme
                    onRenderRequested: body.confirmRender("")
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: body.timelineVisible ? Math.max(326, timeline.implicitHeight + 24) : 342
                    radius: body.theme.radius
                    color: body.theme.surfaceCanvas
                    border.color: body.theme.outlineSubtle
                    clip: true

                    StoryboardGraph {
                        id: graph
                        anchors.fill: parent
                        anchors.margins: 1
                        anchors.bottomMargin: graphTools.height + 7
                        storyboard: model
                        theme: body.theme
                        editable: body.editable
                        visible: !body.timelineVisible
                    }
                    RowLayout {
                        id: graphTools
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        anchors.margins: 6
                        spacing: 4
                        visible: !body.timelineVisible

                        ViewButton {
                            id: add
                            theme: body.theme
                            text: qsTr("+ Add node")
                            objectName: "storyAddNode"
                            enabled: body.editable
                            onClicked: addMenu.open()
                            SK.Menu {
                                id: addMenu
                                y: -height
                                background: ViewCard {
                                    theme: body.theme
                                }
                                width: 288
                                NodeMenuItem {
                                    text: qsTr("Scene")
                                    subtitle: qsTr("Choose an existing QML file")
                                    glyph: "film-strip"
                                    objectName: "storyAddScene"
                                    onTriggered: {
                                        body.replacingSource = "";
                                        selectSource.open();
                                    }
                                }
                                NodeMenuItem {
                                    text: qsTr("Transition")
                                    subtitle: qsTr("Blend two scenes")
                                    glyph: "arrows-left-right"
                                    objectName: "storyAddTransition"
                                    onTriggered: model.addNode("transition")
                                }
                                NodeMenuItem {
                                    text: qsTr("Sequence")
                                    subtitle: qsTr("Play two clips in order")
                                    glyph: "stack"
                                    objectName: "storyAddSequence"
                                    onTriggered: model.addNode("sequence")
                                }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: graph.sourcePort ? qsTr("Choose an input · Esc cancels") : qsTr("Connect dots or choose inputs in Inspector")
                            font.family: body.theme.fontFamily
                            font.pixelSize: 11
                            color: body.theme.contentSecondary
                            elide: Text.ElideRight
                        }
                        ViewIconButton {
                            theme: body.theme
                            symbol: "arrows-out-simple"
                            hint: qsTr("Fit graph")
                            onClicked: graph.fitNodes()
                        }
                        ViewButton {
                            theme: body.theme
                            role: ViewButton.Quiet
                            text: "−"
                            Accessible.name: qsTr("Zoom out")
                            onClicked: graph.zoom = Math.max(graph.zoomMin + 0.01, graph.zoom - 0.1)
                        }
                        Text {
                            text: qsTr("%1%").arg(Math.round(graph.zoom * 100))
                            font.family: body.theme.fontFamily
                            font.pixelSize: 11
                            color: body.theme.contentSecondary
                        }
                        ViewButton {
                            theme: body.theme
                            role: ViewButton.Quiet
                            text: "+"
                            Accessible.name: qsTr("Zoom in")
                            onClicked: graph.zoom = Math.min(graph.zoomMax - 0.01, graph.zoom + 0.1)
                        }
                    }

                    StoryboardTimeline {
                        id: timeline
                        anchors.fill: parent
                        anchors.margins: 12
                        visible: body.timelineVisible
                        storyboard: model
                        theme: body.theme
                        editable: body.editable
                        onSelect: id => graph.selectedId = id
                    }
                }
            }

            Rectangle {
                Layout.fillHeight: body.wide
                Layout.fillWidth: !body.wide
                Layout.preferredWidth: body.wide ? 270 : 0
                Layout.minimumHeight: inspector.implicitHeight + 24
                radius: body.theme.radius
                color: body.theme.surfaceCanvas
                border.color: body.theme.outlineSubtle

                StoryboardInspector {
                    id: inspector
                    anchors.fill: parent
                    anchors.margins: 12
                    storyboard: model
                    selected: model.nodes.find(node => node.id === graph.selectedId)
                    theme: body.theme
                    editable: body.editable
                    onReplaceSource: id => {
                        body.replacingSource = id;
                        selectSource.open();
                    }
                    onRender: body.confirmRender("")
                    onExportVideo: exportPath.open()
                    onShowTimeline: body.timelineVisible = true
                }
            }
        }

        Text {
            Layout.fillWidth: true
            visible: !!text
            text: body.editError || model.notice || model.problem || (model.canRender ? qsTr("Ready to render · %1 frames at %2 fps").arg(model.frames).arg(model.fps) : "")
            textFormat: Text.PlainText
            color: body.editError || model.problem ? body.theme.statusWarning : body.theme.contentSecondary
            font.family: body.theme.fontFamily
            font.pixelSize: 12
            wrapMode: Text.Wrap
            maximumLineCount: 4
            elide: Text.ElideRight
        }
    }

    // Trust is scoped to the local source paths shown when the user approves.
    readonly property string sourceSignature: JSON.stringify([documentPath, model.nodes.filter(node => node.kind === "source").map(node => node.settings.scene).sort()])
    property string trustedSources: ""
    property string requestedSources: ""
    property url pendingExport: ""

    function confirmRender(destination: url): void {
        pendingExport = destination;
        requestedSources = sourceSignature;
        if (trustedSources === sourceSignature)
            runRender();
        else
            trustRender.open();
    }

    function runRender(): void {
        if (pendingExport.toString())
            model.renderFile(pendingExport);
        else
            model.renderPreview();
        pendingExport = "";
    }

    SK.Popup {
        id: trustRender
        objectName: "storyTrustRender"
        anchors.centerIn: QQC.Overlay.overlay
        width: Math.min(420, QQC.Overlay.overlay ? QQC.Overlay.overlay.width - 32 : 420)
        modal: true
        dim: true
        focus: true
        closePolicy: SK.Popup.CloseOnEscape
        padding: 0
        onOpened: cancelRender.forceActiveFocus(Qt.PopupFocusReason)
        background: ViewCard {
            theme: body.theme
        }
        contentItem: Item {
            implicitHeight: confirmationRows.implicitHeight + 36
            ColumnLayout {
                id: confirmationRows
                anchors.fill: parent
                anchors.margins: 18
                spacing: 12
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Render local QML sources?")
                    font.family: body.theme.fontFamily
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                    color: body.theme.contentPrimary
                    wrapMode: Text.Wrap
                    Accessible.role: Accessible.Heading
                }
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Qraft will run the local QML scenes referenced by this storyboard. Continue only if you trust the document and its source files.")
                    font.family: body.theme.fontFamily
                    font.pixelSize: 13
                    color: body.theme.contentBody
                    wrapMode: Text.Wrap
                }
                RowLayout {
                    Layout.fillWidth: true
                    Item {
                        Layout.fillWidth: true
                    }
                    ViewButton {
                        id: cancelRender
                        theme: body.theme
                        text: qsTr("Cancel")
                        objectName: "storyCancelTrust"
                        onClicked: trustRender.close()
                    }
                    ViewButton {
                        theme: body.theme
                        role: ViewButton.Primary
                        text: qsTr("Render video")
                        objectName: "storyConfirmRender"
                        onClicked: {
                            trustRender.close();
                            if (body.requestedSources !== body.sourceSignature) {
                                body.editError = qsTr("Scene sources changed. Review them and render again.");
                                return;
                            }
                            body.trustedSources = body.requestedSources;
                            body.runRender();
                        }
                    }
                }
            }
        }
    }
    FileDialog {
        id: selectSource
        title: body.replacingSource ? qsTr("Replace the scene QML") : qsTr("Add a Qraft scene")
        objectName: "storySourceDialog"
        currentFolder: model.projectFolder
        nameFilters: [qsTr("QML scenes (*.qml)")]
        onAccepted: {
            if (body.replacingSource)
                model.replaceSource(body.replacingSource, selectedFile);
            else
                model.addNode("source", selectedFile);
            body.replacingSource = "";
        }
        onRejected: body.replacingSource = ""
    }
    FileDialog {
        id: exportPath
        title: qsTr("Export to a new MP4")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "mp4"
        nameFilters: [qsTr("MP4 video (*.mp4)")]
        onAccepted: body.confirmRender(selectedFile)
    }

    component NodeMenuItem: ViewMenuItem {
        id: entry
        theme: body.theme
        required property string subtitle
        required property string glyph
        implicitHeight: 48
        Accessible.description: subtitle
        contentItem: RowLayout {
            spacing: 10
            Loader {
                Layout.preferredWidth: 20
                Layout.preferredHeight: 20
                active: !!entry.theme.icon
                sourceComponent: ViewIcon {
                    theme: entry.theme
                    symbol: entry.glyph
                    size: 20
                    color: entry.theme.contentSecondary
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    text: entry.text
                    font.family: entry.theme.fontFamily
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    color: entry.theme.contentPrimary
                }
                Text {
                    Layout.fillWidth: true
                    text: entry.subtitle
                    font.family: entry.theme.fontFamily
                    font.pixelSize: 12
                    color: entry.theme.contentSecondary
                    elide: Text.ElideRight
                }
            }
        }
    }
}
