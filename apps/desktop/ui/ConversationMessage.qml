pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qavsi.Material3.Theme

// A sent message or an answer: the user's words on the right, the agent's on the left,
// and below them the edit that the agent suggests.
ColumnLayout {
    id: message
    required property ViewerController controller
    required property Material3Theme theme
    required property var modelData
    property bool linked: false
    readonly property int row: modelData.row
    readonly property bool fromAgent: modelData.fromAgent
    signal reveal
    spacing: message.theme.spacingSmall
    Rectangle {
        id: bubble
        readonly property int inset: message.fromAgent ? 0 : 14
        readonly property int limit: message.fromAgent ? message.width : message.width * 0.85
        visible: !!message.modelData.comment || quote.visible
        Layout.alignment: message.fromAgent ? Qt.AlignLeft : Qt.AlignRight
        Layout.preferredWidth: Math.min(limit, Math.ceil(Math.max(words.implicitWidth, quote.visible ? quote.implicitWidth : 0, place.visible ? place.implicitWidth : 0)) + inset * 2)
        Layout.preferredHeight: content.implicitHeight + (message.fromAgent ? 0 : 20)
        radius: message.theme.radiusLarge
        bottomRightRadius: 4
        color: message.fromAgent ? "transparent" : message.theme.secondaryContainer
        ColumnLayout {
            id: content
            x: bubble.inset
            y: message.fromAgent ? 0 : 10
            width: bubble.width - bubble.inset * 2
            spacing: 6
            Text {
                id: place
                objectName: "messageState_" + message.row
                visible: message.linked
                text: message.linked ? qsTr("Selected block") : ""
                font: message.theme.labelMedium
                color: words.color
            }
            ConversationQuote {
                id: quote
                objectName: "revealQuote_" + message.row
                Layout.fillWidth: true
                visible: !!text
                theme: message.theme
                ink: words.color
                text: message.modelData.anchor.quote || ""
                onClicked: message.reveal()
            }
            Text {
                id: words
                objectName: "conversationText_" + message.row
                Layout.fillWidth: true
                visible: !!text
                text: message.modelData.comment
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font: message.theme.bodyMedium
                color: message.fromAgent ? message.theme.surfaceForeground : message.theme.secondaryContainerForeground
                Accessible.name: (message.fromAgent ? qsTr("Agent: %1") : qsTr("You: %1")).arg(text)
            }
        }
    }
    Text {
        Layout.alignment: Qt.AlignRight
        visible: !message.modelData.id && !!text
        text: ({
                waiting: qsTr("Waiting for agent"),
                stale: qsTr("Plan changed; send a new note")
            })[message.modelData.status] ?? ""
        font: message.theme.labelMedium
        color: message.theme.surfaceVariantForeground
    }
    ConversationSuggestion {
        Layout.fillWidth: true
        visible: !!message.modelData.id
        controller: message.controller
        theme: message.theme
        message: message.modelData
    }
}
