import QtQuick
import Qt.labs.StyleKit as SK

// One line of a menu that a view opens.
SK.MenuItem {
    id: root
    required property ViewTheme theme
    implicitHeight: 30
    leftPadding: 8
    rightPadding: 8
    topPadding: 0
    bottomPadding: 0
    indicator: null
    contentItem: Text {
        text: root.text
        textFormat: Text.PlainText
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
        font.family: root.theme.fontFamily
        font.pixelSize: 13
        color: root.theme.contentPrimary
        opacity: root.enabled ? 1 : 0.4
    }
    background: Rectangle {
        radius: root.theme.radiusSmall
        color: Qt.alpha(root.theme.contentPrimary, root.highlighted || root.down ? 0.07 : 0)
    }
}
