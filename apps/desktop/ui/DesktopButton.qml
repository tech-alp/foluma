import QtQuick
import Qt.labs.StyleKit as SK
// Loads the icons; the button names them only by text.
import Qavsi.Icons.Phosphor
import Qavsi.Material3.Style

// A button that carries a decision. The key one, at most one per surface, stands out in the accent colour.
// Set key and danger where the button is declared: StyleKit keeps the variations of a finished control.
SK.Button {
    id: button
    property bool key: false
    // Throws work away.
    property bool danger: false
    property string symbol
    icon.name: symbol ? "phosphor:" + symbol : ""
    SK.StyleVariation.variations: ["square", "buttonExtraSmall", danger ? (key ? "filledError" : "ghostError") : key ? "filled" : "ghostNeutral"]
    contentItem: Material3ButtonContent {
        control: button
    }
}
