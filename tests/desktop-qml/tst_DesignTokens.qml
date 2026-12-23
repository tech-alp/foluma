import QtQuick
import QtTest
import Foluma.Desktop

// DESIGN.md must say what the theme does.
TestCase {
    id: root
    name: "DesignTokens"
    property string design
    DesktopTheme {
        id: lightTheme
        seedColor: "#a7e9c8"
    }
    DesktopTheme {
        id: darkTheme
        dark: true
        seedColor: "#a7e9c8"
    }
    function initTestCase(): void {
        const request = new XMLHttpRequest();
        request.open("GET", Qt.resolvedUrl("../../DESIGN.md"), false);
        request.send();
        design = request.responseText;
        verify(design.startsWith("---"));
    }
    // The entries of one group in the front matter.
    function group(name: string): string {
        return design.match(new RegExp("^" + name + ":\\n((?: .*\\n)+)", "m"))[1];
    }
    function matches(text: string, pattern: var): var {
        const found = [];
        for (let match; (match = pattern.exec(text)); )
            found.push(match);
        return found;
    }
    // CSS puts the alpha last, QML first.
    function css(value: color): string {
        const hex = value.toString();
        return hex.length === 9 ? "#" + hex.slice(3) + hex.slice(1, 3) : hex;
    }
    function test_colors_data(): var {
        return [
            {
                tag: "dark",
                theme: darkTheme,
                entries: matches(group("colors"), /^  (\w+): "(#\w+)"/gm)
            },
            {
                tag: "light",
                theme: lightTheme,
                entries: matches(design, /^\| (\w+) \| `(#\w+)` \|/gm)
            }
        ];
    }
    function test_colors(row): void {
        verify(row.entries.length > 20);
        for (const [, name, value] of row.entries)
            compare(name + " " + value, name + " " + css(row.theme[name]));
    }
    function test_fonts(): void {
        const entries = matches(group("typography"), /^  (\w+):\n    fontFamily: (.*)\n    fontSize: (\d+)px\n    fontWeight: (\d+)/gm);
        compare(entries.length, 6);
        for (const [, name, family, size, weight] of entries) {
            const face = darkTheme[name + "Font"];
            compare([name, face.family, face.pixelSize, face.weight].join(), [name, family, size, weight].join());
        }
    }
    function test_sizes_data(): var {
        return [
            {
                tag: "rounded",
                prefix: "radius"
            },
            {
                tag: "spacing",
                prefix: "spacing"
            }
        ];
    }
    function test_sizes(row): void {
        const entries = matches(group(row.tag), /^  (\w+): (\d+)px/gm);
        verify(entries.length >= 5);
        for (const [, name, value] of entries)
            compare(name + " " + value, name + " " + darkTheme[row.prefix + name[0].toUpperCase() + name.slice(1)]);
    }
}
