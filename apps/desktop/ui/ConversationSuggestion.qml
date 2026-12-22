pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Theme
import "changedlines.js" as ChangedLines

// An edit the agent suggests. Only an open one shows its lines; a closed one is a single row.
Rectangle {
    id: card
    required property ViewerController controller
    required property Material3Theme theme
    required property var message
    readonly property var proposal: {
        const version = controller.review.version;
        return message.id ? controller.review.proposal(message.id) : {};
    }
    readonly property bool open: message.status === "pending"
    // An agent answer lists the edits of several blocks; a single edit carries its own texts.
    readonly property bool batch: !!proposal.changes
    readonly property var edits: open ? (proposal.changes ?? [proposal]) : []
    implicitHeight: content.implicitHeight + 24
    radius: theme.radiusMedium
    color: theme.surfaceContainerHigh

    component Lines: RowLayout {
        id: lines
        property alias text: words.text
        required property string sign
        required property string meaning
        required property color ink
        visible: !!text
        spacing: 8
        Text {
            Layout.alignment: Qt.AlignTop
            Layout.preferredWidth: 10
            text: lines.sign
            font: card.theme.bodyMedium
            color: lines.ink
            Accessible.ignored: true
        }
        Text {
            id: words
            Layout.fillWidth: true
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            font: card.theme.bodyMedium
            color: lines.ink
            Accessible.name: lines.meaning.arg(text)
        }
    }

    ColumnLayout {
        id: content
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: 12
        spacing: card.theme.spacingSmall
        RowLayout {
            Layout.fillWidth: true
            spacing: card.theme.spacingSmall
            DesktopGlyph {
                visible: !card.open
                symbol: ({
                        accepted: "check_circle",
                        rejected: "cancel"
                    })[card.message.status] ?? "info"
                size: 18
                color: card.message.status === "accepted" ? card.theme.primary : card.theme.surfaceVariantForeground
            }
            Text {
                objectName: "suggestionState_" + card.message.row
                Layout.fillWidth: true
                text: ({
                        // Without an agent the app answers with a fixed example; say so.
                        pending: card.controller.review.agentEndpoint ? qsTr("Suggested edit") : qsTr("Example edit, no agent connected"),
                        accepted: qsTr("Edit accepted"),
                        rejected: qsTr("Edit rejected")
                    })[card.message.status] ?? qsTr("Edit out of date, the plan changed")
                wrapMode: Text.Wrap
                font: card.open ? card.theme.titleSmall : card.theme.bodyMedium
                color: card.theme.surfaceForeground
            }
        }
        Repeater {
            model: card.edits
            delegate: ColumnLayout {
                id: edit
                required property var modelData
                required property int index
                readonly property var changed: ChangedLines.between(modelData.before ?? "", modelData.after ?? "")
                Layout.fillWidth: true
                spacing: card.theme.spacingUnit
                Lines {
                    objectName: "removedLines_" + edit.index
                    Layout.fillWidth: true
                    sign: "−"
                    meaning: qsTr("Removed: %1")
                    ink: card.theme.error
                    text: edit.changed.removed
                }
                Lines {
                    objectName: "addedLines_" + edit.index
                    Layout.fillWidth: true
                    sign: "+"
                    meaning: qsTr("Added: %1")
                    ink: card.theme.primary
                    text: edit.changed.added
                }
            }
        }
        RowLayout {
            visible: card.open
            spacing: card.theme.spacingUnit
            SK.Button {
                objectName: card.batch ? "acceptProposal_" + card.message.row : "acceptProposal"
                SK.StyleVariation.variations: ["buttonExtraSmall", "filled"]
                text: qsTr("Accept")
                onClicked: card.controller.review.accept(card.message.id, card.message.anchor.taskId || "")
            }
            SK.Button {
                objectName: card.batch ? "rejectProposal_" + card.message.row : "rejectProposal"
                SK.StyleVariation.variations: ["buttonExtraSmall", "ghost"]
                text: qsTr("Reject")
                onClicked: card.controller.review.reject(card.message.id)
            }
        }
    }
}
