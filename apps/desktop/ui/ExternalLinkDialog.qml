import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

Dialog {
    id: root
    required property ViewerController controller
    title: qsTr("External link")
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
            text: qsTr("Open this address in the browser?")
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
                text: qsTr("Open in browser")
                onClicked: root.controller.confirmLink()
            }
            Button {
                text: qsTr("Cancel")
                onClicked: root.controller.cancelLink()
            }
        }
    }
}
