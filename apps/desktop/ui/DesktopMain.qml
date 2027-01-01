pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Dialogs
import QtCore
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import Qavsi.Material3.Theme
import Foluma.Editor as Editor

SK.ApplicationWindow {
    id: window
    required property ViewerController controller
    property bool visualExport: false
    property var visualAppearance: ({})
    property QtObject windowKitAgent: null
    property bool windowKitActive: false
    readonly property bool showCustomWindowControls: windowKitActive && Qt.platform.os !== "osx"
    // Content starts below the custom window controls; the title band covers this gap plus one 44 px row.
    readonly property int chromeTop: visualExport ? 0 : showCustomWindowControls ? 40 : 8
    readonly property int navWidth: width < 1300 ? 224 : 248
    readonly property string fileName: controller.path.split("/").pop() || (nativeDocument ? qsTr("Untitled native document") : qsTr("No file open"))
    readonly property bool hasConversation: controller.hasConversation
    readonly property bool nativeDocument: controller.model.document.blockNative
    readonly property bool conversationVisible: showConversation && !nativeDocument
    property bool showNavigation: true
    property bool showConversation: true
    property bool darkTheme: true
    property int textOffset: 0
    // "sans", "serif" or "mono", and the widest text column in pixels (0 is the full page).
    property string textFace: "sans"
    property int textWidth: 0
    // "en" or "tr"; empty follows the system.
    property string language
    function applyLanguage(): void {
        const known = ["en", "tr"];
        const system = Qt.locale().uiLanguages.map(name => name.split("-")[0]).find(name => known.includes(name));
        Qt.uiLanguage = known.includes(language) ? language : system || "en";
        controller.retranslate();
    }
    onLanguageChanged: applyLanguage()
    property bool allowClose: false
    property string pendingAction
    // Keep the shell and every StyleKit control on the same generated palette.
    readonly property color brandSeed: "#a7e9c8"
    // Chosen in settings and persisted; light and dark use the same seed and scheme.
    property color seedColor: brandSeed
    property int colorScheme: MaterialColorScheme.TonalSpot
    readonly property DesktopTheme theme: darkTheme ? darkColors : lightColors
    DesktopTheme {
        id: lightColors
        seedColor: window.seedColor
        scheme: window.colorScheme
    }
    DesktopTheme {
        id: darkColors
        dark: true
        seedColor: window.seedColor
        scheme: window.colorScheme
    }
    readonly property Material3Style materialStyle: Material3Style {
        popup.background.color: window.theme.popup
        popup.background.border.width: 1
        popup.background.border.color: tokens.outlineVariant
        menu.background.color: window.theme.popup
        menu.background.border.width: 1
        menu.focused.background.color: window.theme.popup
        menu.focused.background.border.width: 1
        menu.background.border.color: tokens.outlineVariant
        themeName: window.darkTheme ? "Dark" : "Light"
        lightTokens: lightColors
        darkTokens: darkColors
        fonts.system: window.theme.uiFont
        fonts.button: window.theme.uiStrongFont
        fonts.itemDelegate: window.theme.uiFont
        fonts.textArea: window.theme.chatFont
        fonts.textField: window.theme.uiFont
        fonts.comboBox: window.theme.uiFont
    }
    SK.StyleKit.style: materialStyle
    SK.StyleKit.transitionsEnabled: !materialStyle.effectiveReducedMotion
    visible: false
    title: qsTr("Fomula · %1").arg(fileName) + (controller.pendingChanges ? " *" : "")
    color: window.theme.surfaceDim
    topPadding: 0
    minimumWidth: visualExport ? 1 : 1080
    minimumHeight: visualExport ? 1 : 620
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
        if (mustAsk(action))
            confirm.open();
        else
            continueAction(false);
    }
    // Fills the question for this action; false when nothing would be lost.
    function mustAsk(action: string): bool {
        pendingAction = action;
        // Text that is still being typed counts as a change.
        const typed = document.commitActiveEdit();
        const closing = action === "close";
        const active = controller.activePlan;
        confirm.closing = closing;
        confirm.file = fileName;
        confirm.unsaved = controller.openPlans.filter((plan, index) => (closing || index === active) && (plan.edited || (index === active && !typed))).map(plan => plan.title || qsTr("Untitled"));
        confirm.conversation = closing ? controller.workspaceHasConversation : hasConversation;
        return confirm.unsaved.length > 0 || confirm.conversation;
    }
    function continueAction(saveFirst: bool): void {
        if (saveFirst && !document.commitActiveEdit())
            return;
        if (saveFirst && pendingAction === "close") {
            const unnamed = controller.openPlans.findIndex(plan => plan.edited && !plan.path);
            if (unnamed >= 0) {
                controller.selectPlan(unnamed);
                saveDialog.resumeClose = true;
                saveDialog.open();
                return;
            }
            if (!controller.saveAllDocuments())
                return;
        }
        if (pendingAction === "close") {
            allowClose = true;
            window.close();
        } else if (pendingAction === "reload") {
            controller.reload(true);
        }
    }
    onClosing: close => {
        // Refused only to ask: a refused close also stops the application from quitting.
        if (!allowClose && mustAsk("close")) {
            close.accepted = false;
            confirm.open();
        }
    }
    Settings {
        category: "appearance"
        property alias darkTheme: window.darkTheme
        property alias seedColor: window.seedColor
        property alias colorScheme: window.colorScheme
        property alias textOffset: window.textOffset
        property alias showNavigation: window.showNavigation
        property alias showConversation: window.showConversation
        property alias textFace: window.textFace
        property alias textWidth: window.textWidth
        property alias language: window.language
    }
    DesktopSettings {
        id: settingsPopup
        theme: window.theme
        target: window
        bodySize: document.bodySize
        families: ({
                serif: document.familyOf("serif"),
                mono: document.familyOf("mono")
            })
        bottomGap: window.showNavigation ? 56 : 8
    }
    QuickPlanSwitcher {
        id: quickPlanSwitcher
        theme: window.theme
        plans: quickPlanSwitcher.visible ? window.controller.openPlans : []
        onPlanRequested: index => window.switchPlan(index)
    }
    CommandPalette {
        id: commandPalette
        objectName: "commandPalette"
        theme: window.theme
    }
    function templateCommands(): var {
        return controller.documentTemplates().map(entry => ({
                    group: qsTr("New from template"),
                    label: entry.title,
                    symbol: "file-plus",
                    shortcut: "",
                    run: () => controller.newFromTemplate(entry.id)
                }));
    }
    function openTemplatePalette(): void {
        if (!document.commitActiveEdit())
            return;
        commandPalette.commands = templateCommands();
        commandPalette.open();
    }
    function openCommandPalette(): void {
        if (!document.commitActiveEdit())
            return;
        const list = [...document.commands(), ...templateCommands()];
        const add = (group, label, symbol, shortcut, run) => list.push({
                group,
                label,
                symbol,
                shortcut,
                run
            });
        add(qsTr("Document"), qsTr("Open file"), "folder-open", "Ctrl+O", () => openDialog.open());
        if (controller.activePlan >= 0)
            add(qsTr("Document"), qsTr("Switch plan"), "file-text", "Ctrl+P", () => quickPlanSwitcher.open());
        add(qsTr("View"), showNavigation ? qsTr("Hide sidebar") : qsTr("Show sidebar"), "sidebar-simple", "", () => showNavigation = !showNavigation);
        if (!nativeDocument)
            add(qsTr("View"), showConversation ? qsTr("Hide conversation") : qsTr("Show conversation"), "chat-circle", "", () => showConversation = !showConversation);
        add(qsTr("View"), qsTr("Settings"), "gear-six", "", () => settingsPopup.open());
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
        enabled: !!window.controller.path || window.controller.model.dirty
        onActivated: {
            if (!document.commitActiveEdit())
                return;
            if (window.controller.path)
                window.controller.save();
            else
                saveDialog.open();
        }
    }
    Shortcut {
        sequences: [StandardKey.SaveAs]
        enabled: !!window.controller.path || window.controller.model.dirty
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
        if (visualExport) {
            darkTheme = visualAppearance.dark;
            seedColor = visualAppearance.seed;
            colorScheme = visualAppearance.scheme;
            textOffset = visualAppearance.textOffset;
            textFace = visualAppearance.textFace;
            textWidth = visualAppearance.textWidth;
            language = visualAppearance.language;
            showNavigation = false;
            showConversation = false;
            allowClose = true;
        }
        applyLanguage();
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
        height: window.chromeTop + 44
        Item {
            // main.cpp centres the macOS traffic lights here; the API is not invokable from QML.
            // One more than the header: the kit rounds the centre of an even height up by a pixel.
            objectName: "trafficLights"
            x: 10
            y: window.chromeTop
            width: 58
            height: 45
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
                color: window.theme.error
            }
            DesktopTool {
                theme: window.theme
                symbol: "x"
                hint: qsTr("Dismiss error")
                onClicked: window.controller.clearError()
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: window.visualExport ? 0 : 8
            Layout.rightMargin: window.visualExport ? 0 : 8
            Layout.bottomMargin: window.visualExport ? 0 : 8
            spacing: 0
            DesktopNavigation {
                id: navigation
                theme: window.theme
                visible: window.showNavigation
                Layout.preferredWidth: window.navWidth - 8
                Layout.rightMargin: 8
                Layout.topMargin: desktopHeader.height
                Layout.fillHeight: true
                controller: window.controller
                activeTask: document.activeTask
                storyboardScenes: document.storyboardScenes
                storyboardAssets: document.storyboardAssets
                storyboardSelection: document.storyboardSelection
                onStoryboardSceneRequested: id => document.selectStoryboardScene(id)
                settingsOpen: settingsPopup.visible
                onNavigate: taskId => document.navigate(taskId)
                onPlanRequested: index => window.switchPlan(index)
                onOpenRequested: openDialog.open()
                onSettingsRequested: settingsPopup.open()
            }
            // Document and conversation lie on one page.
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                // Without the sidebar the page fills the window. Only its surface grows; the content keeps its margins.
                Rectangle {
                    id: pageSurface
                    readonly property bool fills: !window.showNavigation
                    anchors.fill: parent
                    anchors.margins: fills ? -8 : 0
                    anchors.topMargin: !fills || window.controller.error ? 0 : -window.chromeTop
                    color: window.theme.surface
                    radius: fills ? 0 : window.theme.radiusMedium
                    border.width: fills ? 0 : 1
                    border.color: window.theme.outlineVariant
                }
                RowLayout {
                    anchors.fill: parent
                    anchors.margins: window.visualExport ? 0 : 1
                    spacing: 0
                    DesktopDocument {
                        id: document
                        commentLayer: window.contentItem
                        objectName: "desktopDocument"
                        theme: window.theme
                        visualExport: window.visualExport
                        visualSettings: window.visualAppearance
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        controller: window.controller
                        textOffset: window.textOffset
                        textFace: window.textFace
                        textWidth: window.textWidth
                        reducedMotion: materialStyle.effectiveReducedMotion
                        // The title row starts 27 px from the window; the name stands 12 px after the toggle.
                        leadingInset: window.showNavigation ? 0 : desktopHeader.width - 15
                        onOpenRequested: openDialog.open()
                        onTemplateRequested: window.openTemplatePalette()
                        onSaveAsRequested: saveDialog.open()
                        onReloadRequested: window.requestAction("reload", "")
                        conversationOpen: window.conversationVisible
                        onToggleConversation: window.showConversation = !window.showConversation
                        onNotice: message => toasts.say(message)
                        onNoteQueued: {
                            window.showConversation = true;
                            conversation.showLatest();
                        }
                        onNoteRequested: anchor => {
                            window.showConversation = true;
                            conversation.addNote(anchor);
                        }
                    }
                    Item {
                        visible: window.conversationVisible
                        Layout.fillHeight: true
                        implicitWidth: 1
                        Rectangle {
                            width: 1
                            y: pageSurface.y
                            height: pageSurface.height
                            color: window.theme.outlineVariant
                        }
                    }
                    ConversationPanel {
                        id: conversation
                        objectName: "conversationPanel"
                        activeBlock: document.activeBlock
                        revealedAnchor: document.revealedAnchor
                        theme: window.theme
                        visible: window.conversationVisible
                        Layout.preferredWidth: window.width < 1300 ? 312 : 352
                        Layout.fillHeight: true
                        controller: window.controller
                        onCloseRequested: window.showConversation = false
                        onRevealQuote: anchor => document.revealQuote(anchor)
                    }
                }
            }
        }
    }
    DesktopToasts {
        id: toasts
        parent: document
        controller: window.controller
        theme: window.theme
        reducedMotion: materialStyle.effectiveReducedMotion
        commitEdit: () => document.commitActiveEdit()
        bottomOffset: document.toolbarSpace ? document.toolbarSpace - 12 : 24
    }
    DesktopHeader {
        id: desktopHeader
        visible: !window.visualExport
        windowButtons: Qt.platform.os === "osx" && window.visibility !== Window.FullScreen
        y: window.chromeTop
        anchors.left: parent.left
        theme: window.theme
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
            theme: window.theme
            symbol: "minus"
            hint: qsTr("Minimize window")
            onClicked: window.showMinimized()
        }
        DesktopTool {
            objectName: "windowMaximize"
            theme: window.theme
            symbol: window.visibility === Window.Maximized ? "cards" : "square"
            hint: window.visibility === Window.Maximized ? qsTr("Restore window") : qsTr("Maximize window")
            onClicked: window.visibility === Window.Maximized ? window.showNormal() : window.showMaximized()
        }
        DesktopTool {
            objectName: "windowClose"
            theme: window.theme
            symbol: "x"
            hint: qsTr("Close window")
            onClicked: window.close()
        }
    }
    ExternalLinkDialog {
        controller: window.controller
        previewTheme: Editor.ViewTheme {
            fontFamily: window.theme.fontFamily
            radius: window.theme.radiusMedium
            radiusSmall: window.theme.radiusSmall
            surfaceContainer: window.theme.surfaceContainerHigh
            surfaceRaised: window.theme.surfaceContainerHighest
            outlineSubtle: window.theme.outlineVariant
            contentPrimary: window.theme.surfaceForeground
            contentSecondary: window.theme.surfaceVariantForeground
            actionPrimary: window.theme.primary
            actionForeground: window.theme.primaryForeground
            statusWarning: window.theme.error
            buttonPrimary: ["square", "buttonSmall", "filled"]
            buttonNormal: ["square", "buttonSmall", "filledTonal"]
            buttonQuiet: ["buttonSmall", "ghost"]
        }
        anchors.centerIn: parent
        width: Math.min(window.width - 32, 520)
    }
    FileDialog {
        id: openDialog
        objectName: "openDialog"
        title: qsTr("Open document")
        nameFilters: [qsTr("Foluma documents (*.md *.markdown *.foluma.json)"), qsTr("Markdown files (*.md *.markdown)"), qsTr("Native blocks (*.foluma.json)"), qsTr("All files (*)")]
        onAccepted: window.requestAction("open", selectedFile)
    }
    FileDialog {
        id: saveDialog
        property bool resumeClose: false
        objectName: "saveDialog"
        title: qsTr("Save as a new file")
        fileMode: FileDialog.SaveFile
        defaultSuffix: window.nativeDocument ? "foluma.json" : "md"
        nameFilters: window.nativeDocument ? [qsTr("Native blocks (*.foluma.json)")] : [qsTr("Markdown files (*.md *.markdown)"), qsTr("All files (*)")]
        onRejected: resumeClose = false
        onAccepted: {
            const closeAfterSave = resumeClose;
            resumeClose = false;
            if (window.controller.saveAs(selectedFile) && closeAfterSave)
                window.continueAction(true);
        }
    }
    LeaveDialog {
        id: confirm
        objectName: "confirmChanges"
        theme: window.theme
        onAccepted: save => window.continueAction(save)
    }
}
