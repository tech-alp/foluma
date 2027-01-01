import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import Foluma.Editor as Editor

Dialog {
    id: root
    objectName: "externalLinkDialog"
    required property ViewerController controller
    property Editor.ViewTheme previewTheme: defaultPreviewTheme
    title: qsTr("External link")
    modal: true
    closePolicy: Popup.CloseOnEscape
    onClosed: controller.cancelLink()
    Editor.ViewTheme {
        id: defaultPreviewTheme
    }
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
        Loader {
            id: preview
            active: root.controller.linkPreviewAvailable
            source: active ? "qrc:/qt/qml/Foluma/LinkPreview/LinkPreviewCard.qml" : ""
            Layout.fillWidth: true
        }
        Binding {
            target: preview.item
            property: "theme"
            value: root.previewTheme
            when: preview.status === Loader.Ready
        }
        Binding {
            target: preview.item
            property: "url"
            value: root.controller.pendingLink
            when: preview.status === Loader.Ready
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
