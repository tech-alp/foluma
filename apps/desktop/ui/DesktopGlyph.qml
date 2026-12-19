import QtQuick
import Qavsi.Icons
import Qavsi.Icons.Material

AppIcon {
    required property string symbol
    name: symbol ? "material:" + symbol : ""
    size: 23
}
