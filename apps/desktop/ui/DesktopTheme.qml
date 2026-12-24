import QtQuick
import Qavsi.Material3.Theme

// The look of the desktop shell and of every Qavsi control in it. Surfaces and text are neutral;
// only the accent roles come from the seed colour and the scheme of the settings.
Material3Theme {
    id: theme
    readonly property color popup: dark ? "#262626" : "#ffffff"
    // Lies over any surface.
    readonly property color hover: Qt.alpha(surfaceForeground, dark ? 0.07 : 0.05)
    // Running text; surfaceForeground is for titles and controls.
    readonly property color bodyForeground: dark ? "#c2c2c2" : "#4d4d4d"

    dynamicColors: true
    fontFamily: "Inter Variable"

    // The window behind the page.
    surfaceDim: dark ? "#0f0f0f" : "#f1f1f1"
    // The page.
    surface: dark ? "#181818" : "#ffffff"
    surfaceBright: surface
    surfaceContainer: surface
    surfaceContainerLow: surface
    surfaceContainerLowest: surface
    // Fields and bubbles on the page.
    surfaceContainerHigh: dark ? "#222222" : "#f5f5f5"
    surfaceContainerHighest: dark ? "#2b2b2b" : "#ececec"
    surfaceVariant: surfaceContainerHighest
    surfaceForeground: dark ? "#ededed" : "#1a1a1a"
    surfaceVariantForeground: dark ? "#9b9b9b" : "#6b6b6b"
    // The selected item of a list. Mixed from the card colour, so it stands out on a card and on the page.
    secondaryContainer: Qt.tint(popup, Qt.alpha(surfaceForeground, dark ? 0.09 : 0.12))
    secondaryContainerForeground: surfaceForeground
    inverseSurface: dark ? "#ededed" : "#1a1a1a"
    inverseSurfaceForeground: dark ? "#181818" : "#ffffff"
    // Quiet tints of the accent and of the error colour. primaryContainer stays the strong one of the scheme.
    readonly property color accentTint: Qt.tint(surface, Qt.alpha(primary, 0.15))
    readonly property color accentTintForeground: dark ? Qt.lighter(primary, 1.2) : Qt.darker(primary, 1.3)
    errorContainer: Qt.tint(surface, Qt.alpha(error, dark ? 0.2 : 0.13))
    errorContainerForeground: dark ? error : Qt.darker(error, 1.2)
    outline: dark ? "#757575" : "#8a8a8a"
    outlineVariant: Qt.alpha(dark ? "#ffffff" : "#000000", 0.09)

    readonly property font uiFont: face(13, 450)
    readonly property font uiStrongFont: face(13, 550)
    readonly property font smallFont: face(12, 450)
    readonly property font chatFont: face(14, 450)
    readonly property font chatStrongFont: face(14, 550)
    // The question of a dialog.
    readonly property font titleFont: face(18, 600)
    // Qt picks a named instance for a weight; the axis gives the weights between them.
    function face(pixelSize: int, weight: int, family = fontFamily, letterSpacing = 0): font {
        return Qt.font({
            family,
            pixelSize,
            weight,
            letterSpacing,
            variableAxes: {
                wght: weight
            },
            features: {
                ss03: 1,
                cv01: 1
            }
        });
    }
}
