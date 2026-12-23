pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic as Controls
import Foluma.Text as Rich

// Sample data of a step, as code blocks under one title.
Item {
    id: root
    required property FlowPalette colors
    required property string title
    // {language, code} of every sample.
    required property var samples
    property var syntaxPalette: ({})
    property bool dark: false
    property color codeBackground
    property string fontFamily
    property string codeFamily
    implicitHeight: box.y + box.height
    Text {
        id: heading
        anchors.left: parent.left
        anchors.right: language.left
        anchors.rightMargin: 8
        text: root.title
        textFormat: Text.PlainText
        elide: Text.ElideRight
        font.family: root.fontFamily
        font.pixelSize: 12
        color: root.colors.mutedText
    }
    Text {
        id: language
        anchors.right: parent.right
        // Several samples can differ in language; the first one stands for them.
        text: root.samples[0]?.language ?? ""
        textFormat: Text.PlainText
        font.family: root.fontFamily
        font.pixelSize: 12
        color: root.colors.mutedText
    }
    Rectangle {
        id: box
        y: heading.height + 4
        width: root.width
        // One height for every step, so the document below does not move during playback.
        height: 220
        radius: 10
        color: root.codeBackground
        Flickable {
            id: page
            anchors.fill: parent
            anchors.margins: 4
            contentHeight: blocks.height
            clip: true
            interactive: contentHeight > height
            acceptedButtons: Qt.NoButton
            boundsBehavior: Flickable.StopAtBounds
            Controls.ScrollBar.vertical: Controls.ScrollBar {}
            Column {
                id: blocks
                width: page.width
                Repeater {
                    model: root.samples
                    Rich.MarkdownView {
                        required property var modelData
                        width: blocks.width
                        markdown: modelData.code
                        dark: root.dark
                        color: root.colors.text
                        codeBackground: root.codeBackground
                        syntaxPalette: root.syntaxPalette
                        monospaceFamily: root.codeFamily
                        font.family: root.codeFamily
                        font.pixelSize: 12
                        onEnsureVisibleRequested: area => {
                            const top = y + area.y;
                            if (top < page.contentY)
                                page.contentY = top;
                            else if (top + area.height > page.contentY + page.height)
                                page.contentY = top + area.height - page.height;
                        }
                    }
                }
            }
        }
        Text {
            anchors.centerIn: parent
            visible: !root.samples.length
            text: qsTr("No sample data")
            font.family: root.fontFamily
            font.pixelSize: 13
            color: root.colors.mutedText
        }
    }
}
