import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK

// The passage a note is about; a click shows it in the document.
SK.Button {
    id: quote
    required property DesktopTheme theme
    readonly property color ink: hovered ? theme.surfaceForeground : theme.surfaceVariantForeground
    leftPadding: 0
    rightPadding: 0
    topPadding: 0
    bottomPadding: 0
    contentItem: RowLayout {
        spacing: 6
        DesktopGlyph {
            Layout.alignment: Qt.AlignTop
            Layout.topMargin: 2
            symbol: "arrow-bend-down-right"
            size: 14
            color: quote.ink
        }
        Text {
            Layout.fillWidth: true
            text: quote.text
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            maximumLineCount: 4
            elide: Text.ElideRight
            font: quote.theme.uiFont
            color: quote.ink
        }
    }
    background: Rectangle {
        color: quote.theme.transparent
        radius: 4
        border.width: quote.visualFocus ? 1 : 0
        border.color: quote.theme.primary
    }
}
