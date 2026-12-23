import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import Foluma.Text as Rich
import Foluma.Editor

Controls.ScrollView {
    id: root
    required property PlanListModel sourceModel
    required property ViewTheme mapTheme
    property string selectedId: ""
    property bool connectionTools: false
    readonly property var details: {
        const revision = sourceModel.revision;
        const draftRevision = sourceModel.draftRevision;
        return sourceModel.task(selectedId);
    }
    signal selectTask(string id)
    signal linkRequested(url target)
    objectName: "mapDetails"
    clip: true
    padding: 22
    contentWidth: availableWidth
    background: Rectangle {
        color: root.mapTheme.surfaceContainer
        border.color: root.mapTheme.outlineSubtle
        radius: root.mapTheme.radius
    }
    function toggleSubtask(id: string, done: bool): void {
        if (sourceModel.setSubtask(selectedId, id, done, sourceModel.revision)) {
            Accessible.announce(qsTr("Alt görev güncellendi."));
            Qt.callLater(function () {
                for (let i = 0; i < subtaskItems.count; ++i) {
                    const item = subtaskItems.itemAt(i);
                    if (item && item.modelData.id === id)
                        item.forceActiveFocus(Qt.OtherFocusReason);
                }
            });
        }
    }
    ColumnLayout {
        width: root.availableWidth
        spacing: 16
        RowLayout {
            Layout.fillWidth: true
            spacing: 16
            Rectangle {
                width: 36
                height: 36
                radius: 18
                color: root.mapTheme.surfaceRaised
                Text {
                    anchors.centerIn: parent
                    text: root.details.number || ""
                    color: root.mapTheme.contentPrimary
                    font.family: root.mapTheme.fontFamily
                    font.pixelSize: 16
                    Accessible.ignored: true
                }
            }
            Text {
                Layout.fillWidth: true
                text: root.details.title || qsTr("Bir görev seçin")
                textFormat: Text.PlainText
                color: root.mapTheme.contentPrimary
                font.family: root.mapTheme.fontFamily
                font.pixelSize: 22
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
            }
        }
        Controls.ComboBox {
            id: status
            objectName: "mapStatus"
            Layout.leftMargin: 60
            Layout.preferredWidth: 126
            implicitHeight: 32
            PlanStatus {
                id: look
                theme: root.mapTheme
                status: root.details.status || "todo"
            }
            background: Rectangle {
                radius: 16
                color: look.container
                border.width: status.activeFocus ? 2 : 0
                border.color: root.mapTheme.actionPrimary
            }
            contentItem: Text {
                text: status.displayText
                color: look.content
                font.pixelSize: 14
                font.weight: Font.Normal
                leftPadding: 12
                rightPadding: 28
                verticalAlignment: Text.AlignVCenter
            }
            indicator: Text {
                text: "⌄"
                color: look.content
                x: status.width - width - 12
                y: (status.height - height) / 2
                Accessible.ignored: true
            }
            model: [qsTr("○ Bekliyor"), qsTr("◔ Yapılıyor"), qsTr("✓ Tamamlandı")]
            currentIndex: ["todo", "doing", "done"].indexOf(root.details.status)
            enabled: root.sourceModel.editable && root.selectedId.length > 0
            onActivated: index => root.sourceModel.setStatus(root.selectedId, ["todo", "doing", "done"][index], root.sourceModel.revision)
            Accessible.name: qsTr("Seçili görev durumu")
        }
        Rich.MarkdownView {
            Layout.fillWidth: true
            Layout.leftMargin: 60
            font.family: root.mapTheme.fontFamily
            font.pixelSize: 14
            markdown: root.details.description || ""
            color: root.mapTheme.contentSecondary
            linkColor: root.mapTheme.actionPrimary
            codeBackground: root.mapTheme.surfaceRaised
            onLinkRequested: target => root.linkRequested(target)
        }
        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: root.mapTheme.outlineSubtle
        }
        RowLayout {
            Layout.fillWidth: true
            Text {
                text: qsTr("Alt görevler")
                color: root.mapTheme.contentPrimary
                font.family: root.mapTheme.fontFamily
                font.pixelSize: 16
                font.bold: true
            }
            Item {
                Layout.fillWidth: true
            }
            Text {
                text: (root.details.completedSubtasks || 0) + " / " + (root.details.subtasks || []).length
                color: root.mapTheme.contentSecondary
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Repeater {
                id: subtaskItems
                model: root.details.subtasks || []
                PlanMapCheckBox {
                    required property var modelData
                    mapTheme: root.mapTheme
                    objectName: "map-subtask-" + modelData.id
                    Layout.fillWidth: true
                    text: modelData.title
                    checked: modelData.done
                    enabled: root.sourceModel.editable
                    onClicked: root.toggleSubtask(modelData.id, checked)
                }
            }
            Text {
                visible: subtaskItems.count === 0
                text: qsTr("Bu görevde alt görev tanımlanmamış.")
                color: root.mapTheme.contentSecondary
                font.pixelSize: 13
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
        }
        Rectangle {
            Layout.fillWidth: true
            height: 1
            color: root.mapTheme.outlineSubtle
        }
        Text {
            text: qsTr("Bağlantılar")
            color: root.mapTheme.contentPrimary
            font.family: root.mapTheme.fontFamily
            font.pixelSize: 16
            font.bold: true
        }
        Repeater {
            model: root.details.predecessors || []
            PlanMapRelation {
                mapTheme: root.mapTheme
                required property var modelData
                link: modelData
                objectName: "map-link-before-" + modelData.id
                Layout.fillWidth: true
                preceding: true
                removable: root.connectionTools && root.sourceModel.editable
                onDisconnectRequested: root.sourceModel.setDependency(modelData.id, root.selectedId, false, root.sourceModel.revision)
                onClicked: root.selectTask(modelData.id)
            }
        }
        Repeater {
            model: root.details.successors || []
            PlanMapRelation {
                mapTheme: root.mapTheme
                required property var modelData
                link: modelData
                objectName: "map-link-after-" + modelData.id
                Layout.fillWidth: true
                preceding: false
                removable: root.connectionTools && root.sourceModel.editable
                onDisconnectRequested: root.sourceModel.setDependency(root.selectedId, modelData.id, false, root.sourceModel.revision)
                onClicked: root.selectTask(modelData.id)
            }
        }
        Text {
            visible: !(root.details.predecessors || []).length && !(root.details.successors || []).length
            text: qsTr("Bağımlılık tanımlanmamış.")
            color: root.mapTheme.contentSecondary
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        Controls.Pane {
            Layout.fillWidth: true
            padding: 16
            background: Rectangle {
                radius: root.mapTheme.radiusSmall
                color: root.mapTheme.statusWarningContainer
                border.color: root.mapTheme.outlineSubtle
            }
            contentItem: ColumnLayout {
                spacing: 8
                Text {
                    text: qsTr("✎  Görev notu")
                    color: root.mapTheme.contentPrimary
                    font.family: root.mapTheme.fontFamily
                    font.pixelSize: 15
                    font.bold: true
                }
                Controls.TextArea {
                    objectName: "mapNote"
                    Layout.fillWidth: true
                    Layout.minimumHeight: 56
                    font.family: root.mapTheme.fontFamily
                    font.pixelSize: 14
                    color: root.mapTheme.contentSecondary
                    background: Rectangle {
                        color: "transparent"
                    }
                    text: root.details.draftNote || ""
                    textFormat: TextEdit.PlainText
                    wrapMode: TextEdit.Wrap
                    placeholderText: qsTr("Bu göreve bir not ekleyin…")
                    enabled: root.sourceModel.editable && root.selectedId.length > 0
                    onTextChanged: if (activeFocus)
                        root.sourceModel.setNoteDraft(root.selectedId, text)
                    Accessible.name: qsTr("Seçili görev notu")
                }
                PlanMapButton {
                    mapTheme: root.mapTheme
                    visible: root.sourceModel.hasDrafts
                    text: qsTr("Notu uygula")
                    enabled: root.sourceModel.hasDrafts
                    onClicked: root.sourceModel.applyNote(root.selectedId, root.sourceModel.revision)
                }
            }
        }
        Controls.Button {
            id: complete
            objectName: "mapComplete"
            Layout.fillWidth: true
            text: root.details.status === "done" ? qsTr("↶  Yeniden aç") : qsTr("✓  Tamamlandı olarak işaretle")
            enabled: root.sourceModel.editable && root.selectedId.length > 0
            onClicked: root.sourceModel.setStatus(root.selectedId, root.details.status === "done" ? "todo" : "done", root.sourceModel.revision)
            padding: 14
            contentItem: Text {
                text: complete.text
                color: root.mapTheme.actionForeground
                font.family: root.mapTheme.fontFamily
                font.pixelSize: 15
                wrapMode: Text.Wrap
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                radius: root.mapTheme.radiusSmall
                color: complete.down ? Qt.darker(root.mapTheme.actionPrimary, 1.12) : root.mapTheme.actionPrimary
                border.color: complete.activeFocus ? root.mapTheme.contentPrimary : root.mapTheme.actionPrimary
                border.width: complete.activeFocus ? 2 : 1
            }
        }
    }
}
