import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ItemDelegate {
    id: root
    readonly property alias titleLabel: titleLabel
    property bool hideTitle: false
    property string detailHtml: ""
    readonly property alias detailLabel: detailLabel
    property bool dragReplica: false
    property string taskStatus: ""
    property bool keyboardFocused: activeFocus
    Accessible.role: Accessible.Button
    Accessible.name: root.text
    contentItem: RowLayout {
        Label {
            objectName: "selectionMarker"
            text: "▶"
            visible: root.highlighted
            Accessible.ignored: true
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            Label {
                id: titleLabel
                Layout.fillWidth: true
                objectName: root.dragReplica ? "dragGhostLiteral" : ""
                text: root.text
                textFormat: Text.PlainText
                font.bold: root.highlighted
                color: root.hideTitle ? "transparent" : root.palette.text
                wrapMode: Text.Wrap
                verticalAlignment: Text.AlignVCenter
            }
            Label {
                id: detailLabel
                objectName: root.dragReplica ? "" : root.objectName.replace("kanban-title-", "kanban-description-")
                Layout.fillWidth: true
                visible: root.detailHtml.length > 0
                font.weight: Font.Normal
                opacity: root.hideTitle ? 0 : 1
                text: root.detailHtml
                textFormat: Text.RichText
                wrapMode: Text.Wrap
                color: root.palette.text
                Accessible.ignored: root.hideTitle
            }
        }
    }
    Rectangle {
        objectName: "focusIndicator"
        anchors.fill: parent
        anchors.margins: -2
        color: "transparent"
        border.color: root.palette.highlight
        border.width: 2
        visible: root.keyboardFocused
        Accessible.ignored: true
    }
}
