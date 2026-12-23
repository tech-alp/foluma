import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import Foluma.Desktop
import Foluma.Plan as Plan
import Foluma.Editor

Controls.Control {
    id: root
    required property ViewerController controller
    property ViewTheme mapTheme: ViewTheme {}
    signal openRequested
    signal saveAsRequested
    signal reloadRequested
    implicitHeight: 50
    padding: 12
    background: Rectangle {
        color: root.mapTheme.surfaceContainer
        border.color: root.mapTheme.outlineSubtle
    }
    contentItem: RowLayout {
        spacing: 12
        Plan.PlanMapIcon {
            name: "leaf"
            color: root.mapTheme.statusSuccess
            Layout.preferredWidth: 25
            Layout.preferredHeight: 25
        }
        Text {
            objectName: "mapBrandLabel"
            text: "Foluma"
            color: root.mapTheme.contentPrimary
            font.pixelSize: 18
            font.weight: Font.DemiBold
        }
        Rectangle {
            width: 1
            Layout.fillHeight: true
            color: root.mapTheme.outlineSubtle
        }
        Text {
            Layout.fillWidth: true
            text: root.controller.model.graph.title || root.controller.path.split("/").pop() || qsTr("Plan görüntüleyici")
            textFormat: Text.PlainText
            color: root.mapTheme.contentPrimary
            font.pixelSize: 14
            elide: Text.ElideMiddle
        }
        Plan.PlanMapButton {
            objectName: "mapOpen"
            mapTheme: root.mapTheme
            text: qsTr("Aç…")
            onClicked: root.openRequested()
        }
        Plan.PlanMapButton {
            objectName: "mapSave"
            mapTheme: root.mapTheme
            text: qsTr("Kaydet")
            enabled: root.controller.path.length > 0
            onClicked: root.controller.save()
        }
        Plan.PlanMapButton {
            objectName: "mapSaveAs"
            mapTheme: root.mapTheme
            text: qsTr("Farklı kaydet…")
            visible: root.width >= 1000
            onClicked: root.saveAsRequested()
        }
        Plan.PlanMapButton {
            objectName: "mapReload"
            mapTheme: root.mapTheme
            text: qsTr("Yeniden yükle")
            visible: root.width >= 1100
            enabled: root.controller.path.length > 0
            onClicked: root.reloadRequested()
        }
        Text {
            visible: root.width >= 900
            text: root.controller.pendingChanges ? qsTr("● Kaydedilmedi") : qsTr("● Kaydedildi")
            color: root.controller.pendingChanges ? root.mapTheme.statusWarning : root.mapTheme.statusSuccess
            font.pixelSize: 12
        }
    }
}
