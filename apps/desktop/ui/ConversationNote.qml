pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import Qavsi.Icons.Material
import Qavsi.Material3.Theme

// A note that waits to be sent.
ColumnLayout {
    id: note
    required property ReviewController review
    required property Material3Theme theme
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
        font: note.theme.labelMedium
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
                font: note.theme.bodyMedium
                color: note.theme.surfaceForeground
            }
        }
        SK.Button {
            id: edit
            objectName: "editQueuedNote_" + note.message.row
            visible: !note.editing
            icon.name: "material:edit"
            display: SK.Button.IconOnly
            SK.StyleVariation.variations: ["iconExtraSmall", "iconStandard"]
            contentItem: Material3ButtonContent {
                control: edit
            }
            Accessible.name: qsTr("Edit note")
            onClicked: {
                editor.text = note.message.comment;
                note.editing = true;
                editor.forceActiveFocus();
            }
        }
        SK.Button {
            id: remove
            objectName: "removeQueuedNote_" + note.message.row
            visible: !note.editing
            icon.name: "material:close"
            display: SK.Button.IconOnly
            SK.StyleVariation.variations: ["iconExtraSmall", "iconStandard"]
            contentItem: Material3ButtonContent {
                control: remove
            }
            Accessible.name: qsTr("Remove note")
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
        SK.Button {
            objectName: "saveQueuedNote_" + note.message.row
            enabled: !!editor.text.trim()
            text: qsTr("Save")
            SK.StyleVariation.variations: ["buttonExtraSmall", "filled"]
            onClicked: if (note.review.editQueuedNote(note.message.row, editor.text))
                note.editing = false
        }
        SK.Button {
            objectName: "cancelQueuedEdit_" + note.message.row
            text: qsTr("Cancel")
            SK.StyleVariation.variations: ["buttonExtraSmall", "ghost"]
            onClicked: note.editing = false
        }
    }
}
