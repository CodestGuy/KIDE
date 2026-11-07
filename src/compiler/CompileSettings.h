#pragma once

#include <QStringList>

// Central place for the flags used to compile student programs.  Changing the
// language standard or optimisation level for the whole IDE happens here.
namespace CompileSettings {

inline QStringList arguments()
{
    return {
        QStringLiteral("-std=c++17"),
        QStringLiteral("-O2"),
        QStringLiteral("-Wall"),
    };
}

inline QString standardName()
{
    return QStringLiteral("C++17");
}

} // namespace CompileSettings
