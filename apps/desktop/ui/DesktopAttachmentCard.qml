pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Foluma.Editor as Editor

Item {
    id: root
    required property ViewerController controller
    required property DesktopTheme theme
    property Editor.DocumentBlock block: null
    readonly property var info: block && block.view.session === controller.model.document ? controller.attachmentInfo(block.markdown, controller.path) : ({})
    readonly property bool available: !!info.available
    readonly property Item editor: null
    readonly property real firstLineCenter: height / 2
    height: row.implicitHeight + 2 * theme.spacingMedium
    objectName: "attachmentCard_" + (block?.blockId ?? "")

    Editor.ViewCard {
        anchors.fill: parent
        theme: root.block?.view.viewTheme ?? defaultTheme
    }
    Editor.ViewTheme {
        id: defaultTheme
    }
    RowLayout {
        id: row
        anchors.fill: parent
        anchors.margins: root.theme.spacingMedium
        spacing: root.theme.spacingMedium
        DesktopGlyph {
            symbol: "paperclip"
            size: 24
            color: root.theme.primary
        }
        ColumnLayout {
            spacing: root.theme.spacingUnit
            Layout.fillWidth: true
            Text {
                text: root.available ? root.info.name : qsTr("Attachment unavailable")
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
                font: root.theme.uiStrongFont
                color: root.theme.surfaceForeground
                Layout.fillWidth: true
            }
            Text {
                text: root.available ? root.info.type + " · " + root.info.size : qsTr("Select a file inside this document folder.")
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font: root.theme.uiFont
                color: root.theme.surfaceVariantForeground
                Layout.fillWidth: true
            }
            Text {
                visible: root.available
                text: root.info.path ?? ""
                textFormat: Text.PlainText
                elide: Text.ElideMiddle
                font: root.theme.uiFont
                color: root.theme.surfaceVariantForeground
                Layout.fillWidth: true
            }
        }
        DesktopButton {
            objectName: "revealAttachment_" + (root.block?.blockId ?? "")
            visible: root.available && !root.block?.view.visualExport
            symbol: "folder-open"
            text: root.width >= 330 ? qsTr("Show in folder") : ""
            enabled: root.block !== null && root.block.view.session === root.controller.model.document
            Accessible.name: qsTr("Show in folder")
            onClicked: root.controller.revealAttachment(root.block.markdown)
        }
    }
}
