pragma Singleton

import QtQuick

// Single source of truth for UI colours, spacing, radii and animation timings.
// The QTextDocument-side palette lives in src/utility/Palette.h and mirrors
// these values.
QtObject {
    // Surfaces
    readonly property color background: "#15181E"
    readonly property color chrome: "#1A1F27"
    readonly property color surface: "#1D222B"
    readonly property color editorBackground: "#171B22"
    readonly property color panelBackground: "#101318"
    readonly property color border: "#262C36"
    readonly property color borderStrong: "#333B47"

    // Text
    readonly property color textPrimary: "#E6EAF0"
    readonly property color textSecondary: "#929BAA"
    readonly property color textMuted: "#667085"

    // Accents and states
    readonly property color accent: "#6EA8FE"
    readonly property color accentSoft: "#1B2838"
    readonly property color success: "#79C99E"
    readonly property color error: "#E87979"
    readonly property color warning: "#E8C47A"
    readonly property color selection: "#2E4366"

    // Interactive surfaces
    readonly property color buttonHover: "#232A35"
    readonly property color buttonPressed: "#2C3542"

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
