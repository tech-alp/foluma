pragma ComponentBehavior: Bound
import QtQuick
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Theme

// The passage a note is about; a click shows it in the document.
SK.Button {
    id: quote
    required property Material3Theme theme
    property color ink: theme.surfaceVariantForeground
    leftPadding: 11
    rightPadding: 0
    topPadding: 0
    bottomPadding: 0
    contentItem: Text {
        text: quote.text
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        maximumLineCount: 4
        elide: Text.ElideRight
        font: quote.theme.bodyMedium
        color: quote.ink
        opacity: quote.hovered ? 1 : 0.85
    }
    background: Rectangle {
        color: "transparent"
        radius: 2
        border.width: quote.visualFocus ? 1 : 0
        border.color: quote.theme.primary
        Rectangle {
            width: 3
            height: parent.height
            radius: 1
            color: quote.theme.primary
        }
    }
}
