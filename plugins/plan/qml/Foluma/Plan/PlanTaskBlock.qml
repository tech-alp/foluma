pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

Column {
    id: block
    required property int index
    required property string taskId
    required property string title
    required property string description
    required property string note
    required property color foreground
    required property color muted
    required property color accent
    required property color ruleColor
    required property font headingFont
    required property font markerFont
    required property Component passageComponent
    property Component grip
    property bool dropTarget: false
    readonly property bool hovered: pointer.hovered
    HoverHandler {
        id: pointer
    }
    property bool current: false
    property int linkedNotes: 0
    readonly property alias passage: body.item
    spacing: 12

    Rectangle {
        width: block.width
        height: 1
        color: block.dropTarget ? block.accent : block.ruleColor
    }
    RowLayout {
        width: block.width
        spacing: 12
        Text {
            objectName: "planSectionNumber_" + block.taskId
            Layout.preferredWidth: 68
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: 6
            text: String(block.index + 1).padStart(2, "0")
            font: block.markerFont
            color: block.current ? block.accent : block.muted
        }
        Text {
            Layout.fillWidth: true
            text: block.title
            textFormat: Text.PlainText
            color: block.foreground
            font: block.headingFont
            wrapMode: Text.Wrap
        }
    }
    Item {
        width: block.width
        height: Math.max(body.implicitHeight, block.grip ? 24 : 0)
        Loader {
            id: body
            x: 80
            width: Math.max(0, block.width - x)
            sourceComponent: block.passageComponent
        }
        Loader {
            z: 1
            active: !!block.grip
            sourceComponent: block.grip
        }
    }
    RowLayout {
        x: 80
        width: Math.max(0, block.width - x)
        visible: !!block.note || block.linkedNotes > 0
        Text {
            visible: !!block.note
            Layout.fillWidth: true
            text: block.note
            textFormat: Text.PlainText
            color: block.accent
            wrapMode: Text.Wrap
        }
        Item {
            Layout.fillWidth: true
            visible: !block.note
        }
        Text {
            visible: block.linkedNotes > 0
            text: qsTr("%n note(s)", "", block.linkedNotes)
            font: block.markerFont
            color: block.accent
        }
    }
}
