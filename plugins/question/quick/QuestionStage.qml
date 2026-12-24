pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Foluma.Editor
import Foluma.Text as Rich

// The picture of one option, as large as the window allows. Every option shows in the same place, so
// going from one to the next makes a small difference visible.
SK.Popup {
    id: root
    required property ViewTheme theme
    required property string title
    // {name, text, image, picture, size} of the options that have a picture.
    required property var options
    property int current: 0
    property int choice: -1
    property bool editable: true
    readonly property var option: options[current] ?? ({})
    signal picked(int index)

    function step(by: int): void {
        current = (current + by + options.length) % options.length;
    }

    objectName: "questionStage"
    parent: Controls.Overlay.overlay
    // Leaves the window buttons free.
    anchors.centerIn: parent
    width: (parent?.width ?? 0) - 64
    height: (parent?.height ?? 0) - 80
    modal: true
    dim: true
    focus: true
    padding: 0
    leftPadding: 0
    rightPadding: 0
    topPadding: 0
    bottomPadding: 0
    // The page behind steps back; its cut-off edges would draw the eye.
    Controls.Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, root.theme.dark ? 0.6 : 0.4)
    }
    onOpened: take.forceActiveFocus(Qt.PopupFocusReason)

    background: Rectangle {
        radius: root.theme.radius
        color: root.theme.surfaceCanvas
        border.width: 1
        border.color: root.theme.outlineSubtle
    }
    contentItem: ColumnLayout {
        spacing: 12
        Keys.onLeftPressed: root.step(-1)
        Keys.onRightPressed: root.step(1)
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 20
            Layout.rightMargin: 12
            Layout.topMargin: 12
            spacing: 12
            Text {
                Layout.fillWidth: true
                text: root.title
                textFormat: Text.PlainText
                elide: Text.ElideRight
                font.family: root.theme.fontFamily
                font.pixelSize: 16
                font.weight: Font.DemiBold
                color: root.theme.contentPrimary
                Accessible.role: Accessible.Heading
            }
            Text {
                objectName: "questionStageCount"
                text: (root.current + 1) + " / " + root.options.length
                font.family: root.theme.fontFamily
                font.pixelSize: 14
                color: root.theme.contentSecondary
            }
            ViewIconButton {
                size: 40
                iconSize: 20
                objectName: "questionStageClose"
                theme: root.theme
                hint: qsTr("Close")
                symbol: "x"
                onClicked: root.close()
            }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 20
            Layout.rightMargin: 20
            radius: root.theme.radius
            color: root.theme.surfaceContainer
            ViewIconButton {
                id: previous
                size: 40
                iconSize: 20
                objectName: "questionStagePrevious"
                x: 8
                anchors.verticalCenter: parent.verticalCenter
                visible: root.options.length > 1
                theme: root.theme
                hint: qsTr("Previous option")
                symbol: "caret-left"
                onClicked: root.step(-1)
            }
            Item {
                id: room
                anchors.fill: parent
                anchors.leftMargin: 56
                anchors.rightMargin: 56
                anchors.topMargin: 16
                anchors.bottomMargin: 16
                Image {
                    objectName: "questionStagePicture"
                    readonly property size natural: root.option.size ?? Qt.size(0, 0)
                    readonly property real ratio: natural.width > 0 && natural.height > 0 ? natural.width / natural.height : 1.8
                    // A drawing stays sharp at every size; a photo is not made larger than it is.
                    readonly property real limit: String(root.option.picture ?? "").toLowerCase().endsWith(".svg") || !natural.width ? Infinity : natural.width
                    anchors.centerIn: parent
                    width: Math.max(0, Math.min(room.width, room.height * ratio, limit))
                    height: width / ratio
                    source: root.option.picture ?? ""
                    sourceSize: Qt.size(Math.ceil(width * Screen.devicePixelRatio), Math.ceil(height * Screen.devicePixelRatio))
                    // Without a gap between two options.
                    retainWhileLoading: true
                    asynchronous: true
                    Accessible.role: Accessible.Graphic
                    Accessible.name: root.option.name ?? ""
                }
            }
            ViewIconButton {
                size: 40
                iconSize: 20
                objectName: "questionStageNext"
                x: parent.width - width - 8
                anchors.verticalCenter: parent.verticalCenter
                visible: root.options.length > 1
                theme: root.theme
                hint: qsTr("Next option")
                symbol: "caret-right"
                onClicked: root.step(1)
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 20
            Layout.rightMargin: 20
            Layout.bottomMargin: 20
            spacing: 20
            Column {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                spacing: 2
                Text {
                    objectName: "questionStageName"
                    width: parent.width
                    text: root.option.name ?? ""
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    font.family: root.theme.fontFamily
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                    color: root.theme.contentPrimary
                    onTextChanged: if (root.opened)
                        Accessible.announce(text, Accessible.Polite)
                }
                Text {
                    width: parent.width
                    visible: !!root.option.text
                    text: detail.html
                    textFormat: Text.RichText
                    wrapMode: Text.Wrap
                    font.family: root.theme.fontFamily
                    font.pixelSize: 15
                    color: root.theme.contentBody
                    Rich.MarkdownRenderer {
                        id: detail
                        source: root.option.text ?? ""
                        compact: true
                        codeBackground: root.theme.surfaceRaised
                        linkColor: root.theme.contentBody
                        monospaceFamily: root.theme.codeFamily
                    }
                }
            }
            Row {
                visible: root.width >= 640
                spacing: 8
                Repeater {
                    model: root.options.length
                    delegate: Controls.AbstractButton {
                        id: thumb
                        required property int index
                        readonly property var option: root.options[index] ?? ({})
                        objectName: "questionStageThumb_" + index
                        width: 84
                        height: 52
                        padding: 5
                        focusPolicy: Qt.ClickFocus
                        Accessible.name: option.name ?? ""
                        onClicked: root.current = index
                        contentItem: Image {
                            source: thumb.option.picture ?? ""
                            sourceSize: Qt.size(74 * Screen.devicePixelRatio, 42 * Screen.devicePixelRatio)
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                        }
                        background: Rectangle {
                            radius: root.theme.radiusSmall
                            color: root.theme.surfaceContainer
                            border.width: root.current === thumb.index ? 2 : 1
                            border.color: root.current === thumb.index ? root.theme.actionPrimary : root.theme.outlineSubtle
                        }
                    }
                }
            }
            ViewButton {
                id: take
                objectName: "questionStagePick"
                theme: root.theme
                role: ViewButton.Primary
                enabled: root.editable
                text: root.choice === root.option.index ? qsTr("Keep this one") : qsTr("Pick this one")
                onClicked: {
                    root.picked(root.option.index);
                    root.close();
                }
            }
        }
    }
}
