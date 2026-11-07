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

// Surfaces
inline constexpr auto kWindowBackground = "#15181E";
inline constexpr auto kChrome = "#1A1F27";
inline constexpr auto kSurface = "#1D222B";
inline constexpr auto kEditorBackground = "#171B22";
inline constexpr auto kPanelBackground = "#101318";
inline constexpr auto kBorder = "#262C36";
inline constexpr auto kBorderStrong = "#333B47";

// Text
inline constexpr auto kTextPrimary = "#E6EAF0";
inline constexpr auto kTextSecondary = "#929BAA";
inline constexpr auto kTextMuted = "#667085";
inline constexpr auto kAccent = "#6EA8FE";
inline constexpr auto kSuccess = "#79C99E";
inline constexpr auto kError = "#E87979";
inline constexpr auto kWarning = "#E8C47A";

// C++ syntax colours
inline constexpr auto kSyntaxKeyword = "#C792EA";
inline constexpr auto kSyntaxType = "#7FDBCA";
inline constexpr auto kSyntaxString = "#C3E88D";
inline constexpr auto kSyntaxNumber = "#F78C6C";
inline constexpr auto kSyntaxComment = "#6B7A90";
inline constexpr auto kSyntaxPreprocessor = "#82AAFF";

} // namespace Palette
