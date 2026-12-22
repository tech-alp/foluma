import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts

Controls.Control {
    id: root
    required property PlanListModel sourceModel
    property string selectedId: ""
    property string stageId: ""
    property bool compactDetailsOpen: false
    property PlanMapPalette mapTheme: PlanMapPalette {}
    readonly property var graph: sourceModel.graph
    signal selectTask(string id)
    signal linkRequested(url target)
    objectName: "planMapView"
    font.family: mapTheme.fontFamily
    font.pixelSize: 14
    palette.window: mapTheme.surfaceCanvas
    palette.base: mapTheme.surfaceContainer
    palette.button: mapTheme.surfaceContainer
    palette.buttonText: mapTheme.contentPrimary
    palette.windowText: mapTheme.contentPrimary
    palette.text: mapTheme.contentPrimary
    palette.placeholderText: mapTheme.contentSecondary
    palette.highlight: mapTheme.actionPrimary
    palette.highlightedText: mapTheme.actionForeground
    background: Rectangle {
        color: root.mapTheme.surfaceCanvas
    }
    onSourceModelChanged: {
        compactDetailsOpen = false;
        stageId = "";
        Qt.callLater(viewport.fit);
    }
    onSelectedIdChanged: {
        const task = sourceModel.task(selectedId);
        stageId = task.stageId || "";
    }
    contentItem: RowLayout {
        spacing: 0
        ListView {
            id: stages
            objectName: "mapStages"
            Layout.preferredWidth: 240
            visible: root.width >= 1280
            Layout.fillHeight: true
            Layout.topMargin: -16
            Layout.bottomMargin: 16
            clip: true
            model: root.graph.stages
            spacing: 4
            topMargin: 0
            delegate: Item {
                id: stageRow
                required property var modelData
                required property int index
                width: stages.width
                height: 76
                Controls.Button {
                    id: stage
                    readonly property var modelData: stageRow.modelData
                    readonly property int index: stageRow.index
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    objectName: "map-stage-" + modelData.id
                    padding: 14
                    checked: root.stageId === modelData.id
                    onClicked: {
                        root.stageId = modelData.id;
                        const first = root.graph.nodes.find(n => n.stageId === modelData.id);
                        if (first) {
                            root.selectTask(first.id);
                            viewport.focusTask(first.id);
                        }
                    }
                    background: Rectangle {
                        radius: 8
                        color: stage.checked ? root.mapTheme.actionContainer : stage.hovered ? root.mapTheme.surfaceRaised : "transparent"
                        border.color: stage.activeFocus ? root.mapTheme.actionPrimary : "transparent"
                    }
                    contentItem: RowLayout {
                        spacing: 12
                        Rectangle {
                            Layout.preferredWidth: 20
                            Layout.preferredHeight: 20
                            radius: 10
                            color: stage.checked ? root.mapTheme.actionPrimary : stage.modelData.completed === stage.modelData.total && stage.modelData.total > 0 ? root.mapTheme.statusSuccess : "transparent"
                            border.width: color === Qt.color("transparent") ? 2 : 0
                            border.color: root.mapTheme.contentSecondary
                            Text {
                                anchors.centerIn: parent
                                text: "✓"
                                visible: stage.checked || stage.modelData.completed === stage.modelData.total && stage.modelData.total > 0
                                color: root.mapTheme.actionForeground
                                font.pixelSize: 13
                                Accessible.ignored: true
                            }
                        }
                        Rectangle {
                            Layout.preferredWidth: 28
                            Layout.preferredHeight: 28
                            Layout.alignment: Qt.AlignTop
                            radius: 14
                            color: stage.checked ? root.mapTheme.surfaceContainer : root.mapTheme.surfaceRaised
                            Text {
                                anchors.centerIn: parent
                                text: stage.index + 1
                                color: stage.checked ? root.mapTheme.actionContent : root.mapTheme.contentPrimary
                                font.family: root.mapTheme.fontFamily
                                font.pixelSize: 13
                                font.weight: Font.Medium
                                Accessible.ignored: true
                            }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            Text {
                                Layout.fillWidth: true
                                text: stage.modelData.title
                                textFormat: Text.PlainText
                                color: stage.checked ? root.mapTheme.actionContent : root.mapTheme.contentPrimary
                                font.family: root.mapTheme.fontFamily
                                font.weight: Font.DemiBold
                                font.pixelSize: 15
                                elide: Text.ElideRight
                            }
                            Text {
                                text: qsTr("%1 / %2 tamamlandı").arg(stage.modelData.completed).arg(stage.modelData.total)
                                color: root.mapTheme.contentSecondary
                                font.family: root.mapTheme.fontFamily
                                font.pixelSize: 13
                            }
                        }
                    }
                    Accessible.name: modelData.title + ", " + qsTr("%1 / %2 tamamlandı").arg(modelData.completed).arg(modelData.total)
                }
            }
        }
        PlanMapViewport {
            id: viewport
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.rightMargin: details.visible ? 10 : 0
            detailToggleVisible: root.width < 900
            detailsOpen: root.compactDetailsOpen
            onToggleDetails: {
                root.compactDetailsOpen = !root.compactDetailsOpen;
                Qt.callLater(() => viewport.focusTask(root.selectedId));
            }
            compact: root.width < 1280
            sourceModel: root.sourceModel
            editable: root.sourceModel.editable
            graph: root.graph
            selectedId: root.selectedId
            mapTheme: root.mapTheme
            onStatusRequested: (id, status) => {
                root.selectTask(id);
                if (root.sourceModel.setStatus(id, status, root.sourceModel.revision))
                    Qt.callLater(() => viewport.focusTask(id));
            }
            onSelectTask: id => root.selectTask(id)
        }
        PlanMapDetails {
            id: details
            visible: root.width >= 900 || root.compactDetailsOpen
            Layout.preferredWidth: root.width < 900 ? 260 : root.width < 1100 ? 320 : 415
            Layout.fillHeight: true
            sourceModel: root.sourceModel
            connectionTools: viewport.qanavaEnabled
            selectedId: root.selectedId
            mapTheme: root.mapTheme
            onSelectTask: id => {
                root.selectTask(id);
                viewport.focusTask(id);
            }
            onLinkRequested: target => root.linkRequested(target)
        }
    }
}
