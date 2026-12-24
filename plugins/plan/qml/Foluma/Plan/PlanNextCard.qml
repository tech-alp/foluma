import QtQuick
import QtQuick.Controls.Basic as Controls
import Foluma.Editor

// One task on the map: its status, its name and what it waits for or unlocks.
Controls.AbstractButton {
    id: root
    required property ViewTheme theme
    // An entry of PlanNextView.tasks.
    required property var task
    property bool selected: false
    // Another task is selected and this one is not on its way.
    property bool dimmed: false
    readonly property color ink: selected ? theme.selectionContent : task.ready ? theme.currentContent : task.status === "doing" ? theme.contentPrimary : theme.contentSecondary
    readonly property string note: {
        if (task.status === "done")
            return qsTr("Done");
        if (task.status === "doing")
            return qsTr("In progress");
        if (task.waits.length)
            return qsTr("Waits for %n task(s)", "", task.waits.length);
        return task.unlocks ? qsTr("Ready, unlocks %1").arg(task.unlocks) : qsTr("Ready");
    }
    signal navigate(int dx, int dy)

    objectName: "planNext_" + task.id
    leftPadding: 12
    rightPadding: 12
    font.family: theme.fontFamily
    opacity: dimmed ? 0.3 : 1
    Accessible.name: task.title + ", " + note
    Accessible.selected: selected
    Keys.onUpPressed: navigate(0, -1)
    Keys.onDownPressed: navigate(0, 1)
    Keys.onLeftPressed: navigate(-1, 0)
    Keys.onRightPressed: navigate(1, 0)
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
    contentItem: Item {
        // The label of a Basic button tints the icon.
        Controls.Button {
            id: mark
            width: 20
            height: 20
            anchors.verticalCenter: parent.verticalCenter
            focusPolicy: Qt.NoFocus
            enabled: false
            padding: 0
            display: Controls.AbstractButton.IconOnly
            icon.source: Qt.resolvedUrl("icons/" + (root.task.status === "done" ? "check-circle-fill" : root.task.status === "doing" ? "circle-half-fill" : "circle") + ".svg")
            icon.width: 20
            icon.height: 20
            icon.color: root.ink
            background: null
            Accessible.ignored: true
        }
        Column {
            anchors.left: mark.right
            anchors.leftMargin: 10
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            Text {
                width: parent.width
                height: 20
                verticalAlignment: Text.AlignVCenter
                text: root.task.title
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
                text: root.note
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.family: root.font.family
                font.pixelSize: 12
                color: root.selected || root.task.ready ? root.ink : root.theme.contentSecondary
            }
        }
    }
    background: Rectangle {
        radius: root.theme.radius
        color: root.selected ? root.theme.selectionContainer : root.task.ready ? root.theme.currentContainer : root.task.status === "doing" ? root.theme.surfaceRaised : root.theme.surfaceCanvas
        border.width: root.selected ? 2 : root.task.ready || root.hovered ? 1.5 : 0
        border.color: root.selected || root.task.ready ? root.theme.actionPrimary : root.theme.connector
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
