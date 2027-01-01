pragma ComponentBehavior: Bound
import QtQuick

Rectangle {
    id: scene

    required property int frame
    required property int fps
    readonly property real phase: Math.min(1, 0.4 + frame / Math.max(1, fps) * 0.6)

    color: "#101a16"

    Column {
        x: (scene.width - width) / 2
        y: (scene.height - height) / 2 + (1 - scene.phase) * 22
        opacity: scene.phase
        spacing: 12
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "Foluma × Qraft"
            color: "#ecf7ed"
            textFormat: Text.PlainText
            font.pixelSize: Math.round(scene.height * 0.11)
            font.weight: Font.DemiBold
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "FROM STORYBOARD TO FILM"
            color: "#a7e9c8"
            font.letterSpacing: 2
            textFormat: Text.PlainText
            font.pixelSize: Math.round(scene.height * 0.027)
        }
    }
}
