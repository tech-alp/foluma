import QtQuick

Rectangle {
    id: root
    required property KanbanDragLayer dragLayer
    required property string columnStatus
    objectName: "drop-placeholder-" + columnStatus
    radius: 8
    color: Qt.rgba(root.dragLayer.accentColor.r, root.dragLayer.accentColor.g, root.dragLayer.accentColor.b, 0.08)
    border.width: 2
    border.color: root.dragLayer.accentColor
    Accessible.ignored: true
    Text {
        anchors.centerIn: parent
        width: parent.width - 24
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: qsTr("+ %1 sütununa taşı").arg(root.dragLayer.statusLabel(root.columnStatus))
        textFormat: Text.PlainText
        color: root.dragLayer.foreground
        Accessible.ignored: true
    }
}
