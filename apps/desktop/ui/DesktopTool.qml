pragma ComponentBehavior: Bound
import QtQuick
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import Qavsi.Icons.Material

SK.Button {
    id: tool
    property string symbol
    property string hint
    icon.name: symbol ? "material:" + symbol : ""
    display: text.length ? SK.Button.TextBesideIcon : SK.Button.IconOnly
    Accessible.name: hint || text
    SK.StyleVariation.variations: ["buttonSmall", "ghost"]
    contentItem: Material3ButtonContent {
        control: tool
    }
}
