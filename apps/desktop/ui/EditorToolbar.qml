pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Qt.labs.StyleKit as SK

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
    implicitHeight: 40
    onEditingChanged: if (!editing)
        blockMenu.close()

    RaisedCard {
        id: bar
        objectName: "editorToolbarSurface"
        anchors.fill: parent
        implicitWidth: tools.implicitWidth + 8
        theme: root.theme
        opacity: root.editing ? 1 : 0
        visible: opacity > 0
        enabled: root.editing
        Behavior on opacity {
            enabled: !root.reducedMotion
            NumberAnimation {
                duration: 150
            }
        }
        // Presses between the tools stay here instead of moving the caret below.
        MouseArea {
            anchors.fill: parent
        }
        RowLayout {
            id: tools
            anchors.centerIn: parent
            spacing: 2
            Tool {
                objectName: "toolbarUndo"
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
                symbol: "text-h"
                hint: qsTr("Text and headings")
                shortcutText: root.headingKeys
                onClicked: root.headingsRequested(headingTool)
            }
            // The tools on both sides have the same width, so it stands in the middle.
            KeyIconButton {
                objectName: "toolbarMain"
                theme: root.theme
                focusPolicy: Qt.NoFocus
                symbol: root.menuOpen ? "x" : "plus-bold"
                Layout.leftMargin: 4
                Layout.rightMargin: 4
                Accessible.name: root.menuOpen ? qsTr("Close block menu") : qsTr("Add block")
                onClicked: {
                    if (root.menuOpen) {
                        blockMenu.close();
                    } else {
                        root.menuAboutToOpen();
                        blockMenu.open();
                    }
                }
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
                symbol: "check"
                hint: qsTr("Done")
                shortcutText: qsTr("Esc")
                onClicked: root.doneRequested()
            }
        }
    }
    DesktopFab {
        objectName: "toolbarEdit"
        anchors.centerIn: parent
        theme: root.theme
        opacity: root.editing ? 0 : 1
        visible: opacity > 0
        enabled: !root.editing
        focusPolicy: Qt.NoFocus
        symbol: "pencil-simple"
        Accessible.name: qsTr("Edit")
        onClicked: root.editRequested()
        Behavior on opacity {
            enabled: !root.reducedMotion
            NumberAnimation {
                duration: 150
            }
        }
    }
    SK.Popup {
        id: blockMenu
        objectName: "toolbarBlockMenu"
        x: (root.width - width) / 2
        y: -height - 8
        width: 200
        height: entries.implicitHeight + 8
        leftPadding: 4
        rightPadding: 4
        topPadding: 4
        bottomPadding: 4
        focus: true
        // A press on the main button closes the menu through its own click.
        closePolicy: SK.Popup.CloseOnEscape | SK.Popup.CloseOnPressOutsideParent
        background: RaisedCard {
            theme: root.theme
        }
        contentItem: Column {
            id: entries
            Repeater {
                model: root.blockEntries.length
                delegate: MenuRow {
                    required property int index
                    readonly property var modelData: root.blockEntries[index] ?? ({})
                    objectName: "toolbarBlock_" + index
                    width: parent?.width ?? 0
                    theme: root.theme
                    text: modelData.label ?? ""
                    symbol: modelData.symbol ?? ""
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
        theme: root.theme
        focusPolicy: Qt.NoFocus
        size: 32
        onPressed: blockMenu.close()
    }
    // A tool that opens a menu says so with an arrow.
    component MenuTool: Tool {
        id: menuTool
        implicitWidth: 46
        contentItem: Item {
            RowLayout {
                anchors.centerIn: parent
                spacing: 3
                DesktopGlyph {
                    symbol: menuTool.symbol
                    size: menuTool.iconSize
                    color: menuTool.ink
                }
                DesktopGlyph {
                    symbol: "caret-down-bold"
                    size: 10
                    color: menuTool.ink
                }
            }
        }
    }
}
