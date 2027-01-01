pragma ComponentBehavior: Bound
import QtQuick

Rectangle {
    id: scene

    required property int frame
    required property int fps

    color: "#d8ede4"

    Rectangle {
        id: sheet
        width: scene.width * 0.76
        height: scene.height * 0.65
        anchors.centerIn: parent
        radius: scene.height * 0.035
        color: "#fcfdfc"
        border.color: "#ccded4"

        Column {
            x: sheet.width * 0.09
            y: sheet.height * 0.20
            spacing: sheet.height * 0.065

            Text {
                color: "#1d3d30"
                font.pixelSize: Math.round(scene.height * 0.074)
                font.weight: Font.DemiBold
                text: "Shape the story."
                textFormat: Text.PlainText
            }
            Text {
                color: "#456552"
                font.pixelSize: Math.round(scene.height * 0.035)
                text: "Choose a shot. Change a duration. Connect the pieces."
                textFormat: Text.PlainText
            }
            Row {
                spacing: sheet.width * 0.022
                Repeater {
                    model: 3
                    Rectangle {
                        required property int index
                        readonly property bool current: Math.floor(scene.frame / Math.max(1, scene.fps)) % 3 === index
                        width: sheet.width * 0.235
                        height: sheet.height * 0.14
                        radius: height / 5
                        color: current ? "#cae8d8" : "#eef4ef"
                        Text {
                            anchors.centerIn: parent
                            text: ["01  OPEN", "02  EDIT", "03  RENDER"][parent.index]
                            color: "#24533b"
                            font.pixelSize: Math.round(scene.height * 0.025)
                            font.weight: Font.DemiBold
                        }
                    }
                }
            }
        }
    }
}
