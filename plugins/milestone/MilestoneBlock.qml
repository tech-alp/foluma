pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic as Controls
import Foluma.Editor

ViewBlock {
    documentType: ""
    type: "foluma-milestone"
    supportsNativeBlocks: true
    title: qsTr("Milestone")

    view: Component {
        BlockExtensionView {
            id: card

            objectName: "milestoneCard"
            readonly property int separator: text.indexOf("\n")
            readonly property bool nativeBlock: session?.blockNative ?? false
            readonly property bool completed: nativeBlock ? properties.done === true : text.slice(0, separator).trim() === "done"
            readonly property string label: nativeBlock ? (properties.title ?? "") : text.slice(separator + 1)

            height: Math.max(48, contents.implicitHeight + 16)
            firstLineCenter: height / 2

            ViewCard {
                anchors.fill: parent
                theme: card.theme
            }

            RowLayout {
                id: contents
                anchors.fill: parent
                anchors.margins: 8
                spacing: 12

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.leftMargin: 4
                    spacing: 4
                    Text {
                        objectName: "milestoneState"
                        visible: card.nativeBlock
                        text: card.completed ? qsTr("COMPLETED") : qsTr("PENDING")
                        textFormat: Text.PlainText
                        color: card.completed ? card.theme.statusSuccessContent : card.theme.contentSecondary
                        font.family: card.theme.fontFamily
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                    }
                    Text {
                        objectName: "milestoneTitle"
                        text: card.label
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        color: card.theme.contentPrimary
                        font {
                            family: card.theme.fontFamily
                            pixelSize: 15
                            weight: Font.DemiBold
                        }
                        Layout.fillWidth: true
                    }
                }

                ViewButton {
                    objectName: "milestoneRename"
                    theme: card.theme
                    role: ViewButton.Quiet
                    visible: card.nativeBlock
                    enabled: card.session?.editable ?? false
                    text: qsTr("Rename")
                    onClicked: rename.begin()
                }

                ViewButton {
                    objectName: "milestoneToggle"
                    theme: card.theme
                    enabled: card.session?.editable ?? false
                    text: card.completed ? qsTr("Reopen") : qsTr("Mark done")
                    onClicked: {
                        if (card.nativeBlock)
                            card.replaceProperty("done", !card.completed, card.session.revision);
                        else
                            card.replaceText((card.completed ? "pending" : "done") + "\n" + card.label, card.session.revision);
                    }
                }
            }
            Controls.Popup {
                id: rename
                objectName: "milestoneRenamePopup"
                property var expectedRevision
                property bool refused: false
                modal: true
                x: (card.width - width) / 2
                y: Math.max(0, (card.height - height) / 2)
                width: Math.min(card.width, 340)
                padding: 16
                closePolicy: Controls.Popup.CloseOnEscape | Controls.Popup.CloseOnPressOutside
                background: ViewCard {
                    theme: card.theme
                }
                function begin(): void {
                    expectedRevision = card.session.revision;
                    titleField.text = card.label;
                    refused = false;
                    open();
                }
                function apply(): void {
                    const title = titleField.text.trim();
                    if (title === card.label && expectedRevision === card.session?.revision) {
                        close();
                        return;
                    }
                    if (!title || !card.replaceProperty("title", title, expectedRevision)) {
                        refused = true;
                        return;
                    }
                    close();
                }
                onOpened: {
                    titleField.forceActiveFocus();
                    titleField.selectAll();
                }
                contentItem: ColumnLayout {
                    spacing: 12
                    Text {
                        text: qsTr("Rename milestone")
                        textFormat: Text.PlainText
                        color: card.theme.contentPrimary
                        font.family: card.theme.fontFamily
                        font.pixelSize: 17
                        font.weight: Font.DemiBold
                    }
                    Controls.TextField {
                        id: titleField
                        objectName: "milestoneTitleField"
                        Layout.fillWidth: true
                        maximumLength: 160
                        selectByMouse: true
                        color: card.theme.contentPrimary
                        font.family: card.theme.fontFamily
                        font.pixelSize: 14
                        background: Rectangle {
                            radius: card.theme.radiusSmall
                            color: card.theme.surfaceRaised
                            border.color: titleField.activeFocus ? card.theme.actionPrimary : card.theme.outlineSubtle
                        }
                        onAccepted: rename.apply()
                    }
                    Text {
                        visible: rename.refused
                        Layout.fillWidth: true
                        text: qsTr("Title must be valid and the block must not have changed. Reopen to try again.")
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        font.family: card.theme.fontFamily
                        color: card.theme.statusWarning
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Item {
                            Layout.fillWidth: true
                        }
                        ViewButton {
                            theme: card.theme
                            role: ViewButton.Quiet
                            text: qsTr("Cancel")
                            onClicked: rename.close()
                        }
                        ViewButton {
                            objectName: "milestoneApplyTitle"
                            theme: card.theme
                            role: ViewButton.Primary
                            text: qsTr("Apply")
                            enabled: titleField.text.trim().length > 0
                            onClicked: rename.apply()
                        }
                    }
                }
            }
        }
    }
}
