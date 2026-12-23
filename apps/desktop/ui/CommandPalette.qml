pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Theme
import "searchtext.js" as SearchText

// Finds a command by name and shows its keys.
SK.Popup {
    id: popup
    required property Material3Theme theme
    // { group, label, symbol, shortcut, run }. Rows of one group follow each other. The owner declares the
    // working Shortcut; here `shortcut` only names it.
    property var commands: []
    property var chosen: null
    readonly property int rowHeight: 48
    readonly property int groupHeight: 34

    readonly property var matches: {
        const terms = SearchText.key(search.text.trim()).split(/\s+/);
        const found = commands.filter(command => {
            const candidate = SearchText.key(command.group + " " + command.label);
            return terms.every(term => candidate.includes(term));
        });
        return found.map((command, index) => ({
                    command,
                    startsGroup: index === 0 || found[index - 1].group !== command.group
                }));
    }

    function choose(row: int): void {
        if (row < 0 || row >= matches.length)
            return;
        chosen = matches[row].command;
        close();
    }
    function step(delta: int): void {
        if (matches.length === 0)
            return;
        results.currentIndex = Math.max(0, Math.min(matches.length - 1, results.currentIndex + delta));
        results.positionViewAtIndex(results.currentIndex, ListView.Contain);
    }

    width: Math.min(640, parent.width - 32)
    x: Math.round((parent.width - width) / 2)
    // The top stays in place while the number of matches changes.
    y: Math.round(parent.height * 0.14)
    focus: true
    modal: true
    dim: true
    padding: 0
    closePolicy: SK.Popup.CloseOnEscape | SK.Popup.CloseOnPressOutside
    background: Rectangle {
        color: popup.theme.surfaceContainerHigh
        radius: popup.theme.radiusExtraLarge
        border.color: popup.theme.outlineVariant
    }
    onAboutToShow: {
        chosen = null;
        search.clear();
        results.currentIndex = 0;
        results.positionViewAtBeginning();
    }
    onOpened: search.forceActiveFocus()
    // The focus is back in the document here, so a command can move it.
    onClosed: chosen?.run()

    contentItem: ColumnLayout {
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: popup.theme.spacingLarge
            Layout.rightMargin: popup.theme.spacingLarge
            Layout.preferredHeight: 64
            spacing: popup.theme.spacingMedium
            DesktopGlyph {
                symbol: "search"
                size: 20
                color: popup.theme.surfaceVariantForeground
            }
            SK.TextField {
                id: search
                objectName: "commandPaletteSearch"
                Layout.fillWidth: true
                Accessible.name: placeholderText
                placeholderText: qsTr("Search commands")
                SK.StyleVariation.variations: ["textFieldFilledExtraSmall"]
                background: Item {}
                font: popup.theme.bodyLarge
                color: popup.theme.surfaceForeground
                placeholderTextColor: popup.theme.surfaceVariantForeground
                leftPadding: 0
                rightPadding: 0
                onTextChanged: {
                    results.currentIndex = popup.matches.length ? 0 : -1;
                    results.positionViewAtBeginning();
                }
                onAccepted: popup.choose(results.currentIndex)
                Keys.priority: Keys.BeforeItem
                Keys.onPressed: event => {
                    if (event.key === Qt.Key_Up || event.key === Qt.Key_Down) {
                        popup.step(event.key === Qt.Key_Up ? -1 : 1);
                        event.accepted = true;
                    }
                }
            }
            Text {
                text: ownKeys.nativeText
                font: popup.theme.labelMedium
                color: popup.theme.surfaceVariantForeground
                Accessible.ignored: true
                // Named only, like the keys of the rows.
                Shortcut {
                    id: ownKeys
                    enabled: false
                    sequence: "Ctrl+Shift+P"
                }
            }
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: popup.theme.outlineVariant
        }
        ListView {
            id: results
            objectName: "commandPaletteResults"
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            Layout.topMargin: 4
            Layout.bottomMargin: 12
            Layout.preferredHeight: Math.min(popup.parent.height * 0.6, count * popup.rowHeight + popup.matches.filter(match => match.startsGroup).length * popup.groupHeight)
            visible: count > 0
            clip: true
            model: popup.matches
            boundsBehavior: Flickable.StopAtBounds
            SK.ScrollBar.vertical: SK.ScrollBar {}
            delegate: Column {
                id: entry
                required property int index
                required property var modelData
                width: results.width
                Text {
                    visible: entry.modelData.startsGroup
                    height: popup.groupHeight
                    leftPadding: 16
                    bottomPadding: 6
                    verticalAlignment: Text.AlignBottom
                    text: entry.modelData.command.group
                    textFormat: Text.PlainText
                    font: popup.theme.labelMedium
                    color: popup.theme.surfaceVariantForeground
                }
                SK.ItemDelegate {
                    id: row
                    objectName: "command_" + entry.index
                    width: parent.width
                    height: popup.rowHeight
                    leftPadding: 16
                    rightPadding: 16
                    text: entry.modelData.command.label
                    highlighted: results.currentIndex === entry.index
                    Accessible.selected: highlighted
                    Accessible.description: keys.nativeText
                    background: Rectangle {
                        color: row.highlighted ? popup.theme.secondaryContainer : row.hovered ? popup.theme.surfaceVariant : "transparent"
                        radius: popup.theme.radiusMedium
                    }
                    contentItem: DesktopNavigationRow {
                        theme: popup.theme
                        symbol: entry.modelData.command.symbol
                        title: row.text
                        trailing: keys.nativeText
                        selected: row.highlighted
                    }
                    onClicked: popup.choose(entry.index)
                    // Never active; it only turns the sequence into the text of this platform.
                    Shortcut {
                        id: keys
                        enabled: false
                        sequence: entry.modelData.command.shortcut ?? ""
                    }
                }
            }
        }
        Text {
            Layout.margins: popup.theme.spacingLarge
            visible: results.count === 0
            text: qsTr("No matching commands")
            font: popup.theme.bodyMedium
            color: popup.theme.surfaceVariantForeground
        }
    }
}
