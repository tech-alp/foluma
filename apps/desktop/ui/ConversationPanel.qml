pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import "icons.js" as Icons

Rectangle {
    id: panel
    required property ViewerController controller
    required property DesktopTheme theme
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
        const first = sent.findIndex(item => matches(item.anchor));
        if (first >= 0)
            Qt.callLater(history.positionViewAtIndex, first, ListView.Contain);
    }
    readonly property ReviewController review: controller.review
    readonly property var messages: review.messages
    // Each entry keeps its row in the review, because notes are edited and removed by row.
    readonly property var rows: messages.map((message, row) => Object.assign({}, message, {
            row
        }))
    readonly property var sent: rows.filter(message => message.status !== "queued")
    readonly property var queued: rows.filter(message => message.status === "queued")
    readonly property bool connected: review.agentReady || review.agentBusy
    readonly property var quote: review.anchor
    readonly property bool stale: !!quote.quote && quote.revision !== String(controller.model.revision)
    readonly property int margin: width > 500 ? theme.spacingLarge : theme.spacingMedium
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
    function copySetup(): void {
        if (!review.copyAgentConnection())
            return;
        connectionCopied = true;
        copiedTimer.restart();
    }
    Timer {
        id: copiedTimer
        interval: 2500
        onTriggered: panel.connectionCopied = false
    }
    function send(): void {
        if (!review.sendMessage())
            return;
        composer.forceActiveFocus();
        Qt.callLater(history.positionViewAtEnd);
    }
    onReviewChanged: {
        connectionCopied = false;
        showLatest();
    }
    onMessagesChanged: {
        if (!messages.length)
            return;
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
                icon.name: active ? Icons.source("check") : Icons.source("chat-circle")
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
            id: copySetup
            objectName: "copyAgentSetup"
            text: qsTr("Copy agent setup")
            icon.name: Icons.source("copy")
            icon.color: panel.theme.surfaceVariantForeground
            contentItem: Material3MenuItemContent {
                control: copySetup
            }
            onTriggered: panel.copySetup()
        }
        SK.MenuItem {
            id: addSession
            objectName: "addAgentSession"
            text: qsTr("New agent session")
            icon.name: Icons.source("plus")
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
                        symbol: "chat-circle"
                        size: 20
                        color: panel.theme.primary
                    }
                    Text {
                        text: sessionButton.text
                        font: panel.theme.chatStrongFont
                        color: panel.theme.surfaceForeground
                    }
                    DesktopGlyph {
                        symbol: "caret-down"
                        size: 18
                        color: panel.theme.surfaceVariantForeground
                    }
                }
                onClicked: sessionMenu.popup(sessionButton, 0, height + connection.height)
            }
            Item {
                Layout.fillWidth: true
            }
            SK.Button {
                id: closeConversation
                objectName: "closeConversation"
                icon.name: Icons.source("x")
                SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
                contentItem: Material3ButtonContent {
                    control: closeConversation
                }
                display: SK.Button.IconOnly

                Accessible.name: qsTr("Close conversation")
                onClicked: panel.closeRequested()
            }
        }
        Text {
            id: connection
            objectName: "agentConnectionStatus"
            Layout.fillWidth: true
            Layout.topMargin: -8
            // Starts below the session name.
            Layout.leftMargin: 28
            text: panel.connectionCopied ? qsTr("Setup copied, paste it into your agent") : panel.review.agentReady ? qsTr("Ready") : panel.review.agentBusy ? qsTr("Waiting for agent") : qsTr("Not connected")
            font: panel.theme.smallFont
            color: panel.review.agentReady ? panel.theme.primary : panel.theme.surfaceVariantForeground
            elide: Text.ElideRight
            ToolTip.visible: endpointHover.hovered && !!panel.review.agentEndpoint
            ToolTip.text: panel.review.agentEndpoint
            HoverHandler {
                id: endpointHover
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
            model: panel.sent
            delegate: ConversationMessage {
                id: row
                width: history.width - 8
                controller: panel.controller
                theme: panel.theme
                linked: panel.matches(modelData.anchor)
                onReveal: panel.revealQuote(row.modelData.anchor)
            }
            Column {
                anchors.centerIn: parent
                width: Math.min(history.width - 32, 340)
                visible: history.count === 0
                spacing: panel.theme.spacingSmall
                DesktopGlyph {
                    anchors.horizontalCenter: parent.horizontalCenter
                    symbol: "chats-circle"
                    size: 38
                    color: panel.theme.primary
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: panel.connected ? qsTr("No messages yet") : qsTr("Connect an agent")
                    color: panel.theme.surfaceForeground
                    font: panel.theme.chatStrongFont
                }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: panel.connected ? qsTr("Write a message below, or right-click a passage to queue a note.") : qsTr("Copy the setup and paste it into your agent. It then receives your notes and proposes edits.")
                    color: panel.theme.surfaceVariantForeground
                    font: panel.theme.chatFont
                    lineHeight: 1.25
                    wrapMode: Text.Wrap
                }
                SK.Button {
                    id: connectAgent
                    objectName: "copyAgentConnection"
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: !panel.connected
                    text: panel.connectionCopied ? qsTr("Copied") : qsTr("Copy agent setup")
                    contentItem: Material3ButtonContent {
                        control: connectAgent
                    }
                    onClicked: panel.copySetup()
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
            font: panel.theme.chatFont
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.bottomMargin: panel.theme.spacingSmall
            visible: panel.queued.length > 0
            implicitHeight: queue.implicitHeight + panel.theme.spacingSmall * 2
            color: panel.theme.surfaceContainerHigh
            radius: panel.theme.radiusMedium
            ColumnLayout {
                id: queue
                anchors.fill: parent
                anchors.margins: panel.theme.spacingSmall
                spacing: panel.theme.spacingSmall
                RowLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: panel.theme.spacingUnit
                    Text {
                        Layout.fillWidth: true
                        text: panel.queued.length === 1 ? qsTr("1 note to send") : qsTr("%1 notes to send").arg(panel.queued.length)
                        font: panel.theme.chatStrongFont
                        color: panel.theme.surfaceForeground
                    }
                    SK.Button {
                        objectName: "sendQueuedNotes"
                        text: panel.queued.length === 1 ? qsTr("Send") : qsTr("Send all")
                        SK.StyleVariation.variations: ["buttonExtraSmall", "filled"]
                        onClicked: if (panel.review.sendQueuedNotes())
                            panel.showLatest()
                    }
                }
                Flickable {
                    Layout.fillWidth: true
                    Layout.leftMargin: panel.theme.spacingUnit
                    // A long queue scrolls, so the conversation stays visible above it.
                    Layout.preferredHeight: Math.min(notes.implicitHeight, panel.height * 0.3)
                    contentHeight: notes.implicitHeight
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    SK.ScrollBar.vertical: SK.ScrollBar {}
                    ColumnLayout {
                        id: notes
                        width: parent.width
                        spacing: panel.theme.spacingMedium
                        Repeater {
                            // A count keeps the rows, and a note being edited, when a message arrives.
                            model: panel.queued.length
                            delegate: ConversationNote {
                                id: note
                                required property int index
                                Layout.fillWidth: true
                                review: panel.review
                                theme: panel.theme
                                message: panel.queued[index] ?? ({
                                        row: -1,
                                        comment: "",
                                        anchor: {}
                                    })
                                linked: panel.matches(message.anchor)
                                onReveal: panel.revealQuote(note.message.anchor)
                            }
                        }
                    }
                }
            }
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: draft.implicitHeight + panel.theme.spacingSmall * 2
            color: panel.theme.surfaceContainerHigh
            radius: panel.theme.radiusLarge
            border.width: composer.activeFocus ? 1 : 0
            border.color: panel.theme.primary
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
                        font: panel.theme.chatFont
                        color: panel.theme.surfaceForeground
                        maximumLineCount: 3
                        elide: Text.ElideRight
                        wrapMode: Text.Wrap
                    }
                    SK.Button {
                        id: removeQuote
                        objectName: "removeQuote"
                        icon.name: Icons.source("x")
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
                RowLayout {
                    Layout.fillWidth: true
                    spacing: panel.theme.spacingUnit
                    Flickable {
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(composer.implicitHeight, panel.height > 700 ? 160 : 92)
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        SK.ScrollBar.vertical: SK.ScrollBar {}
                        SK.TextArea.flickable: SK.TextArea {
                            id: composer
                            objectName: "conversationComposer"
                            Accessible.name: qsTr("Conversation message")
                            placeholderText: panel.quote.quote ? qsTr("Add a note about this passage…") : qsTr("Write a message…")
                            SK.StyleVariation.variations: ["textAreaFilled"]
                            // The rounded surface around the row is the field.
                            background: null
                            color: panel.theme.surfaceForeground
                            placeholderTextColor: panel.theme.surfaceVariantForeground
                            topPadding: 10
                            bottomPadding: 10
                            leftPadding: panel.theme.spacingSmall
                            rightPadding: panel.theme.spacingSmall
                            font: panel.theme.chatFont
                            text: panel.review.conversationDraft
                            textFormat: TextEdit.PlainText
                            wrapMode: TextEdit.Wrap
                            onTextChanged: if (activeFocus)
                                panel.review.conversationDraft = text
                        }
                    }
                    SK.Button {
                        id: sendToAgent
                        objectName: "sendToAgent"
                        Layout.alignment: Qt.AlignBottom
                        icon.name: Icons.source("arrow-up-bold")
                        display: SK.Button.IconOnly
                        SK.StyleVariation.variations: ["iconSmall", "iconFilled"]
                        contentItem: Material3ButtonContent {
                            control: sendToAgent
                        }
                        Accessible.name: qsTr("Send")
                        enabled: !panel.stale && !!composer.text.trim()
                        onClicked: panel.send()
                    }
                }
            }
        }
    }
}
