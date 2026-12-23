import QtQuick

Item {
    id: root
    property string source: ""
    property bool dark: false
    property alias font: content.font
    property alias color: content.color
    property alias selectionColor: content.selectionColor
    property alias selectedTextColor: content.selectedTextColor
    readonly property alias textDocument: content.textDocument
    readonly property bool readOnly: content.readOnly
    readonly property real contentHeight: content.contentHeight
    readonly property real contentWidth: content.contentWidth
    signal ensureVisibleRequested(rect area)
    implicitWidth: 0
    implicitHeight: content.contentHeight
    TextEdit {
        id: content
        // The host sets these through its palette, or one by one.
        selectionColor: root.palette.highlight
        selectedTextColor: root.palette.highlightedText
        anchors.fill: parent
        text: root.source
        textFormat: TextEdit.PlainText
        readOnly: true
        wrapMode: TextEdit.Wrap
        selectByMouse: true
        selectByKeyboard: true
        onActiveFocusChanged: if (activeFocus)
            root.ensureVisibleRequested(cursorRectangle)
        onCursorRectangleChanged: if (activeFocus)
            root.ensureVisibleRequested(cursorRectangle)
        activeFocusOnTab: true
        font.family: Qt.platform.os === "osx" ? "Menlo" : "monospace"
        Accessible.name: qsTr("Markdown kaynak metni")
    }
    SourceHighlighter {
        textDocument: content.textDocument
        dark: root.dark
    }
}
