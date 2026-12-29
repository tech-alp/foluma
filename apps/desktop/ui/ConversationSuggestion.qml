pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import "changedwords.js" as ChangedWords

// An edit the agent suggests. Only an open one shows its words; a closed one is a single row.
ColumnLayout {
    id: card
    required property ViewerController controller
    required property DesktopTheme theme
    required property var message
    readonly property var proposal: {
        const version = controller.review.version;
        return message.id ? controller.review.proposal(message.id) : {};
    }
    readonly property bool open: message.status === "pending"
    // An agent answer lists the edits of several blocks; a single edit carries its own texts.
    readonly property bool batch: !!proposal.changes
    readonly property var edits: open ? (proposal.changes ?? [proposal]) : []
    signal reveal
    spacing: 0

    function withoutBlankEdges(text: string): string {
        return text.replace(/^(\s*\n)+|\s+$/g, "");
    }
    function colored(kind: string, text: string): string {
        const safe = text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/\n/g, "<br>");
        if (kind === "same")
            return safe;
        const [ink, fill] = kind === "added" ? [theme.accentTintForeground, theme.accentTint] : [theme.errorContainerForeground, theme.errorContainer];
        const words = `<span style="background-color:${fill};color:${ink}">${safe}</span>`;
        return kind === "removed" ? `<s>${words}</s>` : words;
    }

    Text {
        objectName: "suggestionExample"
        // Without an agent the app answers with a fixed example; say so.
        visible: card.open && !card.controller.review.agentEndpoint
        Layout.bottomMargin: 4
        text: qsTr("Example edit, no agent connected")
        font: card.theme.smallFont
        color: card.theme.surfaceVariantForeground
    }
    RowLayout {
        visible: !card.open
        spacing: 8
        DesktopGlyph {
            symbol: ({
                    accepted: "check",
                    rejected: "x"
                })[card.message.status] ?? "info"
            size: 16
            color: card.theme.surfaceVariantForeground
        }
        Text {
            objectName: "suggestionState_" + card.message.row
            Layout.fillWidth: true
            text: ({
                    pending: qsTr("Suggested edit"),
                    accepted: qsTr("Edit accepted"),
                    rejected: qsTr("Edit rejected")
                })[card.message.status] ?? qsTr("Edit out of date, the plan changed")
            wrapMode: Text.Wrap
            font: card.theme.uiFont
            color: card.theme.surfaceVariantForeground
        }
    }
    Repeater {
        model: card.edits
        delegate: ColumnLayout {
            id: edit
            required property var modelData
            required property int index
            readonly property string before: card.withoutBlankEdges(modelData.before ?? "")
            readonly property string after: card.withoutBlankEdges(modelData.after ?? "")
            Layout.fillWidth: true
            Layout.topMargin: index ? 12 : 0
            spacing: 4
            DesktopTool {
                Layout.leftMargin: -8
                Layout.maximumWidth: card.width + 8
                theme: card.theme
                trailing: "arrow-up-left"
                ink: card.theme.surfaceForeground
                text: {
                    const title = card.controller.model.task(edit.modelData.taskId ?? "").title;
                    if (edit.modelData.label && title)
                        return qsTr("%1 · %2").arg(edit.modelData.label).arg(title);
                    return title ?? qsTr("Suggested edit");
                }
                hint: qsTr("Show in the document")
                Accessible.name: qsTr("Show %1 in the document").arg(text)
                onClicked: card.reveal()
            }
            Text {
                objectName: "changedWords_" + edit.index
                readonly property var parts: ChangedWords.between(edit.before, edit.after)
                readonly property string added: parts.filter(part => part.kind === "added").map(part => part.text).join(" ")
                readonly property string removed: parts.filter(part => part.kind === "removed").map(part => part.text).join(" ")
                Layout.fillWidth: true
                text: "<p style=\"margin:0; line-height:130%\">" + parts.map(part => card.colored(part.kind, part.text)).join("") + "</p>"
                textFormat: Text.RichText
                wrapMode: Text.Wrap
                font: card.theme.chatFont
                color: card.theme.bodyForeground
                Accessible.name: [removed ? qsTr("Removed: %1").arg(removed) : "", added ? qsTr("Added: %1").arg(added) : ""].filter(part => part).join(". ")
            }
        }
    }
    RowLayout {
        visible: card.open
        Layout.topMargin: 14
        spacing: 6
        DesktopButton {
            objectName: card.batch ? "acceptProposal_" + card.message.row : "acceptProposal"
            key: true
            text: qsTr("Accept")
            onClicked: card.controller.review.accept(card.message.id, card.message.anchor.taskId || "")
        }
        DesktopButton {
            objectName: card.batch ? "rejectProposal_" + card.message.row : "rejectProposal"
            text: qsTr("Reject")
            onClicked: card.controller.review.reject(card.message.id)
        }
    }
}
