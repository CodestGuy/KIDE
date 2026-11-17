pragma Singleton

import QtQuick

// Single source of truth for UI colours, spacing, radii and animation timings.
// The QTextDocument-side palette lives in src/utility/Palette.h and mirrors
// these values.
QtObject {
    // Surfaces — deep-sea night: near-black blues, darkest at the code surface.
    readonly property color background: "#05090F"
    readonly property color chrome: "#070C14"
    readonly property color surface: "#0B131D"
    readonly property color editorBackground: "#060A11"
    readonly property color panelBackground: "#04070C"
    readonly property color border: "#132130"
    readonly property color borderStrong: "#1D3042"

    // Text
    readonly property color textPrimary: "#C7D3DE"
    readonly property color textSecondary: "#8FA4B6"
    readonly property color textMuted: "#4E6478"

    // Accents and states
    readonly property color accent: "#4FD8FF"
    readonly property color accentSoft: "#0B2230"
    readonly property color success: "#3EF0C4"
    readonly property color error: "#FF8A7A"
    readonly property color warning: "#E8C47A"
    readonly property color selection: "#123A4A"

    // Interactive surfaces
    readonly property color buttonHover: "#0E1A26"
    readonly property color buttonPressed: "#132433"

    // Deep-sea editor chrome
    readonly property color abyssHairline: "#3A6E86"     // fading divider lines (used at low alpha)
    readonly property color abyssLineNumber: "#2E4054"   // resting line numbers
    readonly property color abyssLineNumberActive: "#7FA3BF"
    readonly property color abyssMarineSnow: "#9FE9DF"   // drifting particles
    readonly property color abyssPrimary: "#E3F7F3"      // text on the primary (Run) pill

    // Abyss bioluminescence — deep-sea accents for the editor error tentacle,
    // the error-line highlight and the compile-success edge glow.  Additive to
    // the existing palette; nothing above changes.
    readonly property color abyssGlow: "#3EF0C4"        // primary bioluminescent cyan-teal
    readonly property color abyssGlowCyan: "#4FD8FF"     // cooler highlight
    readonly property color abyssTentacleDark: "#06303C" // tentacle base (shadowed)
    readonly property color abyssTentacleMid: "#1FA8C2"  // tentacle mid tone
    readonly property color abyssTentacleRim: "#B9FFF6"  // wet rim light / tip
    readonly property color abyssErrorTint: "#3EF0C4"    // error-line highlight tint

    // Geometry
    readonly property int radiusSmall: 6
    readonly property int radiusMedium: 8
    readonly property int radiusLarge: 12
    readonly property int topBarHeight: 56
    readonly property int statusBarHeight: 28
    readonly property int editorHeaderHeight: 34
    readonly property int consoleHeaderHeight: 34

    // Spacing scale
    readonly property int spacingXs: 4
    readonly property int spacingSm: 8
    readonly property int spacingMd: 12
    readonly property int spacingLg: 16
    readonly property int spacingXl: 24

    // Animation timings (ms)
    readonly property int durationFast: 120
    readonly property int durationNormal: 180
}
