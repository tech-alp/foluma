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
    signal addRequested(string sectionId, point scenePoint)
    property string selectedId
    property string targetId
    property bool sectionTarget
    readonly property var threads: visible ? controller.localComments.filter(matchesTarget) : []
    readonly property var currentThread: threads.find(thread => thread.id === selectedId) || null

    function matchesTarget(thread: var): bool {
        if (!targetId)
            return true;
        return !thread.orphaned && thread.anchor.section === sectionTarget && (sectionTarget ? thread.anchor.taskId : thread.anchor.blockId) === targetId;
    }
    function showFor(id: string, section: bool): void {
        targetId = id;
        sectionTarget = section;
        selectedId = id ? controller.localComments.find(thread => !thread.resolved && matchesTarget(thread))?.id ?? "" : "";
        reply.clear();
        open();
    }

    width: Math.max(1, Math.min(480, parent.width - theme.spacingLarge * 2))
    height: Math.max(1, Math.min(targetId ? (threads.length > 1 ? 340 : 246) : 530, parent.height - theme.spacingLarge * 2))
    anchors.centerIn: parent
    topPadding: theme.spacingMedium
    bottomPadding: theme.spacingMedium
    leftPadding: theme.spacingMedium
    rightPadding: theme.spacingMedium
    focus: true
    modal: true
    closePolicy: SK.Popup.CloseOnEscape | SK.Popup.CloseOnPressOutside
    background: RaisedCard {
        theme: comments.theme
    }
    contentItem: ColumnLayout {
        clip: true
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
                objectName: "addAnotherLocalComment"
                visible: !!comments.targetId && comments.sectionTarget
                symbol: "plus"
                hint: qsTr("Add local comment")
                onClicked: {
                    const point = mapToItem(null, 0, height);
                    comments.close();
                    comments.addRequested(comments.targetId, point);
                }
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
            visible: !comments.targetId || comments.threads.length > 1
            Layout.fillHeight: true
            Layout.fillWidth: true
            clip: true
            model: comments.threads
            spacing: comments.theme.spacingUnit
            SK.ScrollBar.vertical: SK.ScrollBar {}
            delegate: MenuRow {
                required property var modelData
                objectName: "localCommentThread_" + modelData.id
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
                objectName: "localCommentMessage"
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
