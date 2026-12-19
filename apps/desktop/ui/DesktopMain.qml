pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import Qavsi.Material3.Theme

SK.ApplicationWindow {
    id: window
    required property ViewerController controller
    property QtObject windowKitAgent: null
    property bool windowKitActive: false
    readonly property bool showCustomWindowControls: windowKitActive && Qt.platform.os !== "osx"
    readonly property int navWidth: Math.max(198, Math.min(250, Math.round(width * 0.175)))
    readonly property string fileName: controller.path.split("/").pop() || qsTr("No file open")
    readonly property bool hasConversation: controller.review.hasDrafts || controller.review.messages.length > 0
    property bool showNavigation: true
    property bool showConversation: true
    property bool allowClose: false
    property string pendingAction
    property url pendingUrl
    // Keep the shell and every StyleKit control on the same generated palette.
    readonly property color brandSeed: "#a7e9c8"
    readonly property Material3Style materialStyle: Material3Style {
        themeName: "Dark"
        darkTokens: Material3Theme {
            dark: true
            dynamicColors: true
            seedColor: window.brandSeed
            scheme: MaterialColorScheme.TonalSpot
        }
    }
    SK.StyleKit.style: materialStyle
    SK.StyleKit.transitionsEnabled: !materialStyle.effectiveReducedMotion
    visible: false
    title: qsTr("Fomula · %1").arg(fileName) + (controller.pendingChanges ? " *" : "")
    color: materialStyle.tokens.surfaceDim
    topPadding: 0
    minimumWidth: 1080
    minimumHeight: 620
    width: Qt.platform.pluginName === "offscreen" ? 1586 : Math.min(1586, Screen.desktopAvailableWidth - 50)
    height: Qt.platform.pluginName === "offscreen" ? 992 : Math.min(992, Screen.desktopAvailableHeight - 60)
    flags: !windowKitAgent && Qt.platform.pluginName === "cocoa" ? Qt.Window | Qt.ExpandedClientAreaHint | Qt.NoTitleBarBackgroundHint : Qt.Window

    function requestAction(action: string, url: url): void {
        pendingAction = action;
        pendingUrl = url;
        if (controller.pendingChanges || hasConversation)
            confirm.open();
        else
            continueAction(false);
    }
    function continueAction(saveFirst: bool): void {
        confirm.close();
        if (saveFirst && !controller.save())
            return;
        if (pendingAction === "close") {
            allowClose = true;
            window.close();
        } else if (pendingAction === "reload") {
            controller.reload(true);
        } else {
            controller.openUrl(pendingUrl, true);
        }
    }
    onClosing: close => {
        if (!allowClose && (controller.pendingChanges || hasConversation)) {
            close.accepted = false;
            requestAction("close", "");
        }
    }
    Shortcut {
        sequences: [StandardKey.Open]
        onActivated: openDialog.open()
    }
    Shortcut {
        sequences: [StandardKey.Save]
        enabled: !!window.controller.path
        onActivated: window.controller.save()
    }
    Shortcut {
        sequences: [StandardKey.SaveAs]
        enabled: !!window.controller.path
        onActivated: saveDialog.open()
    }
    Shortcut {
        sequences: [StandardKey.Undo]
        enabled: window.controller.model.canUndo && !window.controller.model.hasDrafts
        onActivated: window.controller.model.undo()
    }
    Shortcut {
        sequences: [StandardKey.Redo]
        enabled: window.controller.model.canRedo && !window.controller.model.hasDrafts
        onActivated: window.controller.model.redo()
    }
    Shortcut {
        sequence: "Ctrl+R"
        enabled: !!window.controller.path
        onActivated: window.requestAction("reload", "")
    }
    Shortcut {
        sequence: "Ctrl+K"
        onActivated: {
            window.showNavigation = true;
            navigation.search();
        }
    }
    Component.onCompleted: {
        if (windowKitAgent) {
            windowKitActive = windowKitAgent.setup(window);
            if (windowKitActive)
                windowKitAgent.setTitleBar(desktopHeader.dragRegion);
            else
                console.warn("QWindowKit window setup failed; using the native title bar.");
        }
        window.show();
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: window.showCustomWindowControls ? 40 : 8
        spacing: 0
        RowLayout {
            visible: !!window.controller.error
            Layout.fillWidth: true
            Layout.topMargin: desktopHeader.height
            Layout.leftMargin: 24
            Layout.rightMargin: 24
            Text {
                Layout.fillWidth: true
                text: window.controller.error
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                font.pixelSize: 16
                color: materialStyle.tokens.error
            }
            DesktopTool {
                symbol: "close"
                hint: qsTr("Dismiss error")
                onClicked: window.controller.clearError()
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 8
            Layout.rightMargin: 8
            Layout.bottomMargin: 8
            spacing: 8
            DesktopNavigation {
                id: navigation
                theme: materialStyle.tokens
                visible: window.showNavigation
                Layout.preferredWidth: window.navWidth - 8
                Layout.topMargin: desktopHeader.height - 11
                Layout.fillHeight: true
                controller: window.controller
                fileName: window.fileName
                activeTask: document.activeTask
                onNavigate: taskId => document.navigate(taskId)
                onOpenRequested: openDialog.open()
            }
            DesktopDocument {
                id: document
                objectName: "desktopDocument"
                theme: materialStyle.tokens
                Layout.fillWidth: true
                Layout.fillHeight: true
                controller: window.controller
                fileName: window.fileName
                onOpenRequested: openDialog.open()
                onSaveAsRequested: saveDialog.open()
                onReloadRequested: window.requestAction("reload", "")
                conversationOpen: window.showConversation
                onToggleConversation: window.showConversation = !window.showConversation
                onNoteQueued: {
                    window.showConversation = true;
                    conversation.showLatest();
                }
                onNoteRequested: anchor => {
                    window.showConversation = true;
                    conversation.addNote(anchor);
                }
            }
            ConversationPanel {
                id: conversation
                objectName: "conversationPanel"
                activeBlock: document.activeBlock
                revealedAnchor: document.revealedAnchor
                theme: materialStyle.tokens
                visible: window.showConversation
                Layout.preferredWidth: Math.min(375, Math.round(window.width * 0.296))
                Layout.minimumWidth: 318
                Layout.fillHeight: true
                controller: window.controller
                onCloseRequested: window.showConversation = false
                onRevealQuote: anchor => document.revealQuote(anchor)
            }
        }
    }
    DesktopHeader {
        id: desktopHeader
        windowKitActive: window.windowKitActive
        nativeMacControls: Qt.platform.os === "osx"
        anchors.top: parent.top
        anchors.left: parent.left
        width: window.showNavigation ? window.navWidth : 148
        z: 2
        onToggleNavigation: window.showNavigation = !window.showNavigation
    }
    RowLayout {
        visible: window.showCustomWindowControls
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.rightMargin: 8
        spacing: 2
        z: 2
        DesktopTool {
            objectName: "windowMinimize"
            symbol: "remove"
            hint: qsTr("Minimize window")
            onClicked: window.showMinimized()
        }
        DesktopTool {
            objectName: "windowMaximize"
            symbol: window.visibility === Window.Maximized ? "filter_none" : "crop_square"
            hint: window.visibility === Window.Maximized ? qsTr("Restore window") : qsTr("Maximize window")
            onClicked: window.visibility === Window.Maximized ? window.showNormal() : window.showMaximized()
        }
        DesktopTool {
            objectName: "windowClose"
            symbol: "close"
            hint: qsTr("Close window")
            onClicked: window.close()
        }
    }
    ExternalLinkDialog {
        controller: window.controller
        anchors.centerIn: parent
        width: Math.min(window.width - 32, 520)
    }
    FileDialog {
        id: openDialog
        objectName: "openDialog"
        title: qsTr("Open Markdown")
        nameFilters: [qsTr("Markdown files (*.md *.markdown)"), qsTr("All files (*)")]
        onAccepted: window.requestAction("open", selectedFile)
    }
    FileDialog {
        id: saveDialog
        objectName: "saveDialog"
        title: qsTr("Save as a new file")
        fileMode: FileDialog.SaveFile
        defaultSuffix: "md"
        onAccepted: window.controller.saveAs(selectedFile)
    }
    SK.Dialog {
        id: confirm
        objectName: "confirmChanges"
        width: 550
        title: qsTr("Leave this document?")
        modal: true
        anchors.centerIn: parent
        closePolicy: SK.Popup.CloseOnEscape
        contentItem: ColumnLayout {
            spacing: 20
            SK.Label {
                Layout.fillWidth: true
                text: window.hasConversation ? qsTr("Leaving clears the conversation and its drafts. Saving preserves only document changes.") : qsTr("Save your document changes before leaving?")
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                SK.Button {
                    text: qsTr("Cancel")
                    onClicked: confirm.close()
                }
                SK.Button {
                    text: qsTr("Discard and continue")
                    onClicked: window.continueAction(false)
                }
                SK.Button {
                    text: qsTr("Save document and continue")
                    visible: window.controller.model.dirty || window.controller.model.hasDrafts
                    onClicked: window.continueAction(true)
                }
            }
        }
    }
}
