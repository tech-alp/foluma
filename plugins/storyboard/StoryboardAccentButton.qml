pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Foluma.Editor

// A compact affirmative action using the host's Material3 primary container.
SK.Button {
    id: button
    required property ViewTheme theme
    property string symbol: ""
    property int controlHeight: 32
    implicitHeight: controlHeight
    implicitWidth: buttonRow.implicitWidth + 20
    leftPadding: 10
    rightPadding: 10
    topPadding: 0
    bottomPadding: 0
    hoverEnabled: true
    opacity: enabled ? 1 : 0.45
    SK.StyleVariation.variations: ["square", "buttonExtraSmall", "ghostNeutral"]
    background: Rectangle {
        radius: button.theme.radiusSmall
        color: button.hovered || button.down ? Qt.tint(button.theme.selectionContainer, Qt.alpha(button.theme.actionPrimary, 0.10)) : button.theme.selectionContainer
        border.width: button.visualFocus ? 1 : 0
        border.color: button.theme.actionPrimary
    }
    contentItem: RowLayout {
        id: buttonRow
        spacing: 6
        ViewIcon {
            theme: button.theme
            visible: !!button.symbol
            symbol: button.symbol
            color: button.theme.selectionContent
            size: 16
        }
        Text {
            text: button.text
            textFormat: Text.PlainText
            font.family: button.theme.fontFamily
            font.pixelSize: 13
            font.weight: Font.DemiBold
            color: button.theme.selectionContent
        }
    }
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()
}
