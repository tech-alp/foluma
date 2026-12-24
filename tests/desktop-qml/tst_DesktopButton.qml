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
    Component {
        id: fab
        DesktopFab {
            theme: desktopTheme
            symbol: "pencil-simple"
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
        function test_iconButton_data() {
            return [
                {
                    tag: "key",
                    component: icon,
                    size: 32,
                    ink: "primaryForeground",
                    surface: "primary"
                },
                {
                    tag: "fab",
                    component: fab,
                    size: 40,
                    ink: "primaryContainerForeground",
                    surface: "primaryContainer"
                }
            ];
        }
        function test_iconButton(row) {
            failOnWarning(/./);
            const button = createTemporaryObject(row.component, root);
            verify(!!button, "Component exists");
            compare([button.width, button.height], [row.size, row.size]);
            compare(button.contentItem.children[0].color, desktopTheme[row.ink]);
            waitForRendering(button);
            const image = grabImage(button);
            // The surface reaches the edges, and the icon has the same space on each side.
            compare(image.pixel(1, row.size / 2), desktopTheme[row.surface]);
            const box = [row.size, row.size, -1, -1];
            for (let y = 4; y < row.size - 4; ++y)
                for (let x = 4; x < row.size - 4; ++x)
                    if (!Qt.colorEqual(image.pixel(x, y), desktopTheme[row.surface])) {
                        box[0] = Math.min(box[0], x);
                        box[1] = Math.min(box[1], y);
                        box[2] = Math.max(box[2], x);
                        box[3] = Math.max(box[3], y);
                    }
            verify(box[2] > box[0]);
            fuzzyCompare(box[0] + box[2], row.size - 1, 2);
            fuzzyCompare(box[1] + box[3], row.size - 1, 2);
        }
    }
}
