pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs
import Qt.labs.StyleKit as SK
import Foluma.Editor as Editor

SK.Popup {
    id: root
    required property ViewerController controller
    required property DesktopTheme theme
    property bool unpackMode: false
    property Editor.DocumentSession document: null
    property string expectedPath
    property string expectedRevision
    property list<string> assets: []
    property url zipFile
    property url parentFolder
    property string failure
    property string completed
    readonly property bool currentSnapshot: document !== null && document === controller.model.document && expectedRevision === String(document.revision) && !document.dirty && !!controller.path && !!expectedPath && expectedPath === controller.archiveDocumentPath()
    signal notice(string message)
    objectName: "projectPackageDialog"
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

    function begin(unpack: bool): void {
        unpackMode = unpack;
        document = controller.model.document;
        expectedRevision = String(document.revision);
        expectedPath = controller.archiveDocumentPath();
        assets = [];
        zipFile = "";
        parentFolder = "";
        folderName.text = "";
        failure = "";
        completed = "";
        open();
    }
    function acceptAssets(files: list<url>): void {
        if (!currentSnapshot) {
            failure = qsTr("Save the current Markdown document and reopen this dialog.");
            return;
        }
        const chosen = Array.from(assets);
        for (const file of files) {
            const relative = controller.archiveAssetPath(file);
            if (!relative) {
                failure = qsTr("Only existing regular non-Markdown files inside this document’s folder can be included.");
                return;
            }
            if (!chosen.includes(relative))
                chosen.push(relative);
        }
        assets = chosen;
        failure = "";
    }
    function packTo(destination: url): void {
        if (!currentSnapshot) {
            failure = qsTr("Save the current Markdown document and reopen this dialog.");
            return;
        }
        if (controller.packProject(document, document.revision, expectedPath, assets, destination)) {
            failure = "";
            completed = qsTr("Project ZIP created. The source files were not changed.");
            notice(completed);
        } else {
            failure = controller.error;
        }
    }
    function unpack(): void {
        const path = controller.unpackProject(zipFile, parentFolder, folderName.text);
        if (path) {
            failure = "";
            completed = qsTr("Extracted document: %1").arg(path);
            notice(qsTr("Project ZIP unpacked"));
        } else {
            failure = controller.error;
        }
    }
    onClosed: document = null
    contentItem: Item {
        implicitHeight: rows.implicitHeight + 2 * root.theme.spacingLarge
        ColumnLayout {
            id: rows
            anchors.fill: parent
            anchors.margins: root.theme.spacingLarge
            spacing: root.theme.spacingMedium
            Text {
                text: root.unpackMode ? qsTr("Unpack project ZIP") : qsTr("Package project ZIP")
                color: root.theme.surfaceForeground
                font: root.theme.titleFont
                Accessible.role: Accessible.Heading
                Accessible.name: text
            }
            Text {
                Layout.fillWidth: true
                text: root.unpackMode ? qsTr("Extract one Markdown document and its assets into a new folder. Existing folders and files are never replaced.") : qsTr("Include the saved Markdown file and only the assets you choose. No folder scan or automatic saving.")
                color: root.theme.surfaceVariantForeground
                font: root.theme.uiFont
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
            }
            ColumnLayout {
                visible: !root.unpackMode
                Layout.fillWidth: true
                spacing: root.theme.spacingSmall
                Text {
                    Layout.fillWidth: true
                    text: root.controller.path.split("/").pop() || qsTr("No saved document")
                    font: root.theme.uiStrongFont
                    color: root.theme.surfaceForeground
                    textFormat: Text.PlainText
                    elide: Text.ElideMiddle
                }
                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: qsTr("Selected assets: %1").arg(root.assets.length)
                        color: root.theme.surfaceForeground
                        font: root.theme.uiStrongFont
                    }
                    Item {
                        Layout.fillWidth: true
                    }
                    DesktopButton {
                        objectName: "packageChooseAssets"
                        symbol: "plus"
                        text: qsTr("Choose files…")
                        enabled: root.currentSnapshot && !root.completed
                        onClicked: {
                            assetChooser.currentFolder = root.controller.documentFolder();
                            assetChooser.open();
                        }
                    }
                    DesktopButton {
                        text: qsTr("Clear")
                        enabled: root.assets.length > 0 && !root.completed
                        onClicked: root.assets = []
                    }
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.min(168, Math.max(48, selectedAssets.contentHeight + 2 * root.theme.spacingSmall))
                    radius: root.theme.radiusMedium
                    color: root.theme.surfaceContainer
                    clip: true
                    Text {
                        anchors.centerIn: parent
                        visible: root.assets.length === 0
                        color: root.theme.surfaceVariantForeground
                        font: root.theme.uiFont
                        text: qsTr("No assets selected")
                    }
                    ListView {
                        id: selectedAssets
                        objectName: "packageAssets"
                        anchors.fill: parent
                        anchors.margins: root.theme.spacingSmall
                        model: root.assets
                        clip: true
                        spacing: 4
                        SK.ScrollBar.vertical: SK.ScrollBar {}
                        delegate: Text {
                            required property string modelData
                            width: selectedAssets.width
                            text: modelData
                            textFormat: Text.PlainText
                            color: root.theme.surfaceForeground
                            font: root.theme.uiFont
                            elide: Text.ElideMiddle
                        }
                    }
                }
            }
            ColumnLayout {
                visible: root.unpackMode
                Layout.fillWidth: true
                spacing: root.theme.spacingSmall
                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        Layout.fillWidth: true
                        text: root.zipFile.toString() ? decodeURIComponent(root.zipFile.toString().split("/").pop()) : qsTr("No ZIP selected")
                        font: root.theme.uiStrongFont
                        color: root.theme.surfaceForeground
                        textFormat: Text.PlainText
                        elide: Text.ElideMiddle
                    }
                    DesktopButton {
                        objectName: "unpackChooseZip"
                        text: qsTr("Choose ZIP…")
                        enabled: !root.completed
                        onClicked: archiveChooser.open()
                    }
                }
                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        Layout.fillWidth: true
                        text: root.parentFolder.toString() ? decodeURIComponent(root.parentFolder.toString().split("/").pop()) : qsTr("No destination parent selected")
                        font: root.theme.uiFont
                        color: root.theme.surfaceVariantForeground
                        textFormat: Text.PlainText
                        elide: Text.ElideMiddle
                    }
                    DesktopButton {
                        objectName: "unpackChooseParent"
                        text: qsTr("Choose folder…")
                        enabled: !root.completed
                        onClicked: folderChooser.open()
                    }
                }
                SK.TextField {
                    id: folderName
                    objectName: "unpackFolderName"
                    Layout.fillWidth: true
                    placeholderText: qsTr("New folder name")
                    font: root.theme.uiFont
                    enabled: !root.completed
                    Accessible.name: placeholderText
                }
            }
            Text {
                Layout.fillWidth: true
                objectName: "packageStatus"
                visible: !!root.failure || !!root.completed || (!root.unpackMode && !root.currentSnapshot)
                text: root.failure || root.completed || qsTr("Save the current Markdown document and reopen this dialog.")
                color: root.failure || (!root.unpackMode && !root.currentSnapshot) ? root.theme.error : root.theme.surfaceForeground
                font: root.theme.uiFont
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }
            RowLayout {
                Layout.fillWidth: true
                Item {
                    Layout.fillWidth: true
                }
                DesktopButton {
                    text: qsTr("Close")
                    onClicked: root.close()
                }
                DesktopButton {
                    objectName: "packageSubmit"
                    key: true
                    symbol: "export"
                    text: root.unpackMode ? qsTr("Unpack") : qsTr("Choose ZIP destination…")
                    enabled: !root.completed && (root.unpackMode ? !!root.zipFile.toString() && !!root.parentFolder.toString() && !!folderName.text.trim() : root.currentSnapshot)
                    onClicked: {
                        if (root.unpackMode)
                            root.unpack();
                        else {
                            destinationChooser.currentFolder = root.controller.documentFolder();
                            destinationChooser.open();
                        }
                    }
                }
            }
        }
    }
    FileDialog {
        id: assetChooser
        objectName: "packageAssetChooser"
        title: qsTr("Choose assets inside the document folder")
        fileMode: FileDialog.OpenFiles
        onAccepted: root.acceptAssets(selectedFiles)
    }
    FileDialog {
        id: destinationChooser
        objectName: "packageDestination"
        title: qsTr("Create new project ZIP")
        fileMode: FileDialog.SaveFile
        nameFilters: [qsTr("ZIP archives (*.zip)")]
        defaultSuffix: "zip"
        onAccepted: root.packTo(selectedFile)
    }
    FileDialog {
        id: archiveChooser
        objectName: "unpackArchiveChooser"
        title: qsTr("Choose project ZIP")
        nameFilters: [qsTr("ZIP archives (*.zip)")]
        onAccepted: {
            root.zipFile = selectedFile;
            root.failure = "";
        }
    }
    FolderDialog {
        id: folderChooser
        objectName: "unpackParentChooser"
        title: qsTr("Choose parent for the new folder")
        onAccepted: {
            root.parentFolder = selectedFolder;
            root.failure = "";
        }
    }
}
