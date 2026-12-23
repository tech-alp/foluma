import QtQuick
import QtTest
import Qavsi.Material3.Style
import Qt.labs.StyleKit as SK
import Foluma.Desktop
import Foluma.Editor

Item {
    id: root
    width: 200
    height: 100
    SK.StyleKit.style: materialStyle
    DesktopTheme {
        id: desktopTheme
    }
    Material3Style {
        id: materialStyle
        lightTokens: desktopTheme
        darkTokens: desktopTheme
    }
    ViewTheme {
        id: hostTheme
        buttonPrimary: ["square", "buttonSmall", "filled"]
        buttonNormal: ["square", "buttonSmall", "filledTonal"]
        buttonQuiet: ["buttonSmall", "ghost"]
    }
    ViewTheme {
        id: plainTheme
    }
    Component {
        id: viewButton
        ViewButton {
            text: "Add task"
        }
    }
    SignalSpy {
        id: clickedSpy
        signalName: "clicked"
    }
    TestCase {
        name: "ViewButton"
        when: windowShown
        function init() {
            failOnWarning(/./);
        }
        function create(theme, role) {
            const button = createTemporaryObject(viewButton, root, {
                theme: theme,
                role: role
            });
            verify(!!button, "Component exists");
            waitForRendering(button);
            clickedSpy.target = button;
            clickedSpy.clear();
            return button;
        }
        function test_hostLook_data() {
            return [
                {
                    tag: "primary",
                    role: ViewButton.Primary,
                    names: "buttonPrimary",
                    ink: "primaryForeground"
                },
                {
                    tag: "normal",
                    role: ViewButton.Normal,
                    names: "buttonNormal",
                    ink: "secondaryContainerForeground"
                },
                {
                    tag: "quiet",
                    role: ViewButton.Quiet,
                    names: "buttonQuiet",
                    ink: "primary"
                }
            ];
        }
        function test_hostLook(row) {
            const button = create(hostTheme, row.role);
            compare(String(button.SK.StyleVariation.variations), String(hostTheme[row.names]));
            compare(button.contentItem.color, desktopTheme[row.ink]);
            compare(button.height, 40);
        }
        function test_plainLook_data() {
            return [
                {
                    tag: "primary",
                    role: ViewButton.Primary,
                    ink: "actionForeground"
                },
                {
                    tag: "normal",
                    role: ViewButton.Normal,
                    ink: "contentPrimary"
                },
                {
                    tag: "quiet",
                    role: ViewButton.Quiet,
                    ink: "actionPrimary"
                }
            ];
        }
        function test_plainLook(row) {
            const button = create(plainTheme, row.role);
            compare(button.contentItem.color, plainTheme[row.ink]);
            compare(button.height, 32);
            verify(button.width > button.contentItem.implicitWidth);
            if (row.role === ViewButton.Primary)
                compare(grabImage(button).pixel(8, button.height / 2), plainTheme.actionPrimary);
        }
        function test_activate_data() {
            return [
                {
                    tag: "host",
                    theme: hostTheme
                },
                {
                    tag: "plain",
                    theme: plainTheme
                }
            ];
        }
        function test_activate(row) {
            const button = create(row.theme, ViewButton.Quiet);
            verify(button.activeFocusOnTab);
            mouseClick(button);
            compare(clickedSpy.count, 1);
            button.forceActiveFocus(Qt.TabFocusReason);
            verify(button.visualFocus);
            keyClick(Qt.Key_Space);
            keyClick(Qt.Key_Return);
            keyClick(Qt.Key_Enter);
            compare(clickedSpy.count, 4);
            button.enabled = false;
            mouseClick(button);
            keyClick(Qt.Key_Space);
            keyClick(Qt.Key_Return);
            compare(clickedSpy.count, 4);
        }
    }
}
