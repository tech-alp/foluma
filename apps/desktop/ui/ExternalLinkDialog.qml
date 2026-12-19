import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

Dialog {
    id: root
    required property ViewerController controller
    title: qsTr("Dış bağlantı")
    modal: true
    closePolicy: Popup.CloseOnEscape
    onClosed: controller.cancelLink()
    Connections {
        target: root.controller
        function onPendingLinkChanged(): void {
            if (root.controller.pendingLink.toString().length > 0)
                root.open();
            else
                root.close();
        }
    }
    contentItem: ColumnLayout {
        spacing: 16
        Label {
            text: qsTr("Bu adres tarayıcıda açılsın mı?")
            textFormat: Text.PlainText
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        Label {
            text: root.controller.pendingLink.toString()
            textFormat: Text.PlainText
            Layout.fillWidth: true
            wrapMode: Text.WrapAnywhere
        }
        RowLayout {
            Button {
                text: qsTr("Tarayıcıda aç")
                onClicked: root.controller.confirmLink()
            }
            Button {
                text: qsTr("İptal")
                onClicked: root.controller.cancelLink()
            }
        }
    }
}
