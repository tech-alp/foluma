pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Qt.labs.StyleKit as SK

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
    readonly property int margin: 16
    property bool connectionCopied: false
    signal closeRequested
    signal revealQuote(var anchor)
    color: panel.theme.transparent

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
    readonly property string connectionState: connectionCopied ? qsTr("Setup copied, paste it into your agent") : review.agentReady ? qsTr("Ready") : review.agentBusy ? qsTr("Waiting for agent") : qsTr("Not connected")
    SK.Menu {
        id: sessionMenu
        background: RaisedCard {
            theme: panel.theme
        }
        width: 240
        Instantiator {
            model: panel.controller.agentSessions
            delegate: DesktopMenuItem {
                id: session
                required property int index
                required property string modelData
                readonly property bool active: panel.controller.activeAgentSession === index
                objectName: "agentSession_" + index
                theme: panel.theme
                text: modelData
                symbol: active ? "check" : "chat-circle"
                Accessible.checkable: true
                Accessible.checked: active
                onTriggered: panel.controller.selectAgentSession(index)
            }
            onObjectAdded: (index, item) => sessionMenu.insertItem(index, item as SK.MenuItem)
            onObjectRemoved: (index, item) => sessionMenu.removeItem(item as SK.MenuItem)
        }
        SK.MenuSeparator {
            background: null
            contentItem: Rectangle {
                implicitHeight: 1
                color: panel.theme.outlineVariant
            }
        }
        DesktopMenuItem {
            objectName: "copyAgentSetup"
            text: qsTr("Copy agent setup")
            theme: panel.theme
            symbol: "copy"
            onTriggered: panel.copySetup()
        }
        DesktopMenuItem {
            objectName: "addAgentSession"
            text: qsTr("New agent session")
            theme: panel.theme
            symbol: "plus"
            onTriggered: panel.controller.addAgentSession()
        }
    }
    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 44
            Layout.leftMargin: 10
            Layout.rightMargin: 8
            spacing: 8
            SK.Button {
                id: sessionButton
                objectName: "agentSessions"
                Layout.fillWidth: true
                Layout.maximumWidth: implicitWidth
                Layout.preferredHeight: 30
                enabled: !!panel.controller.path
                text: panel.controller.agentSessions[panel.controller.activeAgentSession]
                Accessible.name: qsTr("Agent session: %1").arg(text)
                Accessible.description: panel.connectionState
                leftPadding: 6
                rightPadding: 8
                topPadding: 0
                bottomPadding: 0
                background: Rectangle {
                    radius: 8
                    color: sessionButton.hovered || sessionButton.down ? panel.theme.hover : panel.theme.transparent
                    border.width: sessionButton.visualFocus ? 2 : 0
                    border.color: panel.theme.primary
                }
                contentItem: RowLayout {
                    spacing: 8
                    AgentMark {
                        theme: panel.theme
                    }
                    Text {
                        text: sessionButton.text
                        textFormat: Text.PlainText
                        font: panel.theme.uiStrongFont
                        color: panel.theme.surfaceForeground
                    }
                    Text {
                        objectName: "agentConnectionStatus"
                        Layout.fillWidth: true
                        text: panel.connectionState
                        font: panel.theme.uiFont
                        color: panel.review.agentReady ? panel.theme.primary : panel.theme.surfaceVariantForeground
                        elide: Text.ElideRight
                        ToolTip.visible: sessionButton.hovered && !!panel.review.agentEndpoint
                        ToolTip.text: panel.review.agentEndpoint
                    }
                    DesktopGlyph {
                        symbol: "caret-down"
                        size: 12
                        color: panel.theme.surfaceVariantForeground
                    }
                }
                onClicked: sessionMenu.popup(sessionButton, 0, height + 4)
            }
            Item {
                Layout.fillWidth: true
            }
            DesktopTool {
                id: closeConversation
                objectName: "closeConversation"
                theme: panel.theme
                symbol: "sidebar-simple-mirrored"
                hint: qsTr("Hide conversation")
                onClicked: panel.closeRequested()
            }
        }
        ListView {
            id: history
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: panel.margin
            Layout.topMargin: 12
            Layout.bottomMargin: 12
            clip: true
            spacing: 20
            boundsBehavior: Flickable.StopAtBounds
            SK.ScrollBar.vertical: SK.ScrollBar {}
            model: panel.sent
            delegate: ConversationMessage {
                id: row
                width: history.width - panel.margin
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
                    size: 28
                    color: panel.theme.surfaceVariantForeground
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
                DesktopButton {
                    theme: panel.theme
                    key: true
                    objectName: "copyAgentConnection"
                    anchors.horizontalCenter: parent.horizontalCenter
                    visible: !panel.connected
                    text: panel.connectionCopied ? qsTr("Copied") : qsTr("Copy agent setup")
                    onClicked: panel.copySetup()
                }
            }
        }
        Text {
            Layout.fillWidth: true
            Layout.leftMargin: panel.margin
            Layout.rightMargin: panel.margin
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
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            Layout.bottomMargin: 8
            visible: panel.queued.length > 0
            implicitHeight: queue.implicitHeight + panel.theme.spacingSmall * 2
            color: panel.theme.surfaceContainerHigh
            radius: 16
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
                    DesktopButton {
                        objectName: "sendQueuedNotes"
                        theme: panel.theme
                        key: true
                        text: panel.queued.length === 1 ? qsTr("Send") : qsTr("Send all")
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
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            Layout.bottomMargin: 8
            implicitHeight: draft.implicitHeight + 16
            color: panel.theme.surfaceContainerHigh
            radius: 16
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
                    DesktopGlyph {
                        Layout.alignment: Qt.AlignTop
                        Layout.leftMargin: 6
                        Layout.topMargin: 3
                        symbol: "arrow-bend-down-right"
                        size: 14
                        color: panel.theme.surfaceVariantForeground
                    }
                    Text {
                        objectName: "draftQuote"
                        Layout.fillWidth: true
                        text: panel.quote.quote || ""
                        textFormat: Text.PlainText
                        font: panel.theme.uiFont
                        color: panel.theme.surfaceVariantForeground
                        maximumLineCount: 3
                        elide: Text.ElideRight
                        wrapMode: Text.Wrap
                    }
                    DesktopTool {
                        objectName: "removeQuote"
                        Layout.alignment: Qt.AlignTop
                        theme: panel.theme
                        size: 24
                        iconSize: 14
                        symbol: "x"
                        hint: qsTr("Remove quote")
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
                            topPadding: 4
                            bottomPadding: 4
                            leftPadding: 6
                            rightPadding: panel.theme.spacingSmall
                            font: panel.theme.chatFont
                            text: panel.review.conversationDraft
                            textFormat: TextEdit.PlainText
                            wrapMode: TextEdit.Wrap
                            onTextChanged: if (activeFocus)
                                panel.review.conversationDraft = text
                        }
                    }
                    DesktopButton {
                        objectName: "sendToAgent"
                        Layout.alignment: Qt.AlignBottom
                        theme: panel.theme
                        key: true
                        implicitHeight: 28
                        symbol: "arrow-up-bold"
                        Accessible.name: qsTr("Send")
                        enabled: !panel.stale && !!composer.text.trim()
                        onClicked: panel.send()
                    }
                }
            }
        }
    }
}
