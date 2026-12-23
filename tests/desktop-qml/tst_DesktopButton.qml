import QtQuick
import QtTest
import Qavsi.Material3.Style
import Qt.labs.StyleKit as SK
import Foluma.Desktop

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
    Component {
        id: quiet
        DesktopButton {
            text: "Cancel"
        }
    }
    Component {
        id: key
        DesktopButton {
            text: "Open"
            symbol: "folder-open"
            key: true
        }
    }
    Component {
        id: danger
        DesktopButton {
            text: "Don’t save"
            danger: true
        }
    }
    Component {
        id: dangerKey
        DesktopButton {
            text: "Discard"
            danger: true
            key: true
        }
    }
    Component {
        id: icon
        KeyIconButton {
            theme: desktopTheme
            symbol: "arrow-up-bold"
        }
    }
    SignalSpy {
        id: clickedSpy
        signalName: "clicked"
    }
    TestCase {
        name: "DesktopButton"
        when: windowShown
        function test_look_data() {
            return [
                {
                    tag: "quiet",
                    component: quiet,
                    ink: "surfaceVariantForeground",
                    surface: ""
                },
                {
                    tag: "key",
                    component: key,
                    ink: "primaryForeground",
                    surface: "primary"
                },
                {
                    tag: "danger",
                    component: danger,
                    ink: "error",
                    surface: ""
                },
                {
                    tag: "danger key",
                    component: dangerKey,
                    ink: "errorForeground",
                    surface: "error"
                }
            ];
        }
        function test_look(row) {
            failOnWarning(/./);
            const button = createTemporaryObject(row.component, root);
            verify(!!button, "Component exists");
            compare(button.contentItem.color, desktopTheme[row.ink]);
            waitForRendering(button);
            // Left of the text, inside the 32 pixels that the style paints.
            const image = grabImage(button);
            compare(image.pixel(8, button.height / 2), row.surface ? desktopTheme[row.surface] : Qt.color("#ffffff"));
            clickedSpy.target = button;
            clickedSpy.clear();
            mouseClick(button);
            tryCompare(clickedSpy, "count", 1);
        }
        function test_iconIsCentred() {
            const button = createTemporaryObject(icon, root);
            verify(!!button, "Component exists");
            const glyph = button.contentItem.children[0];
            const centre = glyph.mapToItem(button, glyph.width / 2, glyph.height / 2);
            compare(centre, Qt.point(button.width / 2, button.height / 2));
        }
    }
}
