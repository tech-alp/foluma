pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Icons.Material
import Qavsi.Material3.Style
import Qavsi.Material3.Theme
import "searchtext.js" as SearchText

SK.Popup {
    id: popup
    required property var plans
    required property Material3Theme theme
    signal planRequested(int index)

    width: Math.min(640, parent.width - 32)
    anchors.centerIn: parent
    focus: true
    modal: true
    closePolicy: SK.Popup.CloseOnEscape | SK.Popup.CloseOnPressOutside
    dim: true
    padding: 0
    background: Rectangle {
        color: popup.theme.surfaceContainerHigh
        radius: popup.theme.radiusExtraLarge
        border.color: popup.theme.outlineVariant
    }

    readonly property var matches: {
        const terms = SearchText.key(search.text.trim()).split(/\s+/);
        const results = [];
        for (let i = 0; i < plans.length; ++i) {
            const plan = plans[i];
            const candidate = SearchText.key([plan.heading, plan.title, plan.folder, plan.path].join(" "));
            if (terms.every(term => candidate.includes(term)))
                results.push({
                    plan,
                    index: i
                });
        }
        return results;
    }

    function choose(row: int): void {
        if (row >= 0 && row < matches.length) {
            const index = matches[row].index;
            close();
            planRequested(index);
        }
    }

    function step(delta: int): void {
        if (matches.length > 0) {
            results.currentIndex = Math.max(0, Math.min(matches.length - 1, results.currentIndex + delta));
            results.positionViewAtIndex(results.currentIndex, ListView.Contain);
        }
    }

    onOpened: {
        search.clear();
        results.currentIndex = 0;
        results.positionViewAtBeginning();
        search.forceActiveFocus();
    }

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
                objectName: "quickPlanSearch"
                Layout.fillWidth: true
                Accessible.name: qsTr("Search open plans")
                placeholderText: qsTr("Search plans…")
                font: popup.theme.bodyLarge
                background: Item {}
                SK.StyleVariation.variations: ["textFieldFilledExtraSmall"]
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
            SK.Button {
                id: closeButton
                objectName: "quickPlanClose"
                text: qsTr("Esc")
                SK.StyleVariation.variations: ["buttonExtraSmall", "outline"]
                contentItem: Material3ButtonContent {
                    control: closeButton
                }
                Accessible.name: qsTr("Close plan search")
                onClicked: popup.close()
            }
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: popup.theme.outlineVariant
        }

        SK.Label {
            Layout.leftMargin: popup.theme.spacingLarge
            Layout.topMargin: popup.theme.spacingMedium
            Layout.bottomMargin: popup.theme.spacingSmall
            visible: results.count > 0
            text: qsTr("Open plans")
            font: popup.theme.labelMedium
            color: popup.theme.primary
        }

        ListView {
            id: results
            objectName: "quickPlanResults"
            Layout.fillWidth: true
            Layout.leftMargin: popup.theme.spacingSmall
            Layout.rightMargin: popup.theme.spacingSmall
            Layout.bottomMargin: popup.theme.spacingMedium
            Layout.preferredHeight: Math.min(count, 6) * 56 + Math.max(0, Math.min(count, 6) - 1) * spacing
            spacing: popup.theme.spacingUnit
            visible: count > 0
            clip: true
            model: popup.matches
            boundsBehavior: Flickable.StopAtBounds
            SK.ScrollBar.vertical: SK.ScrollBar {}

            delegate: SK.ItemDelegate {
                id: row
                required property int index
                required property var modelData
                objectName: "quickPlanResult_" + index
                width: results.width
                height: 56
                text: modelData.plan.heading || modelData.plan.title
                readonly property string location: modelData.plan.folder ? modelData.plan.folder + " / " + modelData.plan.title : modelData.plan.title
                Accessible.name: text + ", " + location
                Accessible.description: modelData.plan.path
                highlighted: results.currentIndex === index
                Accessible.selected: highlighted
                background: Rectangle {
                    color: row.highlighted ? popup.theme.secondaryContainer : row.hovered ? popup.theme.surfaceVariant : "transparent"
                    radius: height / 2
                    border.width: row.visualFocus ? 1 : 0
                    border.color: popup.theme.primary
                }
                leftPadding: popup.theme.spacingMedium
                rightPadding: popup.theme.spacingMedium
                SK.StyleVariation.variations: ["listTwoLine"]
                contentItem: DesktopNavigationRow {
                    theme: popup.theme
                    symbol: "description"
                    title: row.text
                    subtitle: row.location
                    trailing: row.highlighted ? "↵" : ""
                    selected: row.highlighted
                }
                onClicked: popup.choose(index)
            }
        }

        SK.Label {
            Layout.fillWidth: true
            Layout.margins: popup.theme.spacingLarge
            visible: results.count === 0
            text: qsTr("No matching open plans")
            color: popup.theme.surfaceVariantForeground
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: 1
            color: popup.theme.outlineVariant
        }

        SK.Label {
            Layout.alignment: Qt.AlignRight
            Layout.rightMargin: popup.theme.spacingLarge
            Layout.topMargin: popup.theme.spacingSmall
            Layout.bottomMargin: popup.theme.spacingMedium
            text: qsTr("↑ ↓  Select     ↵  Open")
            font: popup.theme.labelMedium
            color: popup.theme.surfaceVariantForeground
        }
    }
}
