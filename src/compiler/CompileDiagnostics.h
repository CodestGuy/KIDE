#pragma once

#include <QFileInfo>
#include <QRegularExpression>
#include <QString>
#include <QtGlobal>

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

namespace detail {

inline int offsetForLineColumn(const QString &source, int line, int column)
{
    if (line < 1)
        return -1;
    int offset = 0;
    for (int current = 1; current < line; ++current) {
        const int newline = source.indexOf(QLatin1Char('\n'), offset);
        if (newline < 0)
            return -1;
        offset = newline + 1;
    }
    return qBound(0, offset + qMax(0, column - 1), source.size());
}

// Finds the end of the last real code token before `anchor`, skipping
// whitespace, comments, and string/character contents.  Missing semicolons are
// reported by GCC at the next token, but the semicolon belongs immediately
// after this previous token.
inline int semicolonInsertionPoint(const QString &source, int anchor)
{
    bool lineComment = false;
    bool blockComment = false;
    bool stringLiteral = false;
    bool charLiteral = false;
    int lastCodeEnd = -1;
    const int end = qBound(0, anchor, source.size());

    for (int i = 0; i < end; ++i) {
        const QChar c = source.at(i);
        const QChar next = (i + 1 < source.size()) ? source.at(i + 1) : QChar();

        if (lineComment) {
            if (c == QLatin1Char('\n'))
                lineComment = false;
            continue;
        }
        if (blockComment) {
            if (c == QLatin1Char('*') && next == QLatin1Char('/')) {
                blockComment = false;
                ++i;
            }
            continue;
        }
        if (stringLiteral) {
            if (c == QLatin1Char('\\')) {
                ++i;
            } else if (c == QLatin1Char('"')) {
                stringLiteral = false;
                lastCodeEnd = i + 1;
            }
            continue;
        }
        if (charLiteral) {
            if (c == QLatin1Char('\\')) {
                ++i;
            } else if (c == QLatin1Char('\'')) {
                charLiteral = false;
                lastCodeEnd = i + 1;
            }
            continue;
        }

        if (c == QLatin1Char('/') && next == QLatin1Char('/')) {
            lineComment = true;
            ++i;
            continue;
        }
        if (c == QLatin1Char('/') && next == QLatin1Char('*')) {
            blockComment = true;
            ++i;
            continue;
        }
        if (c == QLatin1Char('"')) {
            stringLiteral = true;
            continue;
        }
        if (c == QLatin1Char('\'')) {
            charLiteral = true;
            continue;
        }
        if (!c.isSpace())
            lastCodeEnd = i + 1;
    }
    return lastCodeEnd;
}

inline void remapMissingSemicolon(FirstError &error, const QString &source)
{
    static const QRegularExpression missingSemicolon(
        QStringLiteral(R"(expected\s+(?:(?:','\s+or\s+)?';'|initializer))"),
        QRegularExpression::CaseInsensitiveOption);
    if (!error.valid || source.isEmpty()
        || !missingSemicolon.match(error.message).hasMatch()) {
        return;
    }

    const int anchor = offsetForLineColumn(source, error.line, error.column);
    if (anchor < 0)
        return;
    const int insertion = semicolonInsertionPoint(source, anchor);
    if (insertion <= 0)
        return;

    const int lineStart = source.lastIndexOf(QLatin1Char('\n'), insertion - 1) + 1;
    int line = 1;
    for (int i = 0; i < lineStart; ++i) {
        if (source.at(i) == QLatin1Char('\n'))
            ++line;
    }
    error.line = line;
    error.column = insertion - lineStart + 1;
}

} // namespace detail

// Parses the full, accumulated compiler output and returns the first line that
// carries an "error:" diagnostic for the compiled snapshot.  Notes, warnings
// and "In function" context lines are skipped.  When sourceFileName is supplied,
// diagnostics from included headers are ignored so the editor never points at a
// line number that belongs to a different file.  When sourceText is supplied,
// a missing-semicolon diagnostic is moved from GCC's look-ahead token to the
// actual end of the preceding statement, which is where the semicolon belongs.
// Linker errors without a line number (e.g. "undefined reference") stay invalid
// so no false marker appears.
inline FirstError firstError(const QString &output,
                             const QString &sourceFileName = QString(),
                             const QString &sourceText = QString())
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
        detail::remapMissingSemicolon(result, sourceText);
        return result;
    }
    return {};
}

} // namespace CompileDiagnostics
