pragma ComponentBehavior: Bound
import QtQuick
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
    readonly property StoryboardModel storyboard: model
    objectName: "qraftStoryboard"
    height: workspace.implicitHeight
    firstLineCenter: 30

    StoryboardModel {
        id: model
        text: body.text
        documentPath: body.documentPath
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
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: body.timelineVisible ? Math.max(230, timeline.implicitHeight + 24) : 342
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
                            enabled: body.editable
                            onClicked: addMenu.open()
                            SK.Menu {
                                id: addMenu
                                y: -height
                                background: ViewCard {
                                    theme: body.theme
                                }
                                ViewMenuItem {
                                    theme: body.theme
                                    text: qsTr("QML scene…")
                                    onTriggered: selectSource.open()
                                }
                                ViewMenuItem {
                                    theme: body.theme
                                    text: qsTr("Transition")
                                    onTriggered: model.addNode("transition")
                                }
                                ViewMenuItem {
                                    theme: body.theme
                                    text: qsTr("Sequence")
                                    onTriggered: model.addNode("sequence")
                                }
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            visible: graph.sourcePort !== null
                            text: qsTr("Choose an input · Esc cancels")
                            font.family: body.theme.fontFamily
                            font.pixelSize: 11
                            color: body.theme.contentSecondary
                            elide: Text.ElideRight
                        }
                        Item {
                            Layout.fillWidth: true
                            visible: graph.sourcePort === null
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
                        onSelect: id => {
                            body.timelineVisible = false;
                            graph.selectedId = id;
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillHeight: body.wide
                Layout.fillWidth: !body.wide
                Layout.preferredWidth: body.wide ? 240 : 0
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
                }
            }
        }

        Text {
            Layout.fillWidth: true
            visible: !!text
            text: body.editError || model.notice || model.problem
            textFormat: Text.PlainText
            color: body.editError || model.problem ? body.theme.statusWarning : body.theme.contentSecondary
            font.family: body.theme.fontFamily
            font.pixelSize: 12
            wrapMode: Text.Wrap
            maximumLineCount: 4
            elide: Text.ElideRight
        }
    }

    property bool trustThisBlock: false
    property url pendingExport: ""

    function confirmRender(destination: url): void {
        pendingExport = destination;
        if (trustThisBlock)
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

    MessageDialog {
        id: trustRender
        title: qsTr("Render local QML sources?")
        text: qsTr("Qraft will run the QML sources in this storyboard. Only continue if you trust this document and its scene files.")
        buttons: MessageDialog.Ok | MessageDialog.Cancel
        onAccepted: {
            body.trustThisBlock = true;
            body.runRender();
        }
        onRejected: body.pendingExport = ""
    }

    FileDialog {
        id: selectSource
        title: qsTr("Add a Qraft scene")
        nameFilters: [qsTr("QML scenes (*.qml)")]
        onAccepted: model.addNode("source", selectedFile)
    }
    FileDialog {
        id: exportPath
        title: qsTr("Export to a new MP4")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "mp4"
        nameFilters: [qsTr("MP4 video (*.mp4)")]
        onAccepted: body.confirmRender(selectedFile)
    }
}
