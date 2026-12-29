pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK

SK.Popup {
    id: card
    objectName: "annotationPopup"
    required property ReviewController review
    required property DesktopTheme theme
    property var anchor: ({})
    property bool triedQueue: false
    property bool localOnly: false
    property var saveLocal: null
    property string localError
    property bool triedLocal: false
    signal savedLocally
    property point anchorPoint
    property real anchorBottom
    readonly property real gutter: theme.spacingSmall
    readonly property real inset: theme.spacingMedium
    signal queued
    modal: false
    focus: true
    padding: 0
    topPadding: 0
    bottomPadding: 0
    width: Math.max(1, Math.min(376, parent.width - 2 * gutter))
    height: Math.max(1, Math.min(stack.implicitHeight + 2 * inset, parent.height - 2 * gutter))
    x: Math.max(gutter, Math.min(anchorPoint.x - inset, parent.width - width - gutter))
    y: {
        const below = Math.max(anchorPoint.y, anchorBottom) + gutter;
        const above = anchorPoint.y - height - gutter;
        const preferred = below + height + gutter <= parent.height ? below : above;
        return Math.max(gutter, Math.min(preferred, parent.height - height - gutter));
    }
    closePolicy: SK.Popup.CloseOnEscape | SK.Popup.CloseOnPressOutside

    function showAt(target: var, where: point, blockBottom: real, onlyLocal = false): void {
        localOnly = onlyLocal;
        triedLocal = false;
        anchor = target;
        anchorPoint = where;
        anchorBottom = blockBottom;
        field.text = "";
        triedQueue = false;
        open();
    }

    function persist(): void {
        triedLocal = true;
        if (saveLocal?.(anchor, field.text)) {
            close();
            savedLocally();
        }
    }
    function enqueue(): void {
        if (localOnly) {
            persist();
            return;
        }
        if (!field.text.trim())
            return;
        triedQueue = true;
        if (review.queueNote(anchor, field.text)) {
            close();
            queued();
        }
    }

    onOpened: field.forceActiveFocus()
    background: RaisedCard {
        theme: card.theme
    }
    contentItem: Flickable {
        id: cardScroll
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: width
        contentHeight: stack.implicitHeight + 2 * card.inset
        ColumnLayout {
            id: stack
            objectName: "annotationContent"
            x: card.inset
            y: card.inset
            width: Math.max(1, cardScroll.width - 2 * card.inset)
            spacing: card.theme.spacingSmall
            RowLayout {
                Layout.fillWidth: true
                Layout.bottomMargin: card.theme.spacingSmall
                spacing: card.theme.spacingSmall
                Rectangle {
                    Layout.fillHeight: true
                    implicitWidth: 3
                    radius: 1.5
                    color: card.theme.primary
                }
                SK.Label {
                    objectName: "annotationExcerpt"
                    Layout.fillWidth: true
                    text: card.anchor.quote || ""
                    textFormat: Text.PlainText
                    color: card.theme.surfaceVariantForeground
                    font: card.theme.uiFont
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 84
                radius: card.theme.radiusSmall
                color: card.theme.surfaceContainerHigh
                border.width: field.activeFocus ? 1 : 0
                border.color: card.theme.primary
                Flickable {
                    id: editor
                    objectName: "annotationEditor"
                    anchors.fill: parent
                    anchors.margins: 2
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    SK.ScrollBar.vertical: SK.ScrollBar {}
                    SK.TextArea.flickable: SK.TextArea {
                        id: field
                        objectName: "annotationComment"
                        Accessible.name: qsTr("Note")
                        placeholderText: card.localOnly ? qsTr("Write a local comment") : qsTr("What should change here?")
                        textFormat: TextEdit.PlainText
                        wrapMode: TextEdit.Wrap
                        font: card.theme.uiFont
                        color: card.theme.surfaceForeground
                        placeholderTextColor: card.theme.surfaceVariantForeground
                        background: null
                        padding: 10
                        Keys.onPressed: event => {
                            const enter = event.key === Qt.Key_Return || event.key === Qt.Key_Enter;
                            event.accepted = enter && !!(event.modifiers & Qt.ControlModifier);
                            if (event.accepted)
                                card.enqueue();
                        }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 0
                Text {
                    objectName: "annotationHint"
                    readonly property string error: card.triedLocal ? card.localError : card.triedQueue ? card.review.conversationError : ""
                    Layout.fillWidth: true
                    text: error || (card.localOnly ? qsTr("Stored on this device only") : qsTr("Waits in Conversation until you send it"))
                    color: error ? card.theme.error : card.theme.surfaceVariantForeground
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    font.family: card.theme.smallFont.family
                    font.pixelSize: 12
                }
                DesktopButton {
                    objectName: "cancelAnnotation"
                    text: qsTr("Cancel")
                    onClicked: card.close()
                }
                DesktopButton {
                    objectName: "queueAnnotation"
                    key: true
                    text: card.localOnly ? qsTr("Save comment") : qsTr("Add note")
                    enabled: !!field.text.trim()
                    onClicked: card.enqueue()
                }
            }
            DesktopButton {
                objectName: "saveAnnotationLocally"
                Layout.alignment: Qt.AlignRight
                visible: !card.localOnly && !!card.saveLocal
                enabled: !!field.text.trim()
                text: qsTr("Save as local comment")
                onClicked: card.persist()
            }
        }
    }
}
