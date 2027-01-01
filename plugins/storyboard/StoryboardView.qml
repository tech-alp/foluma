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
    property bool workspaceMode: false
    property bool externalControls: false
    readonly property bool wide: width >= 840
    readonly property bool docked: workspaceMode && wide
    property bool timelineVisible: false
    readonly property alias selectedNodeId: graph.selectedId
    function selectNode(id: string): void {
        graph.selectedId = id;
    }
    function requestRender(): void {
        if (model.busy)
            model.cancelRender();
        else
            body.confirmRender("");
    }
    function requestExport(): void {
        exportPath.open();
    }
    property string editError: ""
    property string replacingSource: ""
    readonly property StoryboardModel storyboard: model
    readonly property alias sourceDialog: selectSource
    readonly property alias renderConfirmation: trustRender
    objectName: body.blockId ? "qraftStoryboard" : ""
    implicitHeight: workspace.implicitHeight
    height: implicitHeight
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

    Flickable {
        id: workspaceScroll
        anchors.fill: parent
        contentWidth: width
        contentHeight: workspace.height
        flickableDirection: Flickable.VerticalFlick
        boundsBehavior: Flickable.StopAtBounds
        interactive: body.workspaceMode && !body.wide
        clip: interactive
        QQC.ScrollBar.vertical: QQC.ScrollBar {
            policy: body.workspaceMode && !body.wide ? QQC.ScrollBar.AsNeeded : QQC.ScrollBar.AlwaysOff
        }

        ColumnLayout {
            id: workspace
            width: workspaceScroll.width
            height: body.docked ? workspaceScroll.height : implicitHeight
            spacing: body.workspaceMode ? 6 : 8

            RowLayout {
                Layout.fillWidth: true
                spacing: 6
                visible: !body.externalControls

                ViewButton {
                    theme: body.theme
                    text: qsTr("Graph")
                    objectName: body.externalControls ? "" : "storyGraphTab"
                    role: !body.timelineVisible ? ViewButton.Normal : ViewButton.Quiet
                    onClicked: body.timelineVisible = false
                }
                ViewButton {
                    theme: body.theme
                    text: qsTr("Timeline")
                    role: body.timelineVisible ? ViewButton.Normal : ViewButton.Quiet
                    objectName: body.externalControls ? "" : "storyTimelineTab"
                    onClicked: body.timelineVisible = true
                }
                Item {
                    Layout.fillWidth: true
                }
                ViewButton {
                    theme: body.theme
                    role: ViewButton.Primary
                    text: model.busy ? qsTr("Cancel render") : qsTr("Render preview")
                    objectName: body.externalControls ? "" : "storyRenderPreview"
                    enabled: model.canRender || model.busy
                    onClicked: model.busy ? model.cancelRender() : body.confirmRender("")
                }
                ViewButton {
                    theme: body.theme
                    text: qsTr("Export MP4")
                    objectName: body.externalControls ? "" : "storyExport"
                    enabled: model.canRender && !model.busy
                    onClicked: exportPath.open()
                }
            }

            GridLayout {
                Layout.fillWidth: true
                Layout.fillHeight: body.docked
                Layout.topMargin: body.workspaceMode ? 10 : 0
                Layout.leftMargin: body.workspaceMode ? 12 : 0
                Layout.rightMargin: body.workspaceMode && !body.wide ? 12 : 0
                columns: body.wide ? 2 : 1
                columnSpacing: 12
                rowSpacing: 12

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: body.docked
                    spacing: body.workspaceMode ? 10 : 8

                    StoryboardPreview {
                        id: previewPanel
                        Layout.fillWidth: true
                        Layout.topMargin: body.workspaceMode ? 4 : 0
                        storyboard: model
                        theme: body.theme
                        viewportHeight: body.docked ? Math.max(180, Math.min(370, Math.round(body.height * 0.39))) : 0
                        onRenderRequested: body.confirmRender("")
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.fillHeight: body.docked
                        Layout.minimumHeight: body.docked ? 200 : 0
                        Layout.preferredHeight: body.timelineVisible ? Math.max(326, timeline.implicitHeight + 24) : body.workspaceMode ? 420 : 342
                        radius: body.theme.radius
                        color: body.theme.surfaceCanvas
                        border.color: body.theme.outlineSubtle
                        objectName: "storyGraphPanel"
                        clip: true

                        StoryboardGraph {
                            id: graph
                            anchors.fill: parent
                            anchors.margins: 1
                            anchors.bottomMargin: graphBar.height + 12
                            storyboard: model
                            theme: body.theme
                            editable: body.editable
                            visible: !body.timelineVisible
                        }
                        Rectangle {
                            id: graphBar
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            anchors.margins: 8
                            height: 40
                            radius: body.theme.radiusSmall
                            color: body.theme.surfaceCanvas
                            border.color: body.theme.outlineSubtle
                            visible: !body.timelineVisible

                            RowLayout {
                                id: graphTools
                                anchors.fill: parent
                                anchors.margins: 5
                                spacing: 7

                                StoryboardAccentButton {
                                    id: add
                                    theme: body.theme
                                    text: qsTr("Add node")
                                    symbol: "plus"
                                    controlHeight: 30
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

                                ViewIconButton {
                                    theme: body.theme
                                    symbol: "arrows-out-simple"
                                    hint: qsTr("Fit graph")
                                    onClicked: graph.fitNodes()
                                }
                                Text {
                                    Layout.fillWidth: true
                                    text: graph.sourcePort ? qsTr("Choose an input · Esc cancels") : qsTr("Drag output to input")
                                    font.family: body.theme.fontFamily
                                    font.pixelSize: 12
                                    color: body.theme.contentSecondary
                                    elide: Text.ElideRight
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
                    Layout.preferredWidth: body.wide ? (body.workspaceMode ? Math.max(270, Math.min(326, body.width * 0.265)) : 270) : 0
                    Layout.minimumHeight: body.docked ? 0 : inspector.implicitHeight + 24
                    radius: body.workspaceMode ? body.theme.radiusSmall : body.theme.radius
                    color: body.theme.surfaceCanvas
                    border.color: body.theme.outlineSubtle
                    objectName: "storyInspectorDock"
                    clip: true

                    Flickable {
                        id: inspectorScroll
                        anchors.fill: parent
                        anchors.margins: 15
                        contentWidth: width
                        contentHeight: Math.max(height, inspector.implicitHeight)
                        flickableDirection: Flickable.VerticalFlick
                        boundsBehavior: Flickable.StopAtBounds
                        clip: true
                        QQC.ScrollBar.vertical: QQC.ScrollBar {
                            policy: QQC.ScrollBar.AsNeeded
                        }

                        StoryboardInspector {
                            id: inspector
                            width: inspectorScroll.width
                            height: Math.max(inspectorScroll.height, implicitHeight)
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
                            onPreviewFrame: frame => previewPanel.seekFrame(frame)
                        }
                    }
                }
            }

            Text {
                Layout.fillWidth: true
                Layout.leftMargin: body.workspaceMode ? 14 : 0
                Layout.bottomMargin: body.workspaceMode ? 7 : 0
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
                    StoryboardAccentButton {
                        theme: body.theme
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
