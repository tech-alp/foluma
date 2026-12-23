import QtQuick
import Qavsi.Icons
// Not for this file: Qavsi controls draw their own check marks and arrows from it.
import Qavsi.Icons.Material
import "icons.js" as Icons

AppIcon {
    required property string symbol
    name: Icons.source(symbol)
    size: 23
}
