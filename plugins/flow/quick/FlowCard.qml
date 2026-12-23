import QtQuick
import QtQuick.Controls.Basic as Controls
import Foluma.Editor

// One step on the map.
Controls.AbstractButton {
    id: root
    required property ViewTheme theme
    required property var step
    required property int number
    property bool current: false
    property bool passed: false
    readonly property color ink: current ? theme.currentContent : theme.contentPrimary
    leftPadding: 14
    rightPadding: 14
    topPadding: 10
    bottomPadding: 8
    Accessible.name: qsTr("Step %1, %2, by %3, gives %4").arg(number).arg(step.title).arg(step.by).arg(step.gives)
    Accessible.selected: current
    contentItem: Column {
        Item {
            width: parent.width
            height: 16
            Text {
                anchors.left: parent.left
                anchors.right: place.left
                anchors.rightMargin: 6
                text: root.step.by
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.family: root.font.family
                font.pixelSize: 12
                font.weight: Font.Medium
                color: root.current ? root.ink : root.theme.contentSecondary
            }
            Text {
                id: place
                anchors.right: parent.right
                text: root.number
                font.family: root.font.family
                font.pixelSize: 12
                font.weight: Font.Medium
                color: root.current ? root.ink : root.theme.contentSecondary
            }
        }
        Text {
            width: parent.width
            height: 25
            verticalAlignment: Text.AlignVCenter
            text: root.step.title
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font.family: root.font.family
            font.pixelSize: 16
            font.weight: Font.DemiBold
            color: root.ink
        }
        Text {
            width: parent.width
            text: qsTr("gives %1").arg(root.step.gives)
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font.family: root.font.family
            font.pixelSize: 12
            color: root.ink
        }
    }
    background: Rectangle {
        radius: root.theme.radius
        color: root.current ? root.theme.currentContainer : root.hovered ? root.theme.surfaceContainer : root.theme.surfaceRaised
        border.width: 2
        border.color: root.current || root.passed ? root.theme.actionPrimary : root.theme.outlineSubtle
        Rectangle {
            anchors.fill: parent
            anchors.margins: -5
            visible: root.visualFocus
            radius: root.theme.radius + 5
            color: "transparent"
            border.width: 2
            border.color: root.theme.actionPrimary
        }
    }
}
