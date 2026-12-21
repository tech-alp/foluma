pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Theme
import Qavsi.Material3.Style
import Qavsi.Icons.Material

ColumnLayout {
    id: message
    required property ViewerController controller
    required property Material3Theme theme
    property bool linked: false
    property bool editing: false
    required property var modelData
    required property int index
    property bool expanded: false
    readonly property bool queued: modelData.status === "queued"
    signal reveal
    signal reviewRequested
    readonly property var proposal: {
        const version = controller.review.version;
        return modelData.id ? controller.review.proposal(modelData.id) : {};
    }
    spacing: message.theme.spacingSmall
    Text {
        Layout.fillWidth: true
        objectName: "messageState_" + message.index
        text: message.modelData.fromAgent ? qsTr("Agent") : message.linked ? (message.queued ? qsTr("Selected block · Queued") : qsTr("Selected block")) : message.queued ? qsTr("Queued · Not sent") : qsTr("You")
        color: message.linked ? message.theme.primary : message.theme.surfaceVariantForeground
        font: message.theme.labelLarge
    }
    SK.Button {
        id: revealQuote
        objectName: "revealQuote_" + message.index
        Layout.fillWidth: true
        visible: !!message.modelData.anchor.quote
        SK.StyleVariation.variations: ["cardFilled"]
        contentItem: Text {
            text: message.modelData.anchor.quote || ""
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            font: message.theme.bodyMedium
            color: message.theme.surfaceForeground
        }
        background: Rectangle {
            radius: message.theme.listCardCardRadius
            color: revealQuote.pressed || revealQuote.hovered ? message.theme.surfaceContainerHighest : message.theme.surfaceContainerHigh
            border.width: revealQuote.activeFocus || message.linked ? message.theme.outlineWidth : 0
            border.color: revealQuote.activeFocus ? message.theme.primary : message.theme.outlineVariant
        }
        onClicked: message.reveal()
    }
    Text {
        Layout.fillWidth: true
        visible: !message.editing
        objectName: "conversationText_" + message.index
        text: message.modelData.comment
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        color: message.theme.surfaceForeground
    }
    Flickable {
        visible: message.queued && message.editing
        Layout.fillWidth: true
        Layout.preferredHeight: 88
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        SK.ScrollBar.vertical: SK.ScrollBar {}
        SK.TextArea.flickable: SK.TextArea {
            id: queuedEditor
            objectName: "queuedEditor_" + message.index
            Accessible.name: qsTr("Edit queued note")
            textFormat: TextEdit.PlainText
            wrapMode: TextEdit.Wrap
            SK.StyleVariation.variations: ["textAreaFilled"]
        }
    }
    Flow {
        Layout.fillWidth: true
        visible: message.queued
        spacing: message.theme.spacingUnit
        SK.Button {
            objectName: "editQueuedNote_" + message.index
            visible: !message.editing
            text: qsTr("Edit")
            SK.StyleVariation.variations: ["ghost"]
            onClicked: {
                queuedEditor.text = message.modelData.comment;
                message.editing = true;
                queuedEditor.forceActiveFocus();
            }
        }
        SK.Button {
            objectName: "saveQueuedNote_" + message.index
            visible: message.editing
            enabled: !!queuedEditor.text.trim()
            text: qsTr("Save")
            SK.StyleVariation.variations: ["filled"]
            onClicked: {
                if (message.controller.review.editQueuedNote(message.index, queuedEditor.text))
                    message.editing = false;
            }
        }
        SK.Button {
            objectName: "cancelQueuedEdit_" + message.index
            visible: message.editing
            text: qsTr("Cancel")
            SK.StyleVariation.variations: ["ghost"]
            onClicked: message.editing = false
        }
        SK.Button {
            id: sendQueuedNote_
            visible: !message.editing
            objectName: "sendQueuedNote_" + message.index
            icon.name: "material:send"
            SK.StyleVariation.variations: ["buttonSmall", "ghost"]
            contentItem: Material3ButtonContent {
                control: sendQueuedNote_
            }
            text: qsTr("Send note")

            onClicked: message.controller.review.sendQueuedNote(message.index)
        }
        SK.Button {
            id: removeQueuedNote_
            objectName: "removeQueuedNote_" + message.index
            icon.name: "material:close"
            SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
            contentItem: Material3ButtonContent {
                control: removeQueuedNote_
            }
            display: SK.Button.IconOnly
            visible: !message.editing
            Accessible.name: qsTr("Remove queued note")

            onClicked: message.controller.review.removeQueuedNote(message.index)
        }
    }
    Text {
        Layout.fillWidth: true
        visible: !message.modelData.id && (message.modelData.status === "waiting" || message.modelData.status === "stale")
        text: message.modelData.status === "waiting" ? qsTr("Waiting for agent") : qsTr("Plan changed; send a new note")
        color: message.theme.surfaceVariantForeground
        wrapMode: Text.Wrap
    }
    SK.Button {
        SK.StyleVariation.variations: ["buttonSmall", "outlined"]
        visible: !!message.modelData.id
        text: message.proposal.changes ? qsTr("Review %1 changes").arg(message.proposal.changes.length) : message.controller.review.agentEndpoint ? qsTr("View suggestion") : qsTr("View local demo suggestion")
        objectName: "viewConversationSuggestion_" + message.index
        onClicked: message.reviewRequested()
    }
    Text {
        visible: message.expanded && !!message.modelData.id && !message.proposal.changes
        Layout.fillWidth: true
        text: (message.proposal.before || "") + "\n→\n" + (message.proposal.after || "")
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        color: message.theme.surfaceVariantForeground
    }
    Repeater {
        model: message.expanded ? (message.proposal.changes || []) : []
        delegate: Text {
            required property var modelData
            Layout.fillWidth: true
            text: modelData.before + "\n→\n" + modelData.after
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: message.theme.surfaceVariantForeground
        }
    }
    RowLayout {
        visible: message.expanded && message.modelData.status === "pending"
        SK.Button {
            SK.StyleVariation.variations: ["buttonSmall", "filled"]
            objectName: message.proposal.changes ? "acceptProposal_" + message.index : "acceptProposal"
            text: qsTr("Accept")
            onClicked: message.controller.review.accept(message.modelData.id, message.modelData.anchor.taskId || "")
        }
        SK.Button {
            SK.StyleVariation.variations: ["buttonSmall", "ghost"]
            objectName: message.proposal.changes ? "rejectProposal_" + message.index : "rejectProposal"
            text: qsTr("Reject")
            onClicked: message.controller.review.reject(message.modelData.id)
        }
    }
}
