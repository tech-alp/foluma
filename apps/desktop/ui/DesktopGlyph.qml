import QtQuick
import Qavsi.Icons
// Not for this file: Qavsi controls draw their own check marks and arrows from it.
import Qavsi.Icons.Material
import Qavsi.Icons.Phosphor

// A Phosphor icon by its upstream name; the ending "-fill" or "-bold" picks that style.
AppIcon {
    required property string symbol
    readonly property bool own: ["agent", "sidebar-left", "sidebar-right"].includes(symbol)
    name: !symbol ? "" : own ? "image:qrc:/qt/qml/Foluma/Desktop/icons/" + symbol + ".svg" : "phosphor:" + symbol.replace(/-(fill|bold)$/, "")
    filled: symbol.endsWith("-fill")
    weight: symbol.endsWith("-bold") ? Font.Bold : Font.Normal
    size: 23
}
