import QtQuick

// The line below an image, kept as the title of the Markdown image. An empty one shows only while it is written.
TextEdit {
    id: root
    required property DocumentBlock block
    readonly property DocumentView view: block.view
    // Typing is unsaved while the text differs from this.
    property string base
    // Tells the host that its tools for text do not apply here.
    readonly property bool plainField: true
    function load(): void {
        if (!activeFocus || text === base)
            text = base = block.imageCaption;
    }
    function commit(): bool {
        if (text === base)
            return true;
        if (!view.blocks.setImageCaption(block.blockId, text, view.session.revision))
            return false;
        text = base = block.imageCaption;
        return true;
    }
    objectName: "imageCaption_" + block.blockId
    visible: activeFocus || !!text
    readOnly: !view.blocks.editable
    activeFocusOnTab: true
    selectByMouse: true
    textFormat: TextEdit.PlainText
    wrapMode: TextEdit.Wrap
    horizontalAlignment: TextEdit.AlignHCenter
    font.family: view.bodyFont.family
    font.pixelSize: view.bodyFont.pixelSize - 2
    color: view.muted
    selectionColor: view.selectionColor
    selectedTextColor: view.selectedTextColor
    Accessible.name: placeholder.text
    onActiveFocusChanged: {
        if (activeFocus) {
            view.clearRange();
            view.clearSelection();
            view.activeBlockId = block.blockId;
            // Delete now belongs to the text, not to the image.
            view.selectedImageId = "";
        } else {
            commit();
        }
    }
    onCursorRectangleChanged: if (activeFocus)
        view.showCaret(root)
    Keys.onPressed: event => {
        if (inputMethodComposing)
            return;
        if (event.key === Qt.Key_Escape || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            // The view is a focus scope and would hand the focus back to this field. Losing it saves.
            focus = false;
            view.takeFocus();
            event.accepted = true;
        }
    }
    Component.onCompleted: load()
    Connections {
        target: root.block
        function onImageCaptionChanged(): void {
            root.load();
        }
    }
    Text {
        id: placeholder
        anchors.horizontalCenter: parent.horizontalCenter
        visible: !root.text && !root.inputMethodComposing
        text: qsTr("Write a caption")
        font: root.font
        color: root.color
        opacity: 0.8
        Accessible.ignored: true
    }
}
