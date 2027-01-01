import QtQuick

// The look of a document and of every plugin view in it. The host fills it once in DocumentView.viewTheme;
// a view takes its colours, faces and corners only from here. The defaults suit a light host.
QtObject {
    property bool dark: false
    property string fontFamily: Application.font.family
    property string codeFamily: "Menlo"
    // Corner of a surface and of the cards on it.
    property int radius: 12
    // Corner of a button, field or row on a card.
    property int radiusSmall: 8
    // Corner of a tag or check box.
    property int radiusExtraSmall: 4
    property color surfaceCanvas: "#f7f9fc"
    property color surfaceContainer: "#ffffff"
    property color surfaceRaised: "#eef3fa"
    // A neutral matte around aspect-fitted media, intentionally independent of UI light/dark surfaces.
    property color mediaMatte: "#101010"
    property color outlineSubtle: "#dfe5ee"
    property color contentPrimary: "#1e2c45"
    // Running text; contentPrimary is for titles and items.
    property color contentBody: contentPrimary
    property color contentSecondary: "#5f6e85"
    property color connector: "#9ca9bd"
    property color actionPrimary: "#0866ff"
    // Text and marks on actionPrimary and statusSuccess.
    property color actionForeground: "#ffffff"
    // Selected text and items.
    property color actionContainer: "#eaf2ff"
    property color actionContent: "#005be8"
    // The one step or item a view is at.
    property color currentContainer: "#d6e3ff"
    property color currentContent: "#001b3e"
    // The item the user picked on a map, beside items in currentContainer.
    property color selectionContainer: "#adc8ff"
    property color selectionContent: "#001b3e"
    property color statusSuccess: "#218b59"
    property color statusSuccessContainer: "#e2f3ea"
    property color statusSuccessContent: "#176b43"
    // A task underway is neither completed nor an error.
    property color statusActiveContainer: actionContainer
    property color statusActiveContent: actionContent
    property color statusWarning: "#a65c00"
    property color statusWarningContainer: "#fff0d5"
    // Code colours by KSyntaxHighlighting text style; see MarkdownRenderer.syntaxPalette.
    property var syntaxPalette: ({})
    // StyleKit variations of each ViewButton role, filled by a host that has a style. No view reads them.
    property list<string> buttonPrimary
    property list<string> buttonNormal
    property list<string> buttonQuiet
    // Draws a ViewIcon from the `symbol`, `size` and `color` of its parent. Filled by a host with an icon set.
    property Component icon
    // The surface of a ViewCard, and the tooltip of a ViewIconButton: a ToolTip whose text and parent the button sets.
    property Component card
    property Component tip
}
