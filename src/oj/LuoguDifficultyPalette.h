#pragma once

#include <QString>

// Single source of truth for Luogu difficulty identity.
//
// Values were read from the computed style of the live difficulty label spans
// on 2026-11-13.  The CSS class names are intentionally kept beside the HEX
// values because the red label is `pink-3`, the yellow label is `gold-3`, and
// the black label is `lapis-4`; the intuitive `red/green` variables are not the
// label colours.
namespace LuoguDifficultyPalette {

struct Entry {
    const char *color;
    const char *hex;
    const char *labelClass;
};

inline constexpr Entry kEntries[] = {
    {"gray", "#BFBFBF", "lcolor--grey-3"},
    {"red", "#FE4C61", "lcolor--pink-3"},
    {"orange", "#F39C11", "lcolor--orange-3"},
    {"yellow", "#FFC116", "lcolor--gold-3"},
    {"green", "#52C41A", "lcolor--green-3"},
    {"cyan", "#13C2C2", "lcolor--cyan-3"},
    {"blue", "#3498DB", "lcolor--blue-3"},
    {"purple", "#9D3DCF", "lcolor--purple-3"},
    {"black", "#0E1D69", "lcolor--lapis-4"},
};

inline constexpr int kCount = 9;

inline int normalized(int difficulty)
{
    return difficulty >= 0 && difficulty < kCount ? difficulty : 0;
}

inline QString colorName(int difficulty)
{
    return QString::fromLatin1(kEntries[normalized(difficulty)].color);
}

inline QString hex(int difficulty)
{
    return QString::fromLatin1(kEntries[normalized(difficulty)].hex);
}

inline bool isKnown(int difficulty)
{
    return difficulty >= 0 && difficulty < kCount;
}

} // namespace LuoguDifficultyPalette
