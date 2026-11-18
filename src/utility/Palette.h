#pragma once

#include <QColor>
#include <QString>

// Colours used by pieces that paint a QTextDocument instead of a QML item
// (syntax highlighting and the embedded console).  The UI colours in
// qml/theme/Theme.qml intentionally use the same values; this header is the
// single source of truth for the QTextDocument side.
namespace Palette {

inline QColor fromHex(const char *hex)
{
    return QColor(QString::fromLatin1(hex));
}

// Surfaces (mirror qml/theme/Theme.qml)
inline constexpr auto kWindowBackground = "#05090F";
inline constexpr auto kChrome = "#070C14";
inline constexpr auto kSurface = "#0B131D";
inline constexpr auto kEditorBackground = "#060A11";
inline constexpr auto kPanelBackground = "#04070C";
inline constexpr auto kBorder = "#132130";
inline constexpr auto kBorderStrong = "#1D3042";

// Text
inline constexpr auto kTextPrimary = "#C7D3DE";
inline constexpr auto kTextSecondary = "#8FA4B6";
inline constexpr auto kTextMuted = "#4E6478";
inline constexpr auto kAccent = "#4FD8FF";
inline constexpr auto kSuccess = "#3EF0C4";
inline constexpr auto kError = "#FF8A7A";
inline constexpr auto kWarning = "#E8C47A";

// C++ syntax colours — deep-sea set
inline constexpr auto kSyntaxKeyword = "#7FB2E8";      // cold moonlight blue
inline constexpr auto kSyntaxType = "#5FE0CF";         // bioluminescent teal
inline constexpr auto kSyntaxString = "#A6D9A0";       // kelp green
inline constexpr auto kSyntaxNumber = "#E6B887";       // anglerfish amber
inline constexpr auto kSyntaxComment = "#3A4C5E";      // sinks into the dark
inline constexpr auto kSyntaxPreprocessor = "#7C9CC9"; // dim steel blue

} // namespace Palette
