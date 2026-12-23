pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK

// A note that waits to be sent.
ColumnLayout {
    id: note
    required property ReviewController review
    required property DesktopTheme theme
    required property var message
    property bool linked: false
    property bool editing: false
    signal reveal
    spacing: note.theme.spacingUnit
    Text {
        objectName: "messageState_" + note.message.row
        visible: note.linked
        text: note.linked ? qsTr("Selected block") : ""
        color: note.theme.primary
        font: note.theme.smallFont
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 0
        ColumnLayout {
            Layout.fillWidth: true
            spacing: note.theme.spacingUnit
            ConversationQuote {
                objectName: "revealQuote_" + note.message.row
                Layout.fillWidth: true
                visible: !!text
                theme: note.theme
                text: note.message.anchor.quote || ""
                onClicked: note.reveal()
            }
            Text {
                Layout.fillWidth: true
                visible: !note.editing
                text: note.message.comment
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font: note.theme.chatFont
                color: note.theme.surfaceForeground
            }
        }
        DesktopTool {
            objectName: "editQueuedNote_" + note.message.row
            Layout.alignment: Qt.AlignTop
            theme: note.theme
            size: 24
            iconSize: 14
            visible: !note.editing
            symbol: "pencil-simple"
            hint: qsTr("Edit note")
            onClicked: {
                editor.text = note.message.comment;
                note.editing = true;
                editor.forceActiveFocus();
            }
        }
        DesktopTool {
            objectName: "removeQueuedNote_" + note.message.row
            Layout.alignment: Qt.AlignTop
            theme: note.theme
            size: 24
            iconSize: 14
            visible: !note.editing
            symbol: "x"
            hint: qsTr("Remove note")
            onClicked: note.review.removeQueuedNote(note.message.row)
        }
    }
    Flickable {
        visible: note.editing
        Layout.fillWidth: true
        Layout.preferredHeight: 88
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        SK.ScrollBar.vertical: SK.ScrollBar {}
        SK.TextArea.flickable: SK.TextArea {
            id: editor
            objectName: "queuedEditor_" + note.message.row
            Accessible.name: qsTr("Edit queued note")
            textFormat: TextEdit.PlainText
            wrapMode: TextEdit.Wrap
            SK.StyleVariation.variations: ["textAreaFilled"]
        }
    }
    RowLayout {
        visible: note.editing
        spacing: note.theme.spacingUnit
        DesktopButton {
            theme: note.theme
            key: true
            objectName: "saveQueuedNote_" + note.message.row
            enabled: !!editor.text.trim()
            text: qsTr("Save")
            onClicked: if (note.review.editQueuedNote(note.message.row, editor.text))
                note.editing = false
        }
        DesktopButton {
            theme: note.theme
            objectName: "cancelQueuedEdit_" + note.message.row
            text: qsTr("Cancel")
            onClicked: note.editing = false
        }
    }
}
