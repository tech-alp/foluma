import QtQuick
import QtTest
import Qavsi.Material3.Style
import Qt.labs.StyleKit as SK
import Foluma.Desktop

Item {
    id: root
    width: 720
    height: 600
    property string ran
    SK.StyleKit.style: materialStyle
    Material3Style {
        id: materialStyle
    }
    Component {
        id: component
        CommandPalette {
            theme: materialStyle.tokens
            commands: [
                {
                    group: "Turn into",
                    label: "Title",
                    symbol: "text-h-one",
                    shortcut: "Ctrl+1",
                    run: () => root.ran = "title"
                },
                {
                    group: "Turn into",
                    label: "Quote",
                    symbol: "quotes",
                    run: () => root.ran = "quote"
                },
                {
                    group: "Document",
                    label: "Save",
                    symbol: "floppy-disk",
                    shortcut: "Ctrl+S",
                    run: () => root.ran = "save"
                }
            ]
        }
    }
    TestCase {
        name: "CommandPalette"
        when: windowShown

        function openPalette(): var {
            root.ran = "";
            const palette = createTemporaryObject(component, root);
            verify(!!palette, "Component exists");
            palette.open();
            tryCompare(palette, "opened", true);
            tryVerify(() => findChild(palette.contentItem, "command_2"));
            return palette;
        }
        function search(palette: var, text: string): void {
            const field = findChild(palette.contentItem, "commandPaletteSearch");
            verify(!!field, "Object exists");
            field.text = text;
        }
        function test_rowsNameTheirKeys() {
            const palette = openPalette();
            const mac = Qt.platform.os === "osx";
            compare(findChild(palette.contentItem, "command_0").contentItem.trailing, mac ? "⌘1" : "Ctrl+1");
            compare(findChild(palette.contentItem, "command_1").contentItem.trailing, "");
            compare(findChild(palette.contentItem, "command_2").contentItem.trailing, mac ? "⌘S" : "Ctrl+S");
        }
        function test_searchAlsoFindsTheGroup() {
            const palette = openPalette();
            search(palette, "turn quo");
            compare(palette.matches.map(match => match.command.label), ["Quote"]);
            verify(palette.matches[0].startsGroup);
            search(palette, "nothing like this");
            compare(palette.matches.length, 0);
            keyClick(Qt.Key_Return);
            compare(palette.opened, true);
            compare(root.ran, "");
        }
        function test_arrowsChooseAndReturnRuns() {
            const palette = openPalette();
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Down);
            keyClick(Qt.Key_Up);
            keyClick(Qt.Key_Return);
            tryCompare(palette, "visible", false);
            tryCompare(root, "ran", "quote");
        }
        function test_clickRunsTheRow() {
            const palette = openPalette();
            mouseClick(findChild(palette.contentItem, "command_2"));
            tryCompare(root, "ran", "save");
        }
        function test_escapeRunsNothing() {
            const palette = openPalette();
            keyClick(Qt.Key_Escape);
            tryCompare(palette, "visible", false);
            compare(root.ran, "");
        }
    }
}
