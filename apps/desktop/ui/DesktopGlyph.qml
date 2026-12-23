import QtQuick
import Qavsi.Icons
// Not for this file: Qavsi controls draw their own check marks and arrows from it.
import Qavsi.Icons.Material
import Qavsi.Icons.Phosphor

// A Phosphor icon by its upstream name; the ending "-fill" or "-bold" picks that style, "-mirrored" turns it left to right.
AppIcon {
    id: glyph
    required property string symbol
    name: !symbol ? "" : symbol === "agent" ? "image:qrc:/qt/qml/Foluma/Desktop/icons/agent.svg" : "phosphor:" + symbol.replace(/-(fill|bold|mirrored)$/, "")
    filled: symbol.endsWith("-fill")
    weight: symbol.endsWith("-bold") ? Font.Bold : Font.Normal
    size: 23
    transform: Scale {
        origin.x: glyph.width / 2
        xScale: glyph.symbol.endsWith("-mirrored") ? -1 : 1
    }
}
