import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import Foluma.Plan
import Foluma.Editor

Controls.Control {
    id: root
    required property PlanListModel sourceModel
    property ViewTheme mapTheme: ViewTheme {}
    signal tabRequested(int index)
    implicitHeight: 77
    padding: 16
    font.family: mapTheme.fontFamily
    palette.buttonText: mapTheme.contentPrimary
    palette.text: mapTheme.contentPrimary
    background: Rectangle {
        color: root.mapTheme.surfaceContainer
        border.color: root.mapTheme.outlineSubtle
    }
    contentItem: RowLayout {
        spacing: 12
        RowLayout {
            Layout.minimumWidth: 212
            Layout.maximumWidth: 212
            Layout.fillWidth: false
            visible: root.width >= 1280
            spacing: 12
            PlanMapIcon {
                name: "stages"
                Layout.preferredWidth: 20
                Layout.preferredHeight: 20
                color: root.mapTheme.contentSecondary
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("Aşamalar")
                color: root.mapTheme.contentPrimary
                font.family: root.mapTheme.fontFamily
                font.pixelSize: 16
                font.weight: Font.DemiBold
            }
        }
        RowLayout {
            Layout.leftMargin: 18
            Layout.fillWidth: false
            spacing: 3
            Repeater {
                model: [qsTr("Odak"), qsTr("Kanban"), qsTr("Plan Haritası"), qsTr("Kaynak")]
                Controls.Button {
                    id: tab
                    required property int index
                    required property string modelData
                    objectName: "map-tab-" + index
                    text: modelData
                    checkable: true
                    checked: index === 2
                    Accessible.role: Accessible.PageTab
                    Accessible.selected: checked
                    onClicked: root.tabRequested(index)
                    padding: 10
                    implicitWidth: implicitContentWidth + 24
                    implicitHeight: 38
                    contentItem: RowLayout {
                        spacing: 9
                        PlanMapIcon {
                            Layout.preferredWidth: 18
                            Layout.preferredHeight: 18
                            name: ["focus", "card", "map", "book"][tab.index]
                            color: tab.checked ? root.mapTheme.actionContent : root.mapTheme.contentSecondary
                        }
                        Text {
                            text: tab.text
                            color: tab.checked ? root.mapTheme.actionContent : root.mapTheme.contentSecondary
                            font.family: root.mapTheme.fontFamily
                            font.pixelSize: 14
                            verticalAlignment: Text.AlignVCenter
                        }
                    }
                    background: Rectangle {
                        radius: 8
                        color: tab.checked ? root.mapTheme.actionContainer : tab.hovered ? root.mapTheme.surfaceRaised : "transparent"
                        border.color: tab.checked || tab.activeFocus ? root.mapTheme.actionPrimary : root.mapTheme.outlineSubtle
                    }
                }
            }
        }
        Item {
            Layout.fillWidth: true
        }
        Text {
            objectName: "map-progress"
            text: qsTr("%1 / %2 tamamlandı").arg(root.sourceModel.graph.completed).arg(root.sourceModel.graph.total)
            color: root.mapTheme.contentPrimary
            font.pixelSize: 13
        }
        Controls.ProgressBar {
            id: progress
            Layout.preferredWidth: 152
            visible: root.width >= 1280
            value: root.sourceModel.graph.total ? root.sourceModel.graph.completed / root.sourceModel.graph.total : 0
            Accessible.name: qsTr("Plan ilerlemesi")
            background: Rectangle {
                implicitHeight: 8
                radius: 4
                color: root.mapTheme.outlineSubtle
            }
            contentItem: Item {
                implicitHeight: 8
                Rectangle {
                    width: progress.visualPosition * parent.width
                    height: parent.height
                    radius: 4
                    color: root.mapTheme.statusSuccess
                }
            }
        }
        PlanMapButton {
            objectName: "mapUndo"
            Layout.preferredWidth: 38
            mapTheme: root.mapTheme
            text: "↶"
            Accessible.name: qsTr("Geri al")
            enabled: root.sourceModel.canUndo && !root.sourceModel.hasDrafts
            onClicked: root.sourceModel.undo()
        }
        PlanMapButton {
            objectName: "mapRedo"
            Layout.preferredWidth: 38
            mapTheme: root.mapTheme
            text: "↷"
            Accessible.name: qsTr("Yinele")
            enabled: root.sourceModel.canRedo && !root.sourceModel.hasDrafts
            onClicked: root.sourceModel.redo()
        }
    }
}
