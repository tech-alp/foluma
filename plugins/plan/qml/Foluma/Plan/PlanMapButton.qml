import QtQuick
import QtQuick.Controls.Basic as Controls
import Foluma.Editor

Controls.Button {
    id: root
    required property ViewTheme mapTheme
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: 38
    padding: 10
    leftPadding: 14
    rightPadding: 14
    contentItem: Text {
        text: root.text
        textFormat: Text.PlainText
        color: root.enabled ? root.mapTheme.contentPrimary : root.mapTheme.contentSecondary
        font.family: root.mapTheme.fontFamily
        font.pixelSize: 13
        font.weight: Font.Normal
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.Wrap
    }
    background: Rectangle {
        radius: root.mapTheme.radiusSmall
        color: root.down ? root.mapTheme.actionContainer : root.hovered ? root.mapTheme.surfaceRaised : root.mapTheme.surfaceContainer
        border.color: root.activeFocus ? root.mapTheme.actionPrimary : root.mapTheme.outlineSubtle
        border.width: root.activeFocus ? 2 : 1
        opacity: root.enabled ? 1 : 0.55
    }
}
