pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

ViewIconButton {
    id: root
    property int count: 0
    size: 24
    iconSize: 15
    implicitWidth: Math.max(size, label.implicitWidth + 8)
    symbol: theme.icon ? "chat-circle-text" : count ? "" : "plus"
    hint: count ? qsTr("Show %n local comment(s)", "", count) : qsTr("Add local comment")
    focusPolicy: Qt.TabFocus
    readonly property bool emphasized: hovered || down
    ink: count ? emphasized ? theme.selectionContent : theme.actionContent : theme.contentSecondary
    contentItem: RowLayout {
        id: label
        spacing: 3
        ViewIcon {
            visible: !!root.symbol
            Layout.alignment: Qt.AlignVCenter
            theme: root.theme
            symbol: root.symbol
            size: root.iconSize
            color: root.ink
            Accessible.ignored: true
        }
        Text {
            visible: root.count > 0
            text: root.count.toLocaleString(Qt.locale(), "f", 0)
            font {
                family: root.theme.fontFamily
                pixelSize: 12
                weight: Font.DemiBold
            }
            color: root.ink
            Accessible.ignored: true
        }
    }
    horizontalPadding: Math.max(0, (width - label.implicitWidth) / 2)
    background: Rectangle {
        radius: root.theme.radiusSmall
        color: root.count ? root.emphasized ? root.theme.selectionContainer : root.theme.actionContainer : Qt.alpha(root.theme.contentPrimary, root.emphasized ? 0.10 : 0)
        border.width: root.visualFocus ? 2 : 0
        border.color: root.theme.actionPrimary
    }
}
