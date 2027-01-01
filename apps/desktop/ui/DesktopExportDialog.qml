pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs
import Qt.labs.StyleKit as SK
import Foluma.Editor as Editor

// Configuration is selected from the SDK descriptor catalog; a format needs no new UI code.
SK.Popup {
    id: root
    required property ViewerController controller
    required property DesktopTheme theme
    property Editor.DocumentSession document: null
    property string expectedRevision
    property string documentPath
    // The descriptor catalog is replaced as a whole on open; it has no editable rows.
    property list<var> formats: []
    property int selectedIndex: 0
    property string failure
    property bool exporting: false
    property var appearance: ({})
    readonly property bool visualMode: !!descriptor.visualInDesktop && layoutMode.currentIndex === 0
    readonly property var descriptor: formats[selectedIndex] ?? ({})
    readonly property bool currentSnapshot: document !== null && document === controller.model.document && expectedRevision === String(controller.model.revision) && documentPath === controller.path
    signal exported(string format)

    function begin(): void {
        formats = controller.exportFormats();
        selectedIndex = 0;
        layoutMode.currentIndex = 0;
        paper.currentIndex = 0;
        marginChoice.currentIndex = 1;
        document = controller.model.document;
        expectedRevision = String(controller.model.revision);
        documentPath = controller.path;
        failure = "";
        open();
    }
    function exportTo(destination: url): void {
        if (!currentSnapshot || exporting || !descriptor.id) {
            failure = qsTr("The document changed. Reopen Export.");
            return;
        }
        exporting = true;
        const size = descriptor.pageOptions && paper.currentIndex === 1 ? "letter" : "a4";
        const margin = descriptor.pageOptions ? [8, 16, 24][marginChoice.currentIndex] : 16;
        if (visualMode) {
            if (!controller.startVisualExport(descriptor.id, destination, size, margin, appearance)) {
                exporting = false;
                failure = controller.error;
            }
            return;
        }
        const success = controller.exportDocument(descriptor.id, destination, size, margin);
        exporting = false;
        if (success) {
            exported(descriptor.title);
            close();
        } else {
            failure = controller.error;
        }
    }

    objectName: "documentExportDialog"
    anchors.centerIn: parent
    width: Math.min(500, parent.width - 32)
    modal: true
    dim: true
    focus: true
    padding: 0
    topPadding: 0
    bottomPadding: 0
    closePolicy: exporting ? SK.Popup.NoAutoClose : SK.Popup.CloseOnEscape
    onOpened: cancel.forceActiveFocus(Qt.PopupFocusReason)
    onClosed: {
        document = null;
        failure = "";
    }
    Connections {
        target: root.controller
        function onVisualExportFinished(success: bool, message: string): void {
            if (!root.exporting)
                return;
            root.exporting = false;
            if (success) {
                root.exported(root.descriptor.title);
                root.close();
            } else {
                root.failure = message;
            }
        }
    }
    background: RaisedCard {
        theme: root.theme
    }

    contentItem: Item {
        implicitHeight: rows.implicitHeight + 2 * root.theme.spacingLarge
        ColumnLayout {
            id: rows
            anchors.fill: parent
            anchors.margins: root.theme.spacingLarge
            spacing: root.theme.spacingMedium
            Text {
                text: qsTr("Export document")
                textFormat: Text.PlainText
                color: root.theme.surfaceForeground
                font: root.theme.titleFont
                Layout.fillWidth: true
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Text {
                text: qsTr("Choose a format for the current document. A new file is created; the original stays unchanged.")
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font: root.theme.uiFont
                color: root.theme.surfaceVariantForeground
                Layout.fillWidth: true
            }
            GridLayout {
                columns: root.width >= 440 ? 2 : 1
                columnSpacing: root.theme.spacingMedium
                rowSpacing: root.theme.spacingSmall
                Layout.fillWidth: true
                Repeater {
                    model: root.formats
                    SK.RadioButton {
                        required property int index
                        required property var modelData
                        objectName: "exportFormat_" + modelData.id
                        checked: root.selectedIndex === index
                        enabled: !root.exporting
                        text: modelData.title
                        font: root.theme.uiStrongFont
                        Layout.fillWidth: true
                        Accessible.description: modelData.description
                        onClicked: {
                            root.selectedIndex = index;
                            root.failure = "";
                        }
                    }
                }
            }
            Text {
                objectName: "exportFormatDescription"
                text: root.visualMode ? qsTr("Actual editor pages as images. Not selectable text; unsupported visual blocks show labeled source.") : root.descriptor.description ?? ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                color: root.theme.surfaceVariantForeground
                font: root.theme.uiFont
                Layout.fillWidth: true
            }
            RowLayout {
                visible: !!root.descriptor.visualInDesktop
                spacing: root.theme.spacingMedium
                Layout.fillWidth: true
                Text {
                    text: qsTr("Layout")
                    textFormat: Text.PlainText
                    font: root.theme.uiStrongFont
                    color: root.theme.surfaceForeground
                }
                SK.ComboBox {
                    id: layoutMode
                    objectName: "exportLayoutMode"
                    enabled: !root.exporting
                    model: [qsTr("Editor appearance"), qsTr("Selectable text")]
                    currentIndex: 0
                    font: root.theme.uiFont
                    Layout.fillWidth: true
                    SK.StyleVariation.variations: ["comboBoxExtraSmall"]
                    Accessible.name: qsTr("Layout")
                }
            }
            Rectangle {
                implicitHeight: 1
                color: root.theme.outlineVariant
                visible: !!root.descriptor.pageOptions
                Layout.fillWidth: true
            }
            GridLayout {
                visible: !!root.descriptor.pageOptions
                columns: 2
                rowSpacing: root.theme.spacingSmall
                columnSpacing: root.theme.spacingMedium
                Layout.fillWidth: true
                Text {
                    text: qsTr("Paper size")
                    textFormat: Text.PlainText
                    font: root.theme.uiStrongFont
                    color: root.theme.surfaceForeground
                }
                SK.ComboBox {
                    id: paper
                    objectName: "exportPaperSize"
                    enabled: !root.exporting
                    model: ["A4", "Letter"]
                    font: root.theme.uiFont
                    Layout.fillWidth: true
                    SK.StyleVariation.variations: ["comboBoxExtraSmall"]
                    Accessible.name: qsTr("Paper size")
                }
                Text {
                    text: qsTr("Margins")
                    textFormat: Text.PlainText
                    font: root.theme.uiStrongFont
                    color: root.theme.surfaceForeground
                }
                SK.ComboBox {
                    id: marginChoice
                    objectName: "exportMargins"
                    enabled: !root.exporting
                    model: [qsTr("Narrow · 8 mm"), qsTr("Standard · 16 mm"), qsTr("Wide · 24 mm")]
                    currentIndex: 1
                    font: root.theme.uiFont
                    Layout.fillWidth: true
                    SK.StyleVariation.variations: ["comboBoxExtraSmall"]
                    Accessible.name: qsTr("Margins")
                }
            }
            Text {
                visible: !!root.failure || !root.currentSnapshot
                text: root.currentSnapshot ? root.failure : qsTr("The document changed. Reopen Export.")
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font: root.theme.uiFont
                color: root.theme.error
                Layout.fillWidth: true
            }
            RowLayout {
                spacing: root.theme.spacingSmall
                Layout.fillWidth: true
                Item {
                    Layout.fillWidth: true
                }
                DesktopButton {
                    id: cancel
                    text: qsTr("Cancel")
                    enabled: !root.exporting
                    onClicked: root.close()
                }
                DesktopButton {
                    objectName: "exportChooseDestination"
                    key: true
                    symbol: "export"
                    text: root.exporting ? qsTr("Rendering pages…") : qsTr("Choose destination…")
                    enabled: root.currentSnapshot && !!root.descriptor.id && !root.exporting
                    onClicked: {
                        if (root.documentPath)
                            destinationChooser.currentFolder = root.controller.documentFolder();
                        destinationChooser.open();
                    }
                }
            }
        }
    }
    FileDialog {
        id: destinationChooser
        objectName: "exportDestination"
        title: qsTr("Export to a new file")
        fileMode: FileDialog.SaveFile
        defaultSuffix: root.descriptor.suffix ?? ""
        nameFilters: root.descriptor.suffix ? [root.descriptor.title + " (*." + root.descriptor.suffix + ")"] : []
        options: FileDialog.DontConfirmOverwrite
        onAccepted: if (root.visible)
            root.exportTo(selectedFile)
    }
}
