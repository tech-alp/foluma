pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK

SK.Popup {
    id: comments
    objectName: "localCommentsPopup"
    required property ViewerController controller
    required property DesktopTheme theme
    signal jumpRequested(var anchor)
    property string selectedId
    readonly property var threads: visible ? controller.localComments : []
    readonly property var currentThread: threads.find(thread => thread.id === selectedId) || null

    width: Math.max(1, Math.min(480, parent.width - theme.spacingLarge * 2))
    height: Math.max(1, Math.min(530, parent.height - theme.spacingLarge * 2))
    anchors.centerIn: parent
    padding: theme.spacingMedium
    focus: true
    modal: true
    closePolicy: SK.Popup.CloseOnEscape | SK.Popup.CloseOnPressOutside
    onAboutToShow: selectedId = ""
    background: RaisedCard {
        theme: comments.theme
    }
    contentItem: ColumnLayout {
        spacing: comments.theme.spacingSmall
        RowLayout {
            Layout.fillWidth: true
            Text {
                Layout.fillWidth: true
                text: qsTr("Local comments")
                color: comments.theme.surfaceForeground
                font: comments.theme.titleFont
                elide: Text.ElideRight
            }
            DesktopTool {
                theme: comments.theme
                symbol: "x"
                hint: qsTr("Close local comments")
                onClicked: comments.close()
            }
        }
        Text {
            Layout.fillWidth: true
            visible: !comments.threads.length
            text: qsTr("No local comments. Select text or comment on a task or flow step.")
            color: comments.theme.surfaceVariantForeground
            font: comments.theme.uiFont
            wrapMode: Text.Wrap
        }
        ListView {
            id: list
            Layout.fillHeight: true
            Layout.fillWidth: true
            clip: true
            model: comments.threads
            spacing: comments.theme.spacingUnit
            SK.ScrollBar.vertical: SK.ScrollBar {}
            delegate: MenuRow {
                required property var modelData
                width: list.width
                theme: comments.theme
                text: (modelData.orphaned ? qsTr("Target missing") : modelData.resolved ? qsTr("Resolved") : qsTr("Open")) + " · " + modelData.quote.split("\n")[0]
                symbol: modelData.resolved ? "check-circle" : "chat-circle-text"
                highlighted: modelData.id === comments.selectedId
                onClicked: {
                    comments.selectedId = modelData.id;
                    reply.clear();
                }
            }
        }
        Text {
            Layout.fillWidth: true
            text: comments.currentThread?.quote || ""
            visible: !!comments.currentThread
            color: comments.theme.surfaceVariantForeground
            font: comments.theme.smallFont
            textFormat: Text.PlainText
            maximumLineCount: 2
            elide: Text.ElideRight
            wrapMode: Text.Wrap
        }
        ListView {
            id: messages
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(contentHeight, comments.height * 0.32)
            visible: !!comments.currentThread
            model: comments.currentThread?.messages || []
            clip: true
            spacing: comments.theme.spacingSmall
            SK.ScrollBar.vertical: SK.ScrollBar {}
            delegate: Text {
                required property string modelData
                width: messages.width
                text: modelData
                textFormat: Text.PlainText
                color: comments.theme.surfaceForeground
                font: comments.theme.uiFont
                wrapMode: Text.Wrap
            }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: !!comments.currentThread && !comments.currentThread.resolved
            SK.TextField {
                id: reply
                Layout.fillWidth: true
                Accessible.name: qsTr("Reply to local comment")
                placeholderText: qsTr("Reply on this device")
                onAccepted: send.clicked()
            }
            DesktopButton {
                id: send
                key: true
                text: qsTr("Reply")
                enabled: !!reply.text.trim()
                onClicked: {
                    if (comments.controller.replyToLocalComment(comments.selectedId, reply.text))
                        reply.clear();
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: !!comments.currentThread
            DesktopButton {
                text: qsTr("Go to target")
                enabled: !!comments.currentThread && !comments.currentThread.orphaned
                onClicked: {
                    const anchor = comments.currentThread.anchor;
                    comments.close();
                    comments.jumpRequested(anchor);
                }
            }
            DesktopButton {
                text: comments.currentThread?.resolved ? qsTr("Reopen") : qsTr("Resolve")
                onClicked: comments.controller.resolveLocalComment(comments.selectedId, !comments.currentThread.resolved)
            }
        }
    }
}
