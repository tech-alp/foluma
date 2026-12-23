pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import Qavsi.Material3.Theme

// Asks before the window closes or a file is read again, and says what each button does with the work.
SK.Popup {
    id: dialog
    required property Material3Theme theme
    property bool closing: true
    property string file
    // Names of the documents with unsaved changes.
    property var unsaved: []
    property bool conversation: false
    signal accepted(bool save)

    readonly property string question: {
        if (!closing)
            return qsTr("Reload %1?").arg(file);
        if (!unsaved.length)
            return qsTr("Close and clear conversations?");
        return unsaved.length === 1 ? qsTr("Save changes to %1?").arg(unsaved[0]) : qsTr("Save changes to %1 documents?").arg(unsaved.length);
    }
    readonly property string explanation: {
        const lines = [];
        if (!unsaved.length)
            return closing ? qsTr("Your documents are saved. Messages and unsent notes will be cleared.") : qsTr("Messages and unsent notes will be cleared.");
        if (!closing)
            lines.push(qsTr("The file on disk replaces your unsaved changes."));
        else if (unsaved.length === 1)
            lines.push(qsTr("If you don’t save, your changes are lost."));
        else
            lines.push(qsTr("%1 and %2 have unsaved changes.").arg(unsaved.slice(0, -1).join(", ")).arg(unsaved[unsaved.length - 1]));
        if (conversation)
            lines.push(closing ? qsTr("Conversations are cleared when you close.") : qsTr("The conversation is cleared too."));
        return lines.join(" ");
    }
    function choose(save: bool): void {
        close();
        accepted(save);
    }

    anchors.centerIn: parent
    width: Math.min(440, parent.width - 32)
    modal: true
    dim: true
    focus: true
    padding: 0
    topPadding: 0
    bottomPadding: 0
    closePolicy: SK.Popup.CloseOnEscape
    // Enter saves; it never throws work away.
    onOpened: (discard.visible ? cancel : proceed).forceActiveFocus(Qt.PopupFocusReason)

    component Choice: SK.Button {
        id: choice
        SK.StyleVariation.variations: ["ghost"]
        contentItem: Material3ButtonContent {
            control: choice
        }
        Keys.onReturnPressed: click()
        Keys.onEnterPressed: click()
    }
    background: RaisedCard {
        theme: dialog.theme
    }
    contentItem: Item {
        implicitHeight: rows.implicitHeight + 40
        ColumnLayout {
            id: rows
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 16
            anchors.topMargin: 24
            anchors.bottomMargin: 16
            spacing: 8
            Text {
                objectName: "leaveQuestion"
                Layout.fillWidth: true
                text: dialog.question
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font.family: dialog.theme.titleMedium.family
                font.pixelSize: 18
                font.weight: Font.DemiBold
                color: dialog.theme.surfaceForeground
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Text {
                objectName: "leaveExplanation"
                Layout.fillWidth: true
                text: dialog.explanation
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font: dialog.theme.bodyMedium
                color: dialog.theme.surfaceVariantForeground
            }
            RowLayout {
                Layout.topMargin: 12
                spacing: 8
                Choice {
                    id: dontSave
                    objectName: "leaveDontSave"
                    Layout.leftMargin: -leftPadding
                    visible: dialog.closing && dialog.unsaved.length > 0
                    text: qsTr("Don’t save")
                    contentItem: Text {
                        text: dontSave.text
                        font: dontSave.font
                        color: dialog.theme.error
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: dialog.choose(false)
                }
                Item {
                    Layout.fillWidth: true
                }
                Choice {
                    id: cancel
                    objectName: "leaveCancel"
                    text: qsTr("Cancel")
                    onClicked: dialog.close()
                }
                Choice {
                    id: proceed
                    objectName: "leaveProceed"
                    readonly property bool saves: dialog.closing && dialog.unsaved.length > 0
                    visible: !discard.visible
                    SK.StyleVariation.variations: ["filled"]
                    text: !dialog.closing ? qsTr("Reload") : !saves ? qsTr("Close") : dialog.unsaved.length === 1 ? qsTr("Save") : qsTr("Save all")
                    onClicked: dialog.choose(saves)
                }
                Choice {
                    id: discard
                    objectName: "leaveDiscard"
                    visible: !dialog.closing && dialog.unsaved.length > 0
                    text: qsTr("Discard and reload")
                    background: Rectangle {
                        radius: height / 2
                        color: discard.hovered || discard.down ? Qt.alpha(dialog.theme.error, 0.88) : dialog.theme.error
                        border.width: discard.visualFocus ? 2 : 0
                        border.color: dialog.theme.surfaceForeground
                    }
                    contentItem: Text {
                        text: discard.text
                        font: discard.font
                        color: dialog.theme.errorForeground
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    onClicked: dialog.choose(false)
                }
            }
        }
    }
}
