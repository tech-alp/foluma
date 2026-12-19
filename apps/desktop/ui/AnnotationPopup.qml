pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Theme

SK.Popup {
    id: card
    objectName: "annotationPopup"
    required property ReviewController review
    required property Material3Theme theme
    property var anchor: ({})
    property bool triedQueue: false
    property point anchorPoint
    property real anchorBottom
    readonly property real gutter: theme.spacingSmall
    readonly property real inset: theme.spacingMedium
    signal queued
    modal: false
    focus: true
    padding: 0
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

    function showAt(target: var, where: point, blockBottom: real): void {
        anchor = target;
        anchorPoint = where;
        anchorBottom = blockBottom;
        field.text = "";
        triedQueue = false;
        open();
    }

    function enqueue(): void {
        if (!field.text.trim())
            return;
        triedQueue = true;
        if (review.queueNote(anchor, field.text)) {
            close();
            queued();
        }
    }

    onOpened: field.forceActiveFocus()
    background: Rectangle {
        color: card.theme.surfaceContainerHigh
        border.color: card.theme.outlineVariant
        radius: card.theme.radiusLarge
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
                spacing: card.theme.spacingSmall
                DesktopGlyph {
                    symbol: "add_comment"
                    size: 20
                    color: card.theme.primary
                }
                SK.Label {
                    Layout.fillWidth: true
                    text: qsTr("Add comment")
                    font: card.theme.titleMedium
                    color: card.theme.surfaceForeground
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.bottomMargin: card.theme.spacingSmall
                spacing: card.theme.spacingSmall
                Rectangle {
                    Layout.fillHeight: true
                    implicitWidth: 2
                    color: card.theme.primary
                }
                SK.Label {
                    objectName: "annotationExcerpt"
                    Layout.fillWidth: true
                    text: card.anchor.quote || ""
                    textFormat: Text.PlainText
                    color: card.theme.surfaceVariantForeground
                    font: card.theme.bodyMedium
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
            }
            Flickable {
                id: editor
                objectName: "annotationEditor"
                Layout.fillWidth: true
                Layout.preferredHeight: 95
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                SK.ScrollBar.vertical: SK.ScrollBar {}
                SK.TextArea.flickable: SK.TextArea {
                    id: field
                    objectName: "annotationComment"
                    Accessible.name: qsTr("Comment")
                    placeholderText: qsTr("Comment")
                    textFormat: TextEdit.PlainText
                    wrapMode: TextEdit.Wrap
                    SK.StyleVariation.variations: ["textAreaFilled"]
                }
            }
            SK.Label {
                Layout.fillWidth: true
                text: card.triedQueue && card.review.conversationError ? card.review.conversationError : qsTr("Saved to Conversation without sending.")
                color: card.triedQueue && card.review.conversationError ? card.theme.error : card.theme.surfaceVariantForeground
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font: card.theme.bodySmall
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: card.theme.spacingSmall
                spacing: card.theme.spacingSmall
                Item {
                    Layout.fillWidth: true
                }
                SK.Button {
                    objectName: "cancelAnnotation"
                    text: qsTr("Cancel")
                    SK.StyleVariation.variations: ["ghost"]
                    onClicked: card.close()
                }
                SK.Button {
                    objectName: "queueAnnotation"
                    text: qsTr("Queue note")
                    SK.StyleVariation.variations: ["filled"]
                    enabled: !!field.text.trim()
                    onClicked: card.enqueue()
                }
            }
        }
    }
}
