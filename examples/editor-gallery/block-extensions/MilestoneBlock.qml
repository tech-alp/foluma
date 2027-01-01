pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Foluma.Editor

ViewBlock {
    documentType: ""
    type: "foluma-milestone"
    title: qsTr("Milestone")

    view: Component {
        BlockExtensionView {
            id: card

            objectName: "milestoneCard"
            readonly property int separator: text.indexOf("\n")
            readonly property bool completed: text.slice(0, separator).trim() === "done"
            readonly property string label: text.slice(separator + 1)

            height: Math.max(48, contents.implicitHeight + 16)
            firstLineCenter: height / 2

            ViewCard {
                anchors.fill: parent
                theme: card.theme
            }

            RowLayout {
                id: contents
                anchors.fill: parent
                anchors.margins: 8
                spacing: 12

                Text {
                    text: card.label
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    color: card.theme.contentPrimary
                    font {
                        family: card.theme.fontFamily
                        pixelSize: 14
                        weight: Font.DemiBold
                    }
                    Layout.fillWidth: true
                    Layout.leftMargin: 4
                }

                ViewButton {
                    objectName: "milestoneToggle"
                    theme: card.theme
                    enabled: card.session?.editable ?? false
                    text: card.completed ? qsTr("Reopen") : qsTr("Mark done")
                    onClicked: card.replaceText((card.completed ? "pending" : "done") + "\n" + card.label, card.session.revision)
                }
            }
        }
    }
}
