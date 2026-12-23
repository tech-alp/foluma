import QtQuick
import QtQuick.Controls.Basic
import Foluma.Desktop
import Foluma.Plan as Plan
import QtQuick.Layouts
import Foluma.Editor

Drawer {
    id: root
    objectName: "reviewPanel"
    required property ViewerController controller
    required property string taskId
    property ViewTheme mapTheme: ViewTheme {}
    font.family: mapTheme.fontFamily
    font.pixelSize: 13
    palette.windowText: mapTheme.contentPrimary
    palette.text: mapTheme.contentPrimary
    palette.buttonText: mapTheme.contentPrimary
    palette.placeholderText: mapTheme.contentSecondary
    property string requestId: ""
    readonly property var taskRequests: {
        controller.review.version;
        return controller.review.requests.filter(entry => entry.taskId === root.taskId);
    }
    readonly property var current: {
        controller.review.version;
        const proposal = controller.review.proposal(root.requestId);
        return proposal.taskId === root.taskId ? proposal : {};
    }
    function latest(): void {
        // A taskId handler can run before taskRequests has reevaluated its binding.
        const requests = controller.review.requests.filter(entry => entry.taskId === root.taskId);
        requestId = requests.length ? requests[requests.length - 1].id : "";
        comment.text = controller.review.draft(taskId);
    }
    function statusText(status: string): string {
        if (status === "pending")
            return qsTr("Onay bekliyor");
        if (status === "accepted")
            return qsTr("Onaylandı · belge geçmişinde");
        if (status === "rejected")
            return qsTr("Reddedildi");
        if (status === "stale")
            return qsTr("Belge değişti · yeni öneri isteyin");
        return qsTr("Henüz öneri yok");
    }
    edge: Qt.RightEdge
    modal: false
    padding: 0
    background: Rectangle {
        color: root.mapTheme.surfaceContainer
        border.color: root.mapTheme.outlineSubtle
    }
    onTaskIdChanged: latest()
    onOpened: latest()
    Connections {
        target: root.controller
        function onModelChanged(): void {
            root.latest();
            root.close();
        }
    }
    contentItem: Item {
        ColumnLayout {
            id: paneLayout
            anchors.fill: parent
            anchors.margins: 16
            spacing: 10
            RowLayout {
                Label {
                    color: root.mapTheme.contentPrimary
                    text: qsTr("Görev geri bildirimi")
                    font.bold: true
                    font.pixelSize: 20
                    Layout.fillWidth: true
                }
                Plan.PlanMapButton {
                    mapTheme: root.mapTheme
                    implicitWidth: 38
                    objectName: "closeReview"
                    text: "×"
                    Accessible.name: qsTr("İncelemeyi kapat")
                    onClicked: root.close()
                }
            }
            ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth
                ColumnLayout {
                    width: paneLayout.width
                    spacing: 10
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("ÖRNEK MOD · Gerçek AI kullanılmıyor")
                        color: root.mapTheme.actionContent
                        font.bold: true
                        wrapMode: Text.Wrap
                    }
                    Label {
                        color: root.mapTheme.contentPrimary
                        Layout.fillWidth: true
                        text: qsTr("Yorumunuz saklanır, anlamı yorumlanmaz. Her öneri yalnız açıklamanın sonuna sabit bir örnek kabul ölçütü ekler. Onaydan önce belge değişmez. Kuyruk bu oturuma özeldir; dosya yeniden açılınca temizlenir.")
                        wrapMode: Text.Wrap
                        textFormat: Text.PlainText
                    }
                    Label {
                        color: root.mapTheme.contentPrimary
                        objectName: "reviewTarget"
                        Layout.fillWidth: true
                        text: qsTr("Görev: ") + root.taskId + (root.current.id ? qsTr(" · rev ") + root.current.revision : "")
                        textFormat: Text.PlainText
                        wrapMode: Text.WrapAnywhere
                    }
                    TextArea {
                        id: comment
                        objectName: "reviewComment"
                        Layout.fillWidth: true
                        Layout.preferredHeight: 88
                        placeholderText: qsTr("Bu görev için yorumunuz…")
                        Accessible.name: qsTr("Seçili göreve bağlı yorum")
                        wrapMode: TextEdit.Wrap
                        textFormat: TextEdit.PlainText
                        selectByMouse: true
                        color: root.mapTheme.contentPrimary
                        placeholderTextColor: root.mapTheme.contentSecondary
                        padding: 10
                        background: Rectangle {
                            radius: 7
                            color: root.mapTheme.surfaceCanvas
                            border.color: comment.activeFocus ? root.mapTheme.actionPrimary : root.mapTheme.outlineSubtle
                        }
                        onTextChanged: root.controller.review.setDraft(root.taskId, text)
                    }
                    Label {
                        color: root.mapTheme.contentPrimary
                        visible: root.controller.review.hasDrafts
                        Layout.fillWidth: true
                        text: qsTr("Yorum taslakları bellekte tutulur. Öneri isteyerek kuyruğa alın; Kaydet yorumları belgeye yazmaz.")
                        wrapMode: Text.Wrap
                    }
                    Plan.PlanMapButton {
                        mapTheme: root.mapTheme
                        objectName: "requestProposal"
                        text: qsTr("Örnek öneri oluştur")
                        enabled: comment.text.trim().length > 0 && comment.text.length <= 4096
                        onClicked: {
                            if (root.controller.review.propose(root.taskId))
                                root.latest();
                        }
                    }
                    ComboBox {
                        id: history
                        objectName: "reviewHistory"
                        Layout.fillWidth: true
                        visible: root.taskRequests.length > 0
                        model: root.taskRequests
                        textRole: "comment"
                        contentItem: Text {
                            text: history.displayText
                            color: root.mapTheme.contentPrimary
                            font: root.font
                            verticalAlignment: Text.AlignVCenter
                            elide: Text.ElideRight
                            leftPadding: 10
                            rightPadding: 28
                            textFormat: Text.PlainText
                        }
                        currentIndex: root.taskRequests.findIndex(entry => entry.id === root.requestId)
                        Accessible.name: qsTr("Bu görevin yorum kuyruğu")
                        background: Rectangle {
                            radius: 7
                            color: root.mapTheme.surfaceRaised
                            border.color: root.mapTheme.outlineSubtle
                        }
                        onActivated: index => root.requestId = root.taskRequests[index].id
                    }
                    Label {
                        color: root.mapTheme.contentPrimary
                        objectName: "reviewStatus"
                        Layout.fillWidth: true
                        text: root.statusText(root.current.status || "")
                        wrapMode: Text.Wrap
                        font.bold: true
                    }
                    Label {
                        color: root.mapTheme.contentPrimary
                        visible: !!root.current.id
                        text: qsTr("ÖNCE · Açıklama")
                        font.bold: true
                    }
                    ScrollView {
                        visible: !!root.current.id
                        Layout.fillWidth: true
                        Layout.preferredHeight: 116
                        contentWidth: availableWidth
                        TextArea {
                            objectName: "reviewBefore"
                            text: root.current.before || ""
                            color: root.mapTheme.contentPrimary
                            readOnly: true
                            selectByMouse: true
                            wrapMode: TextEdit.Wrap
                            textFormat: TextEdit.PlainText
                            padding: 10
                            background: Rectangle {
                                radius: 7
                                color: root.mapTheme.surfaceCanvas
                                border.color: root.mapTheme.outlineSubtle
                            }
                        }
                    }
                    Label {
                        color: root.mapTheme.contentPrimary
                        visible: !!root.current.id
                        text: qsTr("SONRA · Açıklama")
                        font.bold: true
                    }
                    ScrollView {
                        visible: !!root.current.id
                        Layout.fillWidth: true
                        Layout.preferredHeight: 154
                        contentWidth: availableWidth
                        TextArea {
                            objectName: "reviewAfter"
                            text: root.current.after || ""
                            color: root.mapTheme.contentPrimary
                            readOnly: true
                            selectByMouse: true
                            wrapMode: TextEdit.Wrap
                            textFormat: TextEdit.PlainText
                            padding: 10
                            background: Rectangle {
                                radius: 7
                                color: root.mapTheme.surfaceCanvas
                                border.color: root.mapTheme.outlineSubtle
                            }
                        }
                    }
                }
            }
            RowLayout {
                Plan.PlanMapButton {
                    mapTheme: root.mapTheme
                    objectName: "acceptProposal"
                    text: qsTr("Onayla")
                    enabled: root.current.status === "pending" && !root.controller.model.hasDrafts
                    onClicked: root.controller.review.accept(root.requestId, root.taskId)
                }
                Plan.PlanMapButton {
                    mapTheme: root.mapTheme
                    objectName: "rejectProposal"
                    text: qsTr("Reddet")
                    enabled: root.current.status === "pending" || root.current.status === "stale"
                    onClicked: root.controller.review.reject(root.requestId)
                }
                Plan.PlanMapButton {
                    mapTheme: root.mapTheme
                    objectName: "reviewUndo"
                    text: qsTr("Geri al")
                    enabled: root.controller.model.canUndo && !root.controller.model.hasDrafts
                    onClicked: root.controller.model.undo()
                }
            }
        }
    }
}
