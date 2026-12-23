pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK
import Qavsi.Material3.Style
import "icons.js" as Icons

// Floats over the document. A pen while reading; undo, block types and + while editing.
Item {
    id: root
    required property DesktopTheme theme
    property bool editing: false
    property bool reducedMotion: false
    property bool canUndo: false
    property bool canRedo: false
    // Blocks that typing cannot make: { label, symbol, … }. The chosen entry comes back in insertRequested.
    property var blockEntries: []
    // Names the keys of the block types, for example "⌘0-3".
    property string headingKeys
    readonly property bool menuOpen: blockMenu.visible

    signal editRequested
    signal doneRequested
    signal undoRequested
    signal redoRequested
    signal checklistRequested
    signal headingsRequested(Item tool)
    signal listsRequested(Item tool)
    signal insertRequested(var entry)
    // Before the block menu opens, so the owner can choose where blocks go.
    signal menuAboutToOpen

    implicitWidth: bar.implicitWidth
    implicitHeight: mainButton.implicitHeight + 16
    onEditingChanged: if (!editing)
        blockMenu.close()

    SK.ToolBar {
        id: bar
        objectName: "editorToolbarSurface"
        anchors.fill: parent
        SK.StyleVariation.variations: ["floatingToolBar"]
        opacity: root.editing ? 1 : 0
        visible: opacity > 0
        enabled: root.editing
        Behavior on opacity {
            enabled: !root.reducedMotion
            NumberAnimation {
                duration: 150
            }
        }
        contentItem: RowLayout {
            spacing: 0
            Tool {
                objectName: "toolbarUndo"
                Layout.leftMargin: 8
                symbol: "arrow-u-up-left"
                hint: qsTr("Undo")
                shortcut: "Ctrl+Z"
                enabled: root.canUndo
                onClicked: root.undoRequested()
            }
            Tool {
                objectName: "toolbarRedo"
                symbol: "arrow-u-up-right"
                hint: qsTr("Redo")
                shortcut: Qt.platform.os === "windows" ? "Ctrl+Y" : "Ctrl+Shift+Z"
                enabled: root.canRedo
                onClicked: root.redoRequested()
            }
            MenuTool {
                id: headingTool
                objectName: "toolbarHeading"
                letter: "H"
                hint: qsTr("Text and headings")
                shortcutText: root.headingKeys
                onClicked: root.headingsRequested(headingTool)
            }
            // The main button lies over this gap; both sides have the same width.
            Item {
                Layout.leftMargin: 8
                Layout.rightMargin: 8
                implicitWidth: mainButton.implicitWidth
                implicitHeight: mainButton.implicitHeight
            }
            Tool {
                objectName: "toolbarChecklist"
                symbol: "list-checks"
                hint: qsTr("Add checklist item")
                onClicked: root.checklistRequested()
            }
            MenuTool {
                id: listTool
                objectName: "toolbarLists"
                symbol: "list-bullets"
                hint: qsTr("Add list")
                onClicked: root.listsRequested(listTool)
            }
            Tool {
                objectName: "toolbarDone"
                Layout.rightMargin: 8
                symbol: "check"
                hint: qsTr("Done")
                shortcutText: qsTr("Esc")
                onClicked: root.doneRequested()
            }
        }
    }
    SK.Button {
        id: mainButton
        objectName: "toolbarMain"
        anchors.centerIn: parent
        focusPolicy: Qt.NoFocus
        display: SK.Button.IconOnly
        icon.name: Icons.source(!root.editing ? "pencil-simple" : root.menuOpen ? "x" : "plus-bold")
        Accessible.name: !root.editing ? qsTr("Edit") : root.menuOpen ? qsTr("Close block menu") : qsTr("Add block")
        SK.StyleVariation.variations: ["fab"]
        contentItem: Material3ButtonContent {
            control: mainButton
        }
        onClicked: {
            if (!root.editing) {
                root.editRequested();
            } else if (root.menuOpen) {
                blockMenu.close();
            } else {
                root.menuAboutToOpen();
                blockMenu.open();
            }
        }
    }
    SK.Popup {
        id: blockMenu
        objectName: "toolbarBlockMenu"
        x: (root.width - width) / 2
        y: -height - 12
        padding: 0
        focus: true
        // A press on the main button closes the menu through its own click.
        closePolicy: SK.Popup.CloseOnEscape | SK.Popup.CloseOnPressOutsideParent
        background: null
        contentItem: Column {
            spacing: root.theme.fabMenuItemSpacing
            Repeater {
                model: root.blockEntries
                delegate: SK.Button {
                    id: entry
                    required property var modelData
                    required property int index
                    objectName: "toolbarBlock_" + index
                    anchors.horizontalCenter: parent?.horizontalCenter
                    text: modelData.label
                    icon.name: Icons.source(modelData.symbol)
                    SK.StyleVariation.variations: ["fabMenuAction"]
                    contentItem: Material3ButtonContent {
                        control: entry
                    }
                    onClicked: {
                        const chosen = modelData;
                        blockMenu.close();
                        root.insertRequested(chosen);
                    }
                }
            }
        }
    }

    // Tools never take focus, so the block editor keeps its caret and selection.
    component Tool: DesktopTool {
        focusPolicy: Qt.NoFocus
        SK.StyleVariation.variations: ["iconSmall", "iconStandard"]
        onPressed: blockMenu.close()
    }
    // A tool that opens a menu says so with an arrow.
    component MenuTool: Tool {
        id: menuTool
        property string letter
        SK.StyleVariation.variations: ["iconSmallWide", "iconStandard"]
        contentItem: Item {
            RowLayout {
                anchors.centerIn: parent
                spacing: 0
                DesktopGlyph {
                    visible: !menuTool.letter
                    symbol: menuTool.symbol
                    size: 24
                    color: root.theme.surfaceVariantForeground
                }
                Text {
                    visible: !!menuTool.letter
                    text: menuTool.letter
                    font.family: root.theme.chatStrongFont.family
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                    color: root.theme.surfaceVariantForeground
                }
                DesktopGlyph {
                    symbol: "caret-down"
                    size: 16
                    color: root.theme.surfaceVariantForeground
                }
            }
        }
    }
}
