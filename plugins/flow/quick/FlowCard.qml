import QtQuick
import QtQuick.Controls.Basic as Controls

// One step on the map.
Controls.AbstractButton {
    id: root
    required property FlowPalette colors
    required property var step
    required property int number
    property bool current: false
    property bool passed: false
    readonly property color ink: current ? colors.activeCardText : colors.text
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
                color: root.current ? root.ink : root.colors.mutedText
            }
            Text {
                id: place
                anchors.right: parent.right
                text: root.number
                font.family: root.font.family
                font.pixelSize: 12
                font.weight: Font.Medium
                color: root.current ? root.ink : root.colors.mutedText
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
        radius: 12
        color: root.current ? root.colors.activeCard : root.hovered ? root.colors.hover : root.colors.card
        border.width: 2
        border.color: root.current || root.passed ? root.colors.active : root.colors.outline
        Rectangle {
            anchors.fill: parent
            anchors.margins: -5
            visible: root.visualFocus
            radius: 17
            color: "transparent"
            border.width: 2
            border.color: root.colors.active
        }
    }
}
