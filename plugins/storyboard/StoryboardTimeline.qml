pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Foluma.Editor

ColumnLayout {
    id: timeline

    required property StoryboardModel storyboard
    required property ViewTheme theme
    signal select(string id)
    objectName: "storyTimeline"

    spacing: 10

    Text {
        text: timeline.storyboard.frames > 0 ? qsTr("%1 frames · %2 fps").arg(timeline.storyboard.frames).arg(timeline.storyboard.fps) : qsTr("Connect the graph to see its timeline")
        color: timeline.theme.contentPrimary
        font.family: timeline.theme.fontFamily
        font.pixelSize: 14
        font.weight: Font.DemiBold
    }
    Row {
        id: strip
        Layout.fillWidth: true
        visible: timeline.storyboard.frames > 0
        spacing: 2
        Repeater {
            model: timeline.storyboard.timeline
            Rectangle {
                required property var modelData
                width: Math.max(1, (strip.width - (timeline.storyboard.timeline.length - 1) * strip.spacing) * modelData.frames / Math.max(1, timeline.storyboard.frames))
                height: 30
                radius: timeline.theme.radiusExtraSmall
                color: modelData.isTransition ? timeline.theme.selectionContainer : timeline.theme.surfaceRaised
                Accessible.ignored: true
            }
        }
    }
    Repeater {
        model: timeline.storyboard.timeline
        RowLayout {
            required property var modelData
            Layout.fillWidth: true
            ViewButton {
                theme: timeline.theme
                role: ViewButton.Quiet
                text: modelData.title
                onClicked: timeline.select(modelData.id)
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                text: qsTr("%1–%2 · %3 frames").arg(modelData.start).arg(modelData.start + modelData.frames - 1).arg(modelData.frames)
                color: timeline.theme.contentSecondary
                font.family: timeline.theme.codeFamily
                font.pixelSize: 11
            }
        }
    }
    Item {
        Layout.fillHeight: true
    }
}
