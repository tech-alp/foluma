pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Foluma.Editor as Editor

SK.Popup {
    id: root
    required property ViewerController controller
    required property DesktopTheme theme
    property Editor.DocumentSession document: null
    property string checkedRevision
    property string dictionary
    property string failure
    property bool truncated: false
    property list<var> issues: []
    property list<string> dictionaries: []
    readonly property bool currentSnapshot: document !== null && document === controller.model.document && checkedRevision === String(document.revision)
    readonly property var selectedIssue: issues[issueList.currentIndex] ?? ({})
    signal selectBlock(string blockId)
    objectName: "documentSpellingDialog"
    anchors.centerIn: parent
    width: Math.min(550, parent.width - 32)
    modal: true
    dim: true
    focus: true
    padding: 0
    closePolicy: SK.Popup.CloseOnEscape
    background: RaisedCard {
        theme: root.theme
    }

    function languageCode(index: int): string {
        const variants = index === 0 ? ["tr", "tr_TR", "tr-TR"] : ["en_US", "en-US", "en", "en_GB", "en-GB"];
        return variants.find(code => dictionaries.includes(code)) ?? "";
    }
    function begin(): void {
        document = controller.model.document;
        checkedRevision = "";
        issues = [];
        failure = "";
        dictionaries = controller.spellingDictionaries();
        languageChoice.currentIndex = Qt.uiLanguage === "tr" ? 0 : 1;
        open();
        refresh();
    }
    function refresh(): void {
        debounce.stop();
        dictionary = languageCode(languageChoice.currentIndex);
        if (!document || document !== controller.model.document)
            return;
        checkedRevision = String(document.revision);
        if (!dictionary) {
            issues = [];
            failure = qsTr("This dictionary is unavailable on this device.");
            truncated = false;
            return;
        }
        const report = controller.checkSpelling(dictionary);
        issues = report.items ?? [];
        failure = report.error ?? "";
        truncated = !!report.truncated;
        issueList.currentIndex = issues.length > 0 ? 0 : -1;
    }
    function applySelected(): void {
        if (!currentSnapshot || !selectedIssue.word || !suggestion.currentText || selectedIssue.rawOffset < 0)
            return;
        if (controller.applySpellingSuggestion(document, document.revision, dictionary, selectedIssue.blockId, selectedIssue.rawOffset, selectedIssue.word, suggestion.currentText))
            refresh();
        else
            failure = controller.error;
    }
    onClosed: {
        debounce.stop();
        document = null;
        issues = [];
        checkedRevision = "";
    }
    onCurrentSnapshotChanged: {
        if (opened && !currentSnapshot)
            debounce.restart();
    }
    Connections {
        target: root.controller
        function onModelChanged(): void {
            if (root.opened && root.document !== root.controller.model.document)
                root.close();
        }
    }
    Timer {
        id: debounce
        interval: 350
        repeat: false
        onTriggered: root.refresh()
    }
    contentItem: Item {
        implicitHeight: rows.implicitHeight + 2 * root.theme.spacingLarge
        ColumnLayout {
            id: rows
            anchors.fill: parent
            anchors.margins: root.theme.spacingLarge
            spacing: root.theme.spacingMedium
            Text {
                text: qsTr("Check spelling")
                color: root.theme.surfaceForeground
                font: root.theme.titleFont
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Text {
                Layout.fillWidth: true
                text: qsTr("Review suggestions for the open document. Code and technical identifiers are skipped; changes are never automatic.")
                color: root.theme.surfaceVariantForeground
                font: root.theme.uiFont
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: root.theme.spacingMedium
                Text {
                    text: qsTr("Dictionary")
                    color: root.theme.surfaceForeground
                    font: root.theme.uiStrongFont
                }
                SK.ComboBox {
                    id: languageChoice
                    objectName: "spellingLanguage"
                    Layout.fillWidth: true
                    model: [qsTr("Turkish"), qsTr("English")]
                    font: root.theme.uiFont
                    SK.StyleVariation.variations: ["comboBoxExtraSmall"]
                    Accessible.name: qsTr("Dictionary")
                    onActivated: root.refresh()
                }
                DesktopButton {
                    objectName: "spellingRefresh"
                    text: qsTr("Check")
                    symbol: "arrow-clockwise"
                    onClicked: root.refresh()
                }
            }
            Text {
                Layout.fillWidth: true
                objectName: "spellingSummary"
                text: root.failure ? root.failure : !root.currentSnapshot ? qsTr("Checking the updated document…") : root.issues.length === 0 ? qsTr("No spelling suggestions.") : qsTr("Suggestions: %1%2").arg(root.issues.length).arg(root.truncated ? qsTr(" (limited report)") : "")
                color: root.failure ? root.theme.error : root.theme.surfaceVariantForeground
                font: root.theme.uiFont
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(218, Math.max(48, issueList.contentHeight + 2 * root.theme.spacingSmall))
                color: root.theme.surfaceContainer
                radius: root.theme.radiusMedium
                clip: true
                ListView {
                    id: issueList
                    objectName: "spellingIssues"
                    anchors.fill: parent
                    anchors.margins: root.theme.spacingSmall
                    model: root.issues
                    spacing: 2
                    clip: true
                    currentIndex: -1
                    SK.ScrollBar.vertical: SK.ScrollBar {}
                    delegate: Rectangle {
                        id: row
                        required property int index
                        required property var modelData
                        width: issueList.width
                        height: details.implicitHeight + 2 * root.theme.spacingSmall
                        radius: root.theme.radiusSmall
                        color: issueList.currentIndex === index ? root.theme.secondaryContainer : root.theme.transparent
                        Accessible.role: Accessible.ListItem
                        Accessible.name: modelData.word
                        Accessible.description: modelData.context ?? ""
                        Accessible.onPressAction: issueList.currentIndex = index
                        TapHandler {
                            onTapped: issueList.currentIndex = row.index
                        }
                        Column {
                            id: details
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.top: parent.top
                            anchors.margins: root.theme.spacingSmall
                            spacing: 3
                            Text {
                                text: row.modelData.word
                                color: root.theme.surfaceForeground
                                font: root.theme.uiStrongFont
                                textFormat: Text.PlainText
                            }
                            Text {
                                width: parent.width
                                text: row.modelData.context ?? ""
                                visible: !!text
                                color: root.theme.surfaceVariantForeground
                                font: root.theme.uiFont
                                elide: Text.ElideRight
                                textFormat: Text.PlainText
                            }
                        }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                visible: !!root.selectedIssue.word
                Text {
                    text: qsTr("Suggestion")
                    color: root.theme.surfaceForeground
                    font: root.theme.uiStrongFont
                }
                SK.ComboBox {
                    id: suggestion
                    objectName: "spellingSuggestion"
                    model: root.selectedIssue.suggestions ?? []
                    Layout.fillWidth: true
                    font: root.theme.uiFont
                    SK.StyleVariation.variations: ["comboBoxExtraSmall"]
                    Accessible.name: qsTr("Suggestion")
                }
            }
            Text {
                Layout.fillWidth: true
                visible: !!root.selectedIssue.word && root.selectedIssue.rawOffset < 0
                text: qsTr("Edit this formatted or ambiguous occurrence manually.")
                color: root.theme.surfaceVariantForeground
                font: root.theme.uiFont
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: root.theme.spacingSmall
                DesktopButton {
                    objectName: "spellingShowBlock"
                    text: qsTr("Show block")
                    enabled: root.currentSnapshot && !!root.selectedIssue.blockId
                    onClicked: {
                        const blockId = root.selectedIssue.blockId;
                        root.close();
                        root.selectBlock(blockId);
                    }
                }
                Item {
                    Layout.fillWidth: true
                }
                DesktopButton {
                    text: qsTr("Close")
                    onClicked: root.close()
                }
                DesktopButton {
                    objectName: "spellingApply"
                    key: true
                    text: qsTr("Apply suggestion")
                    enabled: root.currentSnapshot && root.selectedIssue.rawOffset >= 0 && !!suggestion.currentText
                    onClicked: root.applySelected()
                }
            }
        }
    }
}
