import QtQuick

// The bullet, number or box of a list item, at the end of the column before its text.
Item {
    id: root
    required property ViewTheme theme
    // "•", "1." or a box, as LiveMarkdown gives it.
    required property string label
    property int depth: 1
    property alias font: number.font
    readonly property bool bullet: label === "•"
    readonly property bool box: label === "☐" || label === "☑"
    width: 28
    Rectangle {
        visible: root.bullet
        x: 6
        anchors.verticalCenter: parent.verticalCenter
        width: 6
        height: 6
        radius: 3
        // Every second level is a ring.
        color: root.depth % 2 ? root.theme.actionPrimary : "transparent"
        border.width: root.depth % 2 ? 0 : 1.5
        border.color: root.theme.actionPrimary
    }
    Rectangle {
        visible: root.box
        anchors.verticalCenter: parent.verticalCenter
        width: 18
        height: 18
        radius: root.theme.radiusExtraSmall
        color: root.label === "☑" ? root.theme.actionPrimary : "transparent"
        border.width: 2
        border.color: root.label === "☑" ? root.theme.actionPrimary : root.theme.contentSecondary
        Text {
            anchors.centerIn: parent
            visible: root.label === "☑"
            text: "✓"
            font.pixelSize: 13
            font.weight: Font.Bold
            color: root.theme.actionForeground
        }
    }
    Text {
        id: number
        visible: !root.bullet && !root.box
        anchors.right: parent.right
        anchors.rightMargin: 9
        anchors.verticalCenter: parent.verticalCenter
        text: root.label
        textFormat: Text.PlainText
        font.weight: Font.DemiBold
        color: root.theme.actionPrimary
    }
}
