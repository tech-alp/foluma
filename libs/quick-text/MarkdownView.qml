import QtQuick

Item {
    id: root
    property string markdown: ""
    property color codeBackground: "#e9eceb"
    property color linkColor: "#006b63"
    property string monospaceFamily: ""
    property bool dark: false
    // See MarkdownRenderer.syntaxPalette.
    property var syntaxPalette: ({})
    property alias font: content.font
    property alias color: content.color
    property alias selectionColor: content.selectionColor
    property alias selectedTextColor: content.selectedTextColor
    property alias persistentSelection: content.persistentSelection
    readonly property alias cursorPosition: content.cursorPosition
    readonly property alias selectionStart: content.selectionStart
    readonly property alias selectionEnd: content.selectionEnd
    readonly property alias selectedText: content.selectedText
    readonly property alias length: content.length
    readonly property alias textDocument: content.textDocument
    readonly property real contentHeight: content.contentHeight
    readonly property real contentWidth: content.contentWidth
    readonly property bool omittedImages: renderer.omittedImages
    signal passageClicked(point position)
    signal linkRequested(url target)
    signal ensureVisibleRequested(rect area)
    implicitWidth: 0
    implicitHeight: content.contentHeight
    function positionAt(x: real, y: real): int {
        return content.positionAt(x, y);
    }
    function getText(start: int, end: int): string {
        return content.getText(start, end);
    }
    function select(start: int, end: int): void {
        content.select(start, end);
    }
    function deselect(): void {
        content.deselect();
    }
    function positionToRectangle(position: int): rect {
        return content.positionToRectangle(position);
    }
    TextEdit {
        id: content
        // The host sets these through its palette, or one by one.
        selectionColor: root.palette.highlight
        selectedTextColor: root.palette.highlightedText
        objectName: "documentText"
        anchors.fill: parent
        readOnly: true
        textFormat: TextEdit.RichText
        text: renderer.html
        wrapMode: TextEdit.Wrap
        selectByMouse: true
        selectByKeyboard: true
        onActiveFocusChanged: if (activeFocus)
            root.ensureVisibleRequested(cursorRectangle)
        onCursorRectangleChanged: if (activeFocus)
            root.ensureVisibleRequested(cursorRectangle)
        activeFocusOnTab: true
        Accessible.name: qsTr("Markdown description")
        onLinkActivated: link => renderer.requestLink(link)
        HoverHandler {
            cursorShape: Qt.IBeamCursor
        }
        TapHandler {
            acceptedButtons: Qt.LeftButton
            gesturePolicy: TapHandler.DragThreshold
            onTapped: point => root.passageClicked(point.position)
        }
    }
    MarkdownRenderer {
        id: renderer
        source: root.markdown
        codeBackground: root.codeBackground
        linkColor: root.linkColor
        monospaceFamily: root.monospaceFamily
        dark: root.dark
        syntaxPalette: root.syntaxPalette
        onLinkRequested: target => root.linkRequested(target)
    }
}
