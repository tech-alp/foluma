pragma ComponentBehavior: Bound
import QtQuick
import Qt.labs.StyleKit as SK

// The button of a view. A view says what it is for and the host decides in ViewTheme how that role looks.
// Set role and theme where the button is declared: StyleKit keeps the variations of a finished control.
SK.Button {
    id: button

    enum Role {
        Primary,
        Normal,
        Quiet
    }
    required property ViewTheme theme
    property int role: ViewButton.Normal
    readonly property list<string> styleNames: role === ViewButton.Primary ? theme.buttonPrimary : role === ViewButton.Quiet ? theme.buttonQuiet : theme.buttonNormal

    flat: role === ViewButton.Quiet
    // The style brings its own face; the text of a view has the face of the document.
    font.family: theme.fontFamily
    SK.StyleVariation.variations: styleNames
    Keys.onReturnPressed: click()
    Keys.onEnterPressed: click()

    // A host that names no style gets this drawing: StyleKit without a style leaves a bare black label.
    Component.onCompleted: {
        if (styleNames.length)
            return;
        leftInset = rightInset = topInset = bottomInset = 0;
        topPadding = bottomPadding = 0;
        leftPadding = rightPadding = 12;
        background = surface.createObject(button);
        contentItem = label.createObject(button);
    }

    Component {
        id: surface
        Rectangle {
            readonly property bool pointed: button.hovered || button.down
            implicitHeight: 32
            radius: button.theme.radiusSmall
            color: button.role === ViewButton.Primary ? button.theme.actionPrimary : pointed ? button.theme.surfaceRaised : button.role === ViewButton.Normal ? button.theme.surfaceContainer : "transparent"
            opacity: !button.enabled ? 0.4 : button.role === ViewButton.Primary && pointed ? 0.9 : 1
            border.width: button.visualFocus ? 2 : button.role === ViewButton.Normal ? 1 : 0
            border.color: !button.visualFocus ? button.theme.outlineSubtle : button.role === ViewButton.Primary ? button.theme.contentPrimary : button.theme.actionPrimary
        }
    }
    Component {
        id: label
        Text {
            text: button.text
            textFormat: Text.PlainText
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            font.family: button.theme.fontFamily
            font.pixelSize: button.font.pixelSize
            font.weight: Font.DemiBold
            color: button.role === ViewButton.Primary ? button.theme.actionForeground : button.role === ViewButton.Quiet ? button.theme.actionPrimary : button.theme.contentPrimary
            opacity: button.enabled ? 1 : 0.4
        }
    }
}
