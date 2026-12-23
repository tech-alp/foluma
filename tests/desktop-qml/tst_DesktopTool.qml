import QtQuick
import QtTest
import Qavsi.Material3.Style
import Qt.labs.StyleKit as SK
import Foluma.Desktop

Item {
    id: root
    width: 400
    height: 300
    SK.StyleKit.style: materialStyle
    DesktopTheme {
        id: desktopTheme
    }
    Material3Style {
        id: materialStyle
    }
    Component {
        id: component
        DesktopTool {
            theme: desktopTheme
            x: 150
            width: 48
            height: 48
            symbol: "text-b-bold"
            // The offscreen platform turns hover off.
            hoverEnabled: true
        }
    }
    TestCase {
        name: "DesktopTool"
        when: windowShown

        function hover(properties: var): var {
            mouseMove(root, 2, 298);
            const tool = createTemporaryObject(component, root, properties);
            verify(!!tool, "Component exists");
            mouseMove(tool, 24, 24);
            tryCompare(tool, "hovered", true);
            return tool;
        }
        function test_tooltipNamesTheToolAndItsKeys() {
            const tool = hover({
                y: 150,
                hint: "Bold",
                shortcut: "Ctrl+B"
            });
            tryVerify(() => findChild(tool, "toolTip")?.opened);
            const tip = findChild(tool, "toolTip");
            compare(tip.text, "Bold");
            compare(findChild(tip.contentItem, "toolTipKeys").text, Qt.platform.os === "osx" ? "⌘B" : "Ctrl+B");
            verify(tip.y < 0);
        }
        function test_tooltipGoesBelowAtTheTop() {
            const tool = hover({
                y: 4,
                hint: "Bold"
            });
            tryVerify(() => findChild(tool, "toolTip")?.opened);
            const tip = findChild(tool, "toolTip");
            verify(tip.y >= tool.height);
            compare(findChild(tip.contentItem, "toolTipKeys").visible, false);
        }
        function test_pressEndsTheTooltip() {
            const tool = hover({
                y: 150,
                hint: "Bold"
            });
            tryVerify(() => findChild(tool, "toolTip")?.opened);
            mouseClick(tool);
            wait(700);
            compare(findChild(tool, "toolTip"), null);
        }
        function test_noTooltipWithoutAHint() {
            const tool = hover({
                y: 150,
                text: "Add"
            });
            wait(700);
            compare(findChild(tool, "toolTip"), null);
        }
    }
}
