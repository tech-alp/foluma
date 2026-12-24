import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import Foluma.Editor

Controls.Button {
    id: root
    required property var link
    required property ViewTheme mapTheme
    property bool preceding: true
    property bool removable: false
    signal disconnectRequested
    implicitHeight: 40
    padding: 0
    Accessible.name: (preceding ? qsTr("Before: ") : qsTr("After: ")) + link.title
    background: Rectangle {
        color: "transparent"
        radius: root.mapTheme.radiusSmall
        border.color: root.visualFocus ? root.mapTheme.actionPrimary : "transparent"
    }
    contentItem: RowLayout {
        spacing: 10
        Text {
            Layout.preferredWidth: 78
            text: (root.preceding ? "♧  " + qsTr("Before:") : "♧  " + qsTr("After:"))
            color: root.mapTheme.contentPrimary
            font.family: root.mapTheme.fontFamily
            font.pixelSize: 14
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: root.mapTheme.radiusSmall
            color: root.down ? root.mapTheme.actionContainer : root.link.status === "done" ? Qt.alpha(root.mapTheme.statusSuccessContainer, 0.5) : root.mapTheme.surfaceRaised
            border.color: root.link.status === "done" ? root.mapTheme.statusSuccessContainer : root.mapTheme.outlineSubtle
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: 16
                Rectangle {
                    Layout.preferredWidth: 27
                    Layout.preferredHeight: 27
                    radius: 14
                    color: root.link.status === "done" ? root.mapTheme.statusSuccessContainer : root.mapTheme.outlineSubtle
                    Text {
                        anchors.centerIn: parent
                        text: root.link.number
                        color: root.mapTheme.contentPrimary
                        font.family: root.mapTheme.fontFamily
                        font.pixelSize: 13
                    }
                }
                Text {
                    Layout.fillWidth: true
                    text: root.link.title
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: root.mapTheme.contentPrimary
                    font.family: root.mapTheme.fontFamily
                    font.pixelSize: 14
                }
                Controls.ToolButton {
                    id: disconnect
                    objectName: "map-disconnect-" + (root.preceding ? "before-" : "after-") + root.link.id
                    visible: root.removable
                    Layout.preferredWidth: 28
                    Layout.preferredHeight: 28
                    text: "×"
                    contentItem: Text {
                        text: disconnect.text
                        color: root.mapTheme.contentSecondary
                        font.pixelSize: 18
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: root.mapTheme.radiusSmall
                        color: disconnect.hovered ? root.mapTheme.actionContainer : "transparent"
                        border.color: disconnect.visualFocus ? root.mapTheme.actionPrimary : "transparent"
                    }
                    Accessible.name: qsTr("Remove the connection to %1").arg(root.link.title)
                    Controls.ToolTip.visible: hovered
                    Controls.ToolTip.text: Accessible.name
                    onClicked: root.disconnectRequested()
                }
            }
        }
    }
}
