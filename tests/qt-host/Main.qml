import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import Foluma.Desktop
import Foluma.PlanTabs

ApplicationWindow {
    id: window
    required property ViewerController controller
    property bool mapMode: planView.activeTab === 2
    property bool allowClose: false
    property string pendingAction: ""
    property url pendingUrl
    width: 1100
    height: 760
    minimumWidth: 800
    minimumHeight: 520
    visible: true
    title: "Foluma · " + (controller.path || qsTr("Plan görüntüleyici")) + (controller.pendingChanges ? " *" : "")
    function requestAction(action: string, url: url): void {
        pendingAction = action;
        pendingUrl = url;
        if (controller.pendingChanges)
            confirm.open();
        else
            continueAction(false);
    }
    function continueAction(saveFirst: bool): void {
        if (saveFirst && !controller.save())
            return;
        confirm.close();
        if (pendingAction === "close") {
            allowClose = true;
            window.close();
        } else if (pendingAction === "reload")
            controller.reload(true);
        else
            controller.openUrl(pendingUrl, true);
    }
    onClosing: close => {
        if (!allowClose && controller.pendingChanges) {
            close.accepted = false;
            requestAction("close", "");
        }
    }
    Shortcut {
        sequences: [StandardKey.Save]
        onActivated: window.controller.save()
    }
    header: Item {
        implicitHeight: window.mapMode ? 50 : legacyToolbar.implicitHeight
        ToolBar {
            id: legacyToolbar
            anchors.fill: parent
            visible: !window.mapMode
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                Label {
                    text: "Foluma"
                    font.bold: true
                    font.pixelSize: 20
                }
                Button {
                    text: qsTr("Aç…")
                    onClicked: openDialog.open()
                }
                Button {
                    text: qsTr("Kaydet")
                    enabled: window.controller.path.length > 0
                    onClicked: window.controller.save()
                }
                Button {
                    text: qsTr("Farklı kaydet…")
                    onClicked: saveDialog.open()
                }
                Button {
                    text: qsTr("Yeniden yükle")
                    enabled: window.controller.path.length > 0
                    onClicked: window.requestAction("reload", "")
                }
                Item {
                    Layout.fillWidth: true
                }
                Label {
                    text: window.controller.pendingChanges ? qsTr("Kaydedilmedi") : qsTr("Kaydedildi")
                    textFormat: Text.PlainText
                }
            }
        }
        PlanMapHeader {
            anchors.fill: parent
            visible: window.mapMode
            controller: window.controller
            onOpenRequested: openDialog.open()
            onSaveAsRequested: saveDialog.open()
            onReloadRequested: window.requestAction("reload", "")
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: window.mapMode ? 0 : 16
        Label {
            Layout.fillWidth: true
            visible: window.controller.error.length > 0
            text: window.controller.error
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: "#b42318"
        }
        PlanView {
            id: planView
            objectName: "planView"
            Layout.fillWidth: true
            Layout.fillHeight: true
            sourceModel: window.controller.model
            onLinkRequested: target => window.controller.requestLink(target)
            onSourceModelChanged: {
                selectedId = sourceModel.firstId();
                activeTab = sourceModel.editable ? 0 : 3;
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Label {
                Layout.fillWidth: true
                text: qsTr("Seçili görev: ") + planView.selectedId
                textFormat: Text.PlainText
                elide: Text.ElideRight
            }
            Button {
                objectName: "openReview"
                text: qsTr("Geri bildirim · Örnek")
                enabled: window.controller.model.editable
                onClicked: reviewPanel.open()
            }
        }
    }
    ReviewPanel {
        id: reviewPanel
        controller: window.controller
        taskId: planView.selectedId
        width: Math.min(window.width, 440)
        height: window.height
    }
    ExternalLinkDialog {
        controller: window.controller
        anchors.centerIn: parent
        width: Math.min(window.width - 32, 520)
    }
    FileDialog {
        id: openDialog
        objectName: "openDialog"
        title: qsTr("Plan aç")
        nameFilters: [qsTr("Markdown dosyaları (*.md *.markdown)"), qsTr("Tüm dosyalar (*)")]
        onAccepted: window.requestAction("open", selectedFile)
    }
    FileDialog {
        id: saveDialog
        objectName: "saveDialog"
        title: qsTr("Yeni dosyaya kaydet — mevcut dosyanın üzerine yazılmaz")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "md"
        onAccepted: window.controller.saveAs(selectedFile)
    }
    Dialog {
        id: confirm
        width: Math.min(window.width - 32, 520)
        title: qsTr("Kaydedilmemiş değişiklikler")
        modal: true
        anchors.centerIn: parent
        closePolicy: Popup.CloseOnEscape
        contentItem: ColumnLayout {
            Label {
                text: qsTr("Belge düzenlemeleri, notlar ve geri bildirim taslakları korunmalı mı?")
                textFormat: Text.PlainText
            }
            RowLayout {
                Button {
                    text: qsTr("Kaydet ve devam et")
                    enabled: !window.controller.review.hasDrafts
                    onClicked: window.continueAction(true)
                }
                Button {
                    text: qsTr("Değişikliklerden vazgeç")
                    onClicked: window.continueAction(false)
                }
                Button {
                    text: qsTr("İptal")
                    onClicked: confirm.close()
                }
            }
        }
    }
}
