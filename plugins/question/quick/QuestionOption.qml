pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic as Controls
import QtQuick.Shapes
import Foluma.Editor
import Foluma.Text as Rich

// One option of a question: its picture above the text, or beside it in a row.
Controls.AbstractButton {
    id: root
    required property ViewTheme theme
    required property string name
    required property string detail
    required property url picture
    required property size pictureSize
    property bool row: false
    property bool suggested: false
    readonly property bool hasPicture: picture.toString().length > 0
    readonly property real textWidth: width - leftPadding - rightPadding - (row && hasPicture ? 132 + 16 : 0)

    // The picture was pressed, to see it large.
    signal enlargeRequested

    leftPadding: 14
    rightPadding: 14
    topPadding: 12
    bottomPadding: 14
    checkable: false
    implicitHeight: contentItem.implicitHeight + topPadding + bottomPadding
    Accessible.role: Accessible.RadioButton
    Accessible.name: name
    Accessible.description: (suggested ? qsTr("Suggested") + ". " : "") + detail
    Accessible.checkable: true
    Accessible.checked: checked
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    Rich.MarkdownRenderer {
        id: detailText
        source: root.detail
        compact: true
        codeBackground: root.theme.surfaceRaised
        linkColor: root.theme.contentBody
        monospaceFamily: root.theme.codeFamily
    }
    background: Rectangle {
        radius: root.theme.radiusSmall
        color: root.checked ? root.theme.currentContainer : root.theme.surfaceCanvas
        border.width: root.checked ? 2 : 1
        border.color: root.checked ? root.theme.actionPrimary : root.hovered ? root.theme.connector : root.theme.outlineSubtle
        Rectangle {
            anchors.fill: parent
            anchors.margins: -4
            visible: root.visualFocus
            radius: root.theme.radiusSmall + 4
            color: "transparent"
            border.width: 2
            border.color: root.theme.actionPrimary
        }
    }
    contentItem: Item {
        readonly property real pictureSpace: root.hasPicture ? frame.height + 10 : 0
        implicitHeight: root.row ? Math.max(label.implicitHeight, frame.height) : pictureSpace + label.implicitHeight
        Item {
            id: frame
            readonly property real ratio: root.pictureSize.width > 0 && root.pictureSize.height > 0 ? root.pictureSize.width / root.pictureSize.height : 1.8
            visible: root.hasPicture
            x: root.row ? parent.width - width : 0
            y: root.row ? (parent.height - height) / 2 : 0
            width: root.row ? 132 : parent.width
            height: !visible ? 0 : Math.min(root.row ? 74 : 170, width / ratio)
            Image {
                anchors.centerIn: parent
                // A small picture keeps its size.
                width: Math.min(parent.width, parent.height * frame.ratio, root.pictureSize.width || parent.width)
                height: width / frame.ratio
                source: root.picture
                sourceSize: Qt.size(Math.ceil(width), Math.ceil(height))
                asynchronous: true
                Accessible.ignored: true
            }
            Controls.AbstractButton {
                id: enlarge
                objectName: root.objectName + "_enlarge"
                anchors.fill: parent
                // Also for an option that cannot be picked any more.
                enabled: true
                focusPolicy: Qt.TabFocus
                Accessible.name: qsTr("Enlarge the picture of %1").arg(root.name)
                onClicked: root.enlargeRequested()
                Keys.onReturnPressed: click()
                Keys.onEnterPressed: click()
                HoverHandler {
                    cursorShape: Qt.PointingHandCursor
                }
                background: Item {
                    Rectangle {
                        anchors.right: parent.right
                        width: 28
                        height: 28
                        radius: root.theme.radiusSmall
                        color: enlarge.hovered || enlarge.down ? root.theme.actionPrimary : root.theme.surfaceContainer
                        border.width: enlarge.visualFocus ? 2 : 1
                        border.color: enlarge.visualFocus ? root.theme.actionPrimary : root.theme.outlineSubtle
                        Shape {
                            anchors.centerIn: parent
                            width: 24
                            height: 24
                            scale: 0.7
                            preferredRendererType: Shape.CurveRenderer
                            ShapePath {
                                strokeWidth: 2.4
                                strokeColor: enlarge.hovered || enlarge.down ? root.theme.actionForeground : root.theme.contentPrimary
                                fillColor: "transparent"
                                capStyle: ShapePath.RoundCap
                                joinStyle: ShapePath.RoundJoin
                                PathSvg {
                                    path: "M14 4h6v6M20 4l-7 7M10 20H4v-6M4 20l7-7"
                                }
                            }
                        }
                    }
                }
            }
        }
        Column {
            id: label
            y: root.row ? (parent.height - implicitHeight) / 2 : parent.pictureSpace
            width: root.textWidth
            spacing: 4
            Item {
                width: parent.width
                height: !tag.visible ? title.implicitHeight : root.row ? Math.max(title.implicitHeight, tag.height) : tag.y + tag.height + 2
                Rectangle {
                    id: mark
                    y: (firstLine.height - height) / 2
                    width: 16
                    height: 16
                    radius: 8
                    color: "transparent"
                    border.width: root.checked ? 5 : 1.5
                    border.color: root.checked ? root.theme.actionPrimary : root.theme.connector
                    FontMetrics {
                        id: firstLine
                        font: title.font
                    }
                }
                Text {
                    id: title
                    x: 24
                    width: parent.width - x - (tag.visible && root.row ? tag.width + 8 : 0)
                    text: root.name
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    font.family: root.theme.fontFamily
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                    color: root.checked ? root.theme.currentContent : root.theme.contentPrimary
                }
                Rectangle {
                    id: tag
                    visible: root.suggested
                    // A narrow card has no room beside its name.
                    x: root.row ? parent.width - width : title.x
                    y: root.row ? 0 : title.implicitHeight + 4
                    width: tagText.implicitWidth + 14
                    height: tagText.implicitHeight + 4
                    radius: root.theme.radiusExtraSmall
                    color: root.checked ? root.theme.surfaceCanvas : root.theme.currentContainer
                    Text {
                        id: tagText
                        anchors.centerIn: parent
                        text: qsTr("Suggested")
                        font.family: root.theme.fontFamily
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        color: root.theme.currentContent
                    }
                }
            }
            Text {
                visible: !!root.detail
                x: root.row ? 24 : 0
                width: parent.width - x
                text: detailText.html
                textFormat: Text.RichText
                wrapMode: Text.Wrap
                font.family: root.theme.fontFamily
                font.pixelSize: 14
                color: root.theme.contentBody
            }
        }
    }
    HoverHandler {
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }
}
