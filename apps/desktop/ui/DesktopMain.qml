pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs
import QtCore
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import Qavsi.Material3.Theme

SK.ApplicationWindow {
    id: window
    required property ViewerController controller
    property QtObject windowKitAgent: null
    property bool windowKitActive: false
    readonly property bool showCustomWindowControls: windowKitActive && Qt.platform.os !== "osx"
    // Content starts below the custom window controls; the title band covers this gap plus one 48 px row.
    readonly property int chromeTop: showCustomWindowControls ? 40 : 8
    readonly property int navWidth: Math.max(198, Math.min(250, Math.round(width * 0.175)))
    readonly property string fileName: controller.path.split("/").pop() || qsTr("No file open")
    readonly property bool hasConversation: controller.hasConversation
    property bool showNavigation: true
    property bool showConversation: true
    property bool darkTheme: true
    property int textOffset: 0
    property bool allowClose: false
    property string pendingAction
    // Keep the shell and every StyleKit control on the same generated palette.
    readonly property color brandSeed: "#a7e9c8"
    // Chosen in settings and persisted; light and dark use the same seed and scheme.
    property color seedColor: brandSeed
    property int colorScheme: MaterialColorScheme.TonalSpot
    readonly property Material3Style materialStyle: Material3Style {
        // The page is surfaceContainer too, so menus and popups need another surface to stand out.
        readonly property color raisedSurface: tokens.dark ? tokens.surfaceContainerHighest : tokens.surfaceContainerLowest
        popup.background.color: raisedSurface
        popup.background.border.width: 1
        popup.background.border.color: tokens.outlineVariant
        menu.background.color: raisedSurface
        menu.background.border.width: 1
        menu.focused.background.color: raisedSurface
        menu.focused.background.border.width: 1
        menu.background.border.color: tokens.outlineVariant
        themeName: window.darkTheme ? "Dark" : "Light"
        lightTokens: Material3Theme {
            dynamicColors: true
            seedColor: window.seedColor
            scheme: window.colorScheme
        }
        darkTokens: Material3Theme {
            dark: true
            dynamicColors: true
            seedColor: window.seedColor
            scheme: window.colorScheme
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

    function openExternalPlan(path: string): void {
        if (document.commitActiveEdit())
            controller.openPath(path);
    }
    function switchPlan(index: int): void {
        if (document.commitActiveEdit())
            controller.selectPlan(index);
    }
    function requestAction(action: string, url: url): void {
        pendingAction = action;
        if (action === "open") {
            if (document.commitActiveEdit())
                controller.openUrl(url);
            return;
        }
        const closeWindow = action === "close";
        if (closeWindow ? (controller.workspaceHasPendingChanges || controller.workspaceHasConversation) : (controller.pendingChanges || hasConversation))
            confirm.open();
        else
            continueAction(false);
    }
    function continueAction(saveFirst: bool): void {
        confirm.close();
        if (saveFirst && !(pendingAction === "close" ? controller.saveAllDocuments() : controller.save()))
            return;
        if (pendingAction === "close") {
            allowClose = true;
            window.close();
        } else if (pendingAction === "reload") {
            controller.reload(true);
        }
    }
    onClosing: close => {
        if (!allowClose && (controller.workspaceHasPendingChanges || controller.workspaceHasConversation)) {
            close.accepted = false;
            requestAction("close", "");
        }
    }
    Settings {
        category: "appearance"
        property alias darkTheme: window.darkTheme
        property alias seedColor: window.seedColor
        property alias colorScheme: window.colorScheme
        property alias textOffset: window.textOffset
        property alias showConversation: window.showConversation
        property alias textFace: document.textFace
        property alias narrowPage: document.narrowPage
    }
    DesktopSettings {
        id: settingsPopup
        theme: materialStyle.tokens
        target: window
    }
    QuickPlanSwitcher {
        id: quickPlanSwitcher
        theme: materialStyle.tokens
        plans: quickPlanSwitcher.visible ? window.controller.openPlans : []
        onPlanRequested: index => window.switchPlan(index)
    }
    CommandPalette {
        id: commandPalette
        objectName: "commandPalette"
        theme: materialStyle.tokens
    }
    function openCommandPalette(): void {
        if (!document.commitActiveEdit())
            return;
        const list = document.commands();
        const add = (group, label, symbol, shortcut, run) => list.push({
                group,
                label,
                symbol,
                shortcut,
                run
            });
        add(qsTr("Document"), qsTr("Open file"), "folder_open", "Ctrl+O", () => openDialog.open());
        if (controller.activePlan >= 0)
            add(qsTr("Document"), qsTr("Switch plan"), "description", "Ctrl+P", () => quickPlanSwitcher.open());
        add(qsTr("View"), showNavigation ? qsTr("Hide sidebar") : qsTr("Show sidebar"), "dock_to_right", "", () => showNavigation = !showNavigation);
        add(qsTr("View"), showConversation ? qsTr("Hide conversation") : qsTr("Show conversation"), "chat", "", () => showConversation = !showConversation);
        add(qsTr("View"), qsTr("Settings"), "settings", "", () => settingsPopup.open());
        commandPalette.commands = list;
        commandPalette.open();
    }
    readonly property bool popupOpen: quickPlanSwitcher.visible || commandPalette.visible || confirm.visible || settingsPopup.visible
    Shortcut {
        sequence: "Ctrl+Shift+P"
        enabled: !window.popupOpen
        onActivated: window.openCommandPalette()
    }
    Shortcut {
        sequence: "Ctrl+P"
        enabled: window.controller.activePlan >= 0 && !window.popupOpen
        onActivated: {
            if (document.commitActiveEdit())
                quickPlanSwitcher.open();
        }
    }
    Shortcut {
        sequences: [StandardKey.Open]
        onActivated: openDialog.open()
    }
    Shortcut {
        sequences: [StandardKey.Save]
        enabled: !!window.controller.path
        onActivated: {
            if (document.commitActiveEdit())
                window.controller.save();
        }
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
            if (windowKitActive) {
                windowKitAgent.setTitleBar(titleBand);
                // QWindowKit hit-tests by geometry, so every control inside the band must opt out of dragging.
                const controls = [desktopHeader.toggleButton, ...conversation.titleControls];
                for (let i = 0; i < document.titleControls.length; ++i)
                    controls.push(document.titleControls[i]);
                for (const control of controls)
                    windowKitAgent.setHitTestVisible(control, true);
            } else {
                console.warn("QWindowKit window setup failed; using the native title bar.");
            }
        }
        window.show();
    }
    // Full-width draggable title band behind the sidebar toggle, document toolbar and conversation header.
    Item {
        id: titleBand
        anchors.left: parent.left
        anchors.right: parent.right
        height: window.chromeTop + 48
        Item {
            // main.cpp centres the macOS traffic lights here; the API is not invokable from QML.
            objectName: "trafficLights"
            x: 10
            y: window.chromeTop
            width: 58
            height: 48
        }
        // Fallback when QWindowKit is off: Qt's expanded client area still needs a move handle.
        DragHandler {
            enabled: !window.windowKitActive
            target: null
            onActiveChanged: if (active)
                window.startSystemMove()
        }
        TapHandler {
            enabled: !window.windowKitActive
            onDoubleTapped: window.visibility === Window.Maximized ? window.showNormal() : window.showMaximized()
        }
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.topMargin: window.chromeTop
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
                Layout.topMargin: desktopHeader.height
                Layout.fillHeight: true
                controller: window.controller
                activeTask: document.activeTask
                onNavigate: taskId => document.navigate(taskId)
                onPlanRequested: index => window.switchPlan(index)
                onOpenRequested: openDialog.open()
                onSettingsRequested: settingsPopup.open()
            }
            DesktopDocument {
                id: document
                objectName: "desktopDocument"
                theme: materialStyle.tokens
                Layout.fillWidth: true
                Layout.fillHeight: true
                controller: window.controller
                textOffset: window.textOffset
                reducedMotion: materialStyle.effectiveReducedMotion
                leadingInset: window.showNavigation ? 0 : desktopHeader.width - 8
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
    DesktopToasts {
        parent: document
        controller: window.controller
        theme: materialStyle.tokens
        reducedMotion: materialStyle.effectiveReducedMotion
        commitEdit: () => document.commitActiveEdit()
        bottomOffset: document.toolbarSpace ? document.toolbarSpace - 12 : 24
    }
    DesktopHeader {
        id: desktopHeader
        nativeMacControls: Qt.platform.os === "osx"
        y: window.chromeTop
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
                text: (window.pendingAction === "close" ? window.controller.workspaceHasConversation : window.hasConversation) ? qsTr("Closing or reloading clears the affected conversations and their drafts. Saving preserves only document changes.") : qsTr("Save your document changes before leaving?")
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
                    visible: window.pendingAction === "close" ? window.controller.workspaceHasDocumentEdits : (window.controller.model.dirty || window.controller.model.hasDrafts)
                    onClicked: window.continueAction(true)
                }
            }
        }
    }
}
