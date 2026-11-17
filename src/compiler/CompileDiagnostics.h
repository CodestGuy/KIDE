#pragma once

#include <QFileInfo>
#include <QRegularExpression>
#include <QString>

// Lightweight GCC/Clang diagnostic line parser.  It extracts the first real
// "error:" location from accumulated compiler output so the editor can point a
// marker at the offending source line.  GCC/MinGW diagnostics follow the stable
// "<file>:<line>:<col>: error: <message>" convention, so a single regular
// expression (Qt's own QRegularExpression, no third-party dependency) is the
// lightest correct reuse for this format.
//
// It never fabricates a location: when no parseable error line exists the
// result is simply invalid.
namespace CompileDiagnostics {

struct FirstError
{
    bool valid = false;
    int line = 0;        // 1-based source line, as reported by the compiler
    int column = 0;      // 1-based column, 0 when the compiler omitted it
    QString message;     // the text after "error:"
};

// Parses the full, accumulated compiler output and returns the first line that
// carries an "error:" diagnostic for the compiled snapshot.  Notes, warnings
// and "In function" context lines are skipped.  When sourceFileName is supplied,
// diagnostics from included headers are ignored so the editor never points at a
// line number that belongs to a different file.  Linker errors without a line
// number (e.g. "undefined reference") stay invalid so no false marker appears.
inline FirstError firstError(const QString &output,
                             const QString &sourceFileName = QString())
{
    // Matches: path (may contain ':' on Windows drives), line, optional column,
    // the severity word, and the trailing message.  Anchored at a line start.
    static const QRegularExpression re(
        QStringLiteral(R"(^((?:[A-Za-z]:)?[^\n:]*):(\d+):(?:(\d+):)?\s*(error|fatal error)\s*:\s*(.*)$)"),
        QRegularExpression::MultilineOption | QRegularExpression::CaseInsensitiveOption);

    auto it = re.globalMatch(output);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        if (!sourceFileName.isEmpty()
            && QFileInfo(m.captured(1)).fileName().compare(
                   sourceFileName, Qt::CaseInsensitive) != 0) {
            continue;
        }
        bool lineOk = false;
        const int line = m.captured(2).toInt(&lineOk);
        if (!lineOk || line <= 0)
            continue;
        const int column = m.captured(3).toInt();
        FirstError result;
        result.valid = true;
        result.line = line;
        result.column = column;
        result.message = m.captured(5).trimmed();
        return result;
    }
    return {};
}

} // namespace CompileDiagnostics
