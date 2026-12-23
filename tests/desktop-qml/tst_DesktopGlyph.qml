import QtQuick
import QtTest
import Foluma.Desktop

Item {
    id: root
    width: 100
    height: 100
    Component {
        id: component
        DesktopGlyph {
            symbol: ""
            color: "black"
        }
    }
    TestCase {
        name: "DesktopGlyph"
        when: windowShown
        function test_symbol_data() {
            return [
                {
                    tag: "regular",
                    symbol: "plus",
                    name: "phosphor:plus",
                    filled: false,
                    weight: Font.Normal,
                    status: Image.Ready
                },
                {
                    tag: "fill",
                    symbol: "check-circle-fill",
                    name: "phosphor:check-circle",
                    filled: true,
                    weight: Font.Normal,
                    status: Image.Ready
                },
                {
                    tag: "bold",
                    symbol: "caret-down-bold",
                    name: "phosphor:caret-down",
                    filled: false,
                    weight: Font.Bold,
                    status: Image.Ready
                },
                {
                    tag: "own",
                    symbol: "agent",
                    name: "image:qrc:/qt/qml/Foluma/Desktop/icons/agent.svg",
                    filled: false,
                    weight: Font.Normal,
                    status: Image.Ready
                },
                {
                    tag: "none",
                    symbol: "",
                    name: "",
                    filled: false,
                    weight: Font.Normal,
                    status: Image.Null
                }
            ];
        }
        function test_symbol(row) {
            failOnWarning(/./);
            const glyph = createTemporaryObject(component, root, {
                symbol: row.symbol
            });
            verify(!!glyph, "Component exists");
            compare(glyph.name, row.name);
            compare(glyph.filled, row.filled);
            compare(glyph.weight, row.weight);
            tryCompare(glyph, "status", row.status);
        }
        function test_mirroredTurnsTheIcon() {
            failOnWarning(/./);
            const glyph = createTemporaryObject(component, root, {
                symbol: "sidebar-simple-mirrored"
            });
            verify(!!glyph, "Component exists");
            compare(glyph.name, "phosphor:sidebar-simple");
            tryCompare(glyph, "status", Image.Ready);
            compare(glyph.mapToItem(root, 0, 0).x, glyph.width);
            glyph.symbol = "sidebar-simple";
            compare(glyph.mapToItem(root, 0, 0).x, 0);
        }
    }
}
