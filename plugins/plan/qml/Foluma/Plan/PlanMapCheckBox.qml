import QtQuick
import QtQuick.Controls.Basic as Controls
import Foluma.Editor

Controls.CheckBox {
    id: root
    required property ViewTheme mapTheme
    implicitHeight: 44
    padding: 12
    spacing: 10
    indicator: Rectangle {
        x: root.leftPadding
        y: (root.height - height) / 2
        implicitWidth: 21
        implicitHeight: 21
        radius: root.mapTheme.radiusExtraSmall
        color: root.checked ? root.mapTheme.actionPrimary : root.mapTheme.surfaceContainer
        border.width: root.activeFocus ? 2 : 1
        border.color: root.checked || root.activeFocus ? root.mapTheme.actionPrimary : root.mapTheme.connector
        Text {
            anchors.centerIn: parent
            text: "✓"
            color: root.mapTheme.actionForeground
            font.pixelSize: 16
            visible: root.checked
            Accessible.ignored: true
        }
    }
    contentItem: Text {
        text: root.text
        textFormat: Text.PlainText
        leftPadding: root.indicator.width + root.spacing
        verticalAlignment: Text.AlignVCenter
        wrapMode: Text.Wrap
        color: root.mapTheme.contentPrimary
        font.family: root.mapTheme.fontFamily
        font.pixelSize: 14
        font.weight: Font.Normal
    }
    background: Rectangle {
        color: root.mapTheme.surfaceContainer
        border.color: root.mapTheme.outlineSubtle
        radius: root.mapTheme.radiusSmall
    }
}
