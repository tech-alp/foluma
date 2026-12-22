pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import Qavsi.Icons.Material
import Qavsi.Material3.Theme

Rectangle {
    id: panel
    required property ViewerController controller
    required property Material3Theme theme
    property var activeBlock: ({})
    property var revealedAnchor: null
    // Block ids live for the whole session, so a note stays linked to its block after edits.
    function matches(anchor: var): bool {
        if (!anchor.blockId || !anchor.quote)
            return false;
        if (revealedAnchor && anchor.blockId === revealedAnchor.blockId && anchor.start === revealedAnchor.start && anchor.end === revealedAnchor.end)
            return true;
        return anchor.blockId === activeBlock.blockId;
    }
    onActiveBlockChanged: if (visible) {
        const first = messages.findIndex(item => matches(item.anchor));
        if (first >= 0)
            Qt.callLater(history.positionViewAtIndex, first, ListView.Contain);
    }
    readonly property ReviewController review: controller.review
    readonly property var messages: review.messages
    readonly property var quote: review.anchor
    readonly property bool stale: !!quote.quote && quote.revision !== String(controller.model.revision)
    readonly property int margin: width > 500 ? theme.spacingLarge : theme.spacingMedium
    property string requestId: ""
    property bool connectionCopied: false
    signal closeRequested
    signal revealQuote(var anchor)
    color: panel.theme.surfaceContainerLow
    radius: panel.theme.radiusMedium

    function addNote(anchor: var): void {
        if (review.addNote(anchor))
            composer.forceActiveFocus();
    }
    function showLatest(): void {
        Qt.callLater(history.positionViewAtEnd);
    }
    function send(): void {
        if (!review.sendMessage())
            return;
        requestId = messages[messages.length - 1].id;
        composer.forceActiveFocus();
        Qt.callLater(history.positionViewAtEnd);
    }
    onReviewChanged: {
        requestId = "";
        connectionCopied = false;
        showLatest();
    }
    onMessagesChanged: {
        if (!messages.length) {
            requestId = "";
            return;
        }
        const last = messages[messages.length - 1];
        if (last.fromAgent && last.status !== "waiting")
            showLatest();
    }

    // Sit in the window's draggable title band.
    readonly property list<Item> titleControls: [sessionButton, closeConversation]
    SK.Menu {
        id: sessionMenu
        width: 240
        Instantiator {
            model: panel.controller.agentSessions
            delegate: SK.MenuItem {
                id: session
                required property int index
                required property string modelData
                readonly property bool active: panel.controller.activeAgentSession === index
                objectName: "agentSession_" + index
                text: modelData
                icon.name: active ? "material:check" : "material:chat"
                icon.color: active ? panel.theme.primary : panel.theme.surfaceVariantForeground
                Accessible.checkable: true
                Accessible.checked: active
                contentItem: Material3MenuItemContent {
                    control: session
                }
                onTriggered: panel.controller.selectAgentSession(index)
            }
            onObjectAdded: (index, item) => sessionMenu.insertItem(index, item as SK.MenuItem)
            onObjectRemoved: (index, item) => sessionMenu.removeItem(item as SK.MenuItem)
        }
        SK.MenuSeparator {}
        SK.MenuItem {
            id: addSession
            objectName: "addAgentSession"
            text: qsTr("New agent session")
            icon.name: "material:add"
            icon.color: panel.theme.surfaceVariantForeground
            contentItem: Material3MenuItemContent {
                control: addSession
            }
            onTriggered: panel.controller.addAgentSession()
        }
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: panel.margin
        anchors.rightMargin: panel.margin
        anchors.bottomMargin: panel.margin
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 48
            spacing: panel.theme.spacingSmall
            SK.Button {
                id: sessionButton
                objectName: "agentSessions"
                Layout.leftMargin: -8
                enabled: !!panel.controller.path
                text: panel.controller.agentSessions[panel.controller.activeAgentSession]
                Accessible.name: qsTr("Agent session: %1").arg(text)
                SK.StyleVariation.variations: ["buttonSmall", "ghost"]
                leftPadding: 8
                rightPadding: 8
                contentItem: RowLayout {
                    spacing: panel.theme.spacingSmall
                    DesktopGlyph {
                        symbol: "chat"
                        size: 20
                        color: panel.theme.primary
                    }
                    Text {
                        text: sessionButton.text
                        font: panel.theme.titleMedium
                        color: panel.theme.surfaceForeground
                    }
                    DesktopGlyph {
                        symbol: "expand_more"
                        size: 18
                        color: panel.theme.surfaceVariantForeground
                    }
                }
                onClicked: sessionMenu.popup(sessionButton, 0, height)
            }
            Item {
                Layout.fillWidth: true
            }
            SK.Button {
                id: closeConversation
                objectName: "closeConversation"
                icon.name: "material:close"
                SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
                contentItem: Material3ButtonContent {
                    control: closeConversation
                }
                display: SK.Button.IconOnly

                Accessible.name: qsTr("Close conversation")
                onClicked: panel.closeRequested()
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: panel.theme.spacingSmall
            Text {
                objectName: "agentConnectionStatus"
                Layout.fillWidth: true
                text: panel.review.agentReady ? qsTr("Agent ready") : panel.review.agentBusy ? qsTr("Waiting for agent") : qsTr("Agent not connected")
                font: panel.theme.bodyMedium
                color: panel.review.agentReady ? panel.theme.primary : panel.theme.surfaceVariantForeground
                elide: Text.ElideRight
            }
            SK.Button {
                id: connectAgent
                objectName: "copyAgentConnection"
                text: panel.connectionCopied ? qsTr("Copied") : qsTr("Copy agent setup")
                Accessible.name: qsTr("Copy instructions for the agent")
                contentItem: Material3ButtonContent {
                    control: connectAgent
                }
                onClicked: {
                    if (panel.review.copyAgentConnection()) {
                        panel.connectionCopied = true;
                        copiedTimer.restart();
                    }
                }
            }
            Timer {
                id: copiedTimer
                interval: 2500
                onTriggered: panel.connectionCopied = false
            }
        }
        ListView {
            id: history
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: panel.theme.spacingMedium
            Layout.bottomMargin: panel.theme.spacingMedium
            clip: true
            spacing: panel.theme.spacingLarge
            boundsBehavior: Flickable.StopAtBounds
            SK.ScrollBar.vertical: SK.ScrollBar {}
            model: panel.messages
            delegate: ConversationMessage {
                id: row
                width: history.width - 8
                controller: panel.controller
                theme: panel.theme
                linked: panel.matches(modelData.anchor)
                expanded: !!modelData.id && modelData.id === panel.requestId
                onReveal: panel.revealQuote(row.modelData.anchor)
                onReviewRequested: {
                    panel.requestId = row.modelData.id;
                    Qt.callLater(history.positionViewAtIndex, row.index, ListView.Contain);
                }
            }
            Column {
                anchors.centerIn: parent
                width: Math.min(history.width - 32, 340)
                visible: history.count === 0
                spacing: panel.theme.spacingSmall
                DesktopGlyph {
                    anchors.horizontalCenter: parent.horizontalCenter
                    symbol: "forum"
                    size: 38
                    color: panel.theme.primary
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("No messages yet")
                    color: panel.theme.surfaceForeground
                    font: panel.theme.titleMedium
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("Write a message below, or right-click a passage to queue a note.")
                    color: panel.theme.surfaceVariantForeground
                    font: panel.theme.bodyMedium
                    lineHeight: 1.25
                    wrapMode: Text.Wrap
                }
            }
        }
        Text {
            Layout.fillWidth: true
            Layout.bottomMargin: 10
            visible: !!text
            text: panel.stale ? qsTr("The document changed. Remove this quote to continue.") : panel.review.conversationError
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: panel.theme.error
            font: panel.theme.bodyMedium
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: draft.implicitHeight + panel.theme.spacingSmall * 2
            color: panel.theme.surfaceContainer
            radius: panel.theme.radiusLarge
            ColumnLayout {
                id: draft
                anchors.fill: parent
                anchors.margins: panel.theme.spacingSmall
                spacing: panel.theme.spacingSmall
                RowLayout {
                    Layout.fillWidth: true
                    visible: !!panel.quote.quote
                    spacing: panel.theme.spacingSmall
                    Rectangle {
                        implicitWidth: 3
                        Layout.fillHeight: true
                        color: panel.theme.primary
                        radius: 1
                    }
                    Text {
                        objectName: "draftQuote"
                        Layout.fillWidth: true
                        text: panel.quote.quote || ""
                        textFormat: Text.PlainText
                        font: panel.theme.bodyMedium
                        color: panel.theme.surfaceForeground
                        maximumLineCount: 3
                        elide: Text.ElideRight
                        wrapMode: Text.Wrap
                    }
                    SK.Button {
                        id: removeQuote
                        objectName: "removeQuote"
                        icon.name: "material:close"
                        SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
                        contentItem: Material3ButtonContent {
                            control: removeQuote
                        }
                        display: SK.Button.IconOnly

                        Accessible.name: qsTr("Remove quote")
                        onClicked: {
                            panel.review.removeQuote();
                            composer.forceActiveFocus();
                        }
                    }
                }
                Flickable {
                    Layout.fillWidth: true
                    Layout.preferredHeight: panel.height > 700 ? 92 : 64
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    SK.ScrollBar.vertical: SK.ScrollBar {}
                    SK.TextArea.flickable: SK.TextArea {
                        id: composer
                        objectName: "conversationComposer"
                        Accessible.name: qsTr("Conversation message")
                        placeholderText: panel.quote.quote ? qsTr("Add a note about this passage…") : qsTr("Write a message…")
                        SK.StyleVariation.variations: ["textAreaFilled"]
                        text: panel.review.conversationDraft
                        textFormat: TextEdit.PlainText
                        wrapMode: TextEdit.Wrap
                        onTextChanged: if (activeFocus)
                            panel.review.conversationDraft = text
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 4
                    Text {
                        Layout.fillWidth: true
                        text: panel.review.agentEndpoint ? qsTr("Local agent • %1").arg(panel.review.agentEndpoint) : qsTr("Local demo\nSession only")
                        elide: Text.ElideRight
                        ToolTip.visible: endpointHover.hovered && !!panel.review.agentEndpoint
                        ToolTip.text: panel.review.agentEndpoint
                        HoverHandler {
                            id: endpointHover
                        }
                        color: panel.theme.surfaceVariantForeground
                        font: panel.theme.labelMedium
                        lineHeight: 1.16
                    }
                    SK.Button {
                        id: sendToAgent
                        objectName: "sendToAgent"
                        icon.name: "material:send"
                        SK.StyleVariation.variations: ["buttonSmall", "filled"]
                        contentItem: Material3ButtonContent {
                            control: sendToAgent
                        }

                        text: qsTr("Send to Agent")
                        display: panel.width >= 390 ? SK.Button.TextBesideIcon : SK.Button.IconOnly
                        Accessible.name: qsTr("Send to Agent")

                        enabled: !panel.stale && (!!composer.text.trim() || (!!panel.review.agentEndpoint && panel.messages.some(row => row.status === "queued")))
                        onClicked: panel.send()
                    }
                }
            }
        }
    }
}
