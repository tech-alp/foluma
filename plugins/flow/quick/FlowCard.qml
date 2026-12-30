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
    // The user is moving this step.
    property bool lifted: false
    // The agent wants to change this step.
    property bool suggested: false
    property int commentCount: 0
    property bool commentsAvailable: false
    readonly property bool commentPressed: comments.pressed
    signal commentsRequested(point scenePoint)
    readonly property color ink: current ? theme.currentContent : theme.contentPrimary
    leftPadding: 10
    rightPadding: 10
    Accessible.name: qsTr("Step %1, %2, by %3, gives %4").arg(number).arg(step.title).arg(step.by).arg(step.gives) + (suggested ? ", " + qsTr("Suggested") : "")
    Accessible.selected: current
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    contentItem: Item {
        Rectangle {
            id: mark
            readonly property bool lit: root.current || root.passed
            width: 24
            height: 24
            radius: 12
            anchors.verticalCenter: parent.verticalCenter
            color: lit ? root.theme.actionPrimary : root.theme.surfaceRaised
            Text {
                anchors.centerIn: parent
                text: root.number
                font.family: root.font.family
                font.pixelSize: 12
                font.weight: Font.DemiBold
                color: mark.lit ? root.theme.actionForeground : root.theme.contentBody
            }
        }
        Column {
            anchors.left: mark.right
            anchors.leftMargin: 8
            anchors.right: parent.right
            anchors.rightMargin: root.commentsAvailable ? comments.width + 4 : 0
            anchors.verticalCenter: parent.verticalCenter
            Text {
                width: parent.width
                height: 20
                verticalAlignment: Text.AlignVCenter
                text: root.step.title
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.family: root.font.family
                font.pixelSize: 14
                font.weight: Font.DemiBold
                color: root.ink
            }
            Text {
                width: parent.width
                height: 16
                verticalAlignment: Text.AlignVCenter
                text: qsTr("%1, gives %2").arg(root.step.by).arg(root.step.gives)
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.family: root.font.family
                font.pixelSize: 12
                color: root.current ? root.ink : root.theme.contentSecondary
            }
        }
    }
    ViewCommentButton {
        id: comments
        objectName: "flowComment_" + root.step.id
        theme: root.theme
        count: root.commentCount
        visible: root.commentsAvailable
        opacity: count || root.hovered || hovered || visualFocus ? 1 : 0
        anchors {
            right: parent.right
            rightMargin: root.rightPadding
            verticalCenter: parent.verticalCenter
        }
        Accessible.name: qsTr("%1: %2").arg(root.step.title).arg(comments.hint)
        onClicked: root.commentsRequested(mapToItem(null, 0, height))
    }
    background: Rectangle {
        radius: root.theme.radius
        color: root.current ? root.theme.currentContainer : root.theme.surfaceCanvas
        border.width: root.current || root.lifted ? 2 : root.hovered ? 1.5 : 0
        border.color: root.current || root.lifted ? root.theme.actionPrimary : root.theme.connector
        Rectangle {
            objectName: "flowSuggested_" + root.step.id
            visible: root.suggested
            anchors.right: parent.right
            anchors.rightMargin: 12
            y: -height / 2
            width: tag.implicitWidth + 16
            height: 20
            radius: root.theme.radiusExtraSmall
            color: root.theme.actionPrimary
            Text {
                id: tag
                anchors.centerIn: parent
                text: qsTr("Suggested")
                font.family: root.font.family
                font.pixelSize: 12
                font.weight: Font.DemiBold
                color: root.theme.actionForeground
            }
        }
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
