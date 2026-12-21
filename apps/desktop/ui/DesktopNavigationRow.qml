pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qavsi.Material3.Theme

RowLayout {
    id: row
    required property Material3Theme theme
    required property string title
    property string subtitle
    property string symbol
    property string trailing
    property bool selected
    spacing: theme.spacingSmall
    Accessible.ignored: true

    DesktopGlyph {
        symbol: row.symbol
        visible: !!symbol
        size: 20
        color: row.selected ? row.theme.secondaryContainerForeground : row.theme.surfaceVariantForeground
    }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 0
        Text {
            Layout.fillWidth: true
            text: row.title
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font: row.theme.bodyLarge
            color: row.selected ? row.theme.secondaryContainerForeground : row.theme.surfaceForeground
        }
        Text {
            Layout.fillWidth: true
            visible: !!row.subtitle
            text: row.subtitle
            textFormat: Text.PlainText
            elide: Text.ElideRight
            font: row.theme.bodySmall
            color: row.selected ? row.theme.secondaryContainerForeground : row.theme.surfaceVariantForeground
        }
    }
    Text {
        visible: !!row.trailing
        text: row.trailing
        textFormat: Text.PlainText
        font: row.theme.labelMedium
        color: row.selected ? row.theme.secondaryContainerForeground : row.theme.surfaceVariantForeground
    }
}
