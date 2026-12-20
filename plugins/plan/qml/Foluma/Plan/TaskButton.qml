import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ItemDelegate {
    id: root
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
        Label {
            Layout.fillWidth: true
            objectName: root.dragReplica ? "dragGhostLiteral" : ""
            text: root.text
            textFormat: Text.PlainText
            font.bold: root.highlighted
            color: root.palette.text
            wrapMode: Text.Wrap
            verticalAlignment: Text.AlignVCenter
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
