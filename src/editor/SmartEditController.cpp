#include "editor/SmartEditController.h"

#include <QTextBlock>
#include <QTextCursor>

#include <algorithm>

namespace {

constexpr int kIndentWidth = 4;
constexpr int kMaxRawDelimiter = 16;

bool isIdentifierCharacter(QChar character)
{
    return character.isLetterOrNumber() || character == QLatin1Char('_');
}

// Replace comments and literal contents with spaces while preserving all
// offsets/newlines.  Used only by the lightweight template-name scanner.
QString maskCommentsAndStrings(const QString &source)
{
    QString masked = source;
    auto blank = [&masked](int position) {
        if (masked.at(position) != QLatin1Char('\n')
            && masked.at(position).unicode() != 0x2029)
            masked[position] = QLatin1Char(' ');
    };

    enum class State { Normal, String, Character, LineComment, BlockComment, Raw };
    State state = State::Normal;
    QString rawDelimiter;
    int index = 0;
    while (index < masked.size()) {
        const QChar character = masked.at(index);
        if (state == State::Normal) {
            if (character == QLatin1Char('/') && index + 1 < masked.size()
                && masked.at(index + 1) == QLatin1Char('/')) {
                blank(index);
                blank(index + 1);
                state = State::LineComment;
                index += 2;
                continue;
            }
            if (character == QLatin1Char('/') && index + 1 < masked.size()
                && masked.at(index + 1) == QLatin1Char('*')) {
                blank(index);
                blank(index + 1);
                state = State::BlockComment;
                index += 2;
                continue;
            }
            if (character == QLatin1Char('R') && index + 1 < masked.size()
                && masked.at(index + 1) == QLatin1Char('"')) {
                int delimiterEnd = index + 2;
                QString delimiter;
                while (delimiterEnd < masked.size()
                       && masked.at(delimiterEnd) != QLatin1Char('(')
                       && delimiter.size() < kMaxRawDelimiter) {
                    delimiter.append(masked.at(delimiterEnd));
                    ++delimiterEnd;
                }
                if (delimiterEnd < masked.size()
                    && masked.at(delimiterEnd) == QLatin1Char('(')) {
                    for (int position = index; position <= delimiterEnd; ++position)
                        blank(position);
                    state = State::Raw;
                    rawDelimiter = delimiter;
                    index = delimiterEnd + 1;
                    continue;
                }
            }
            if (character == QLatin1Char('"') || character == QLatin1Char('\'')) {
                state = character == QLatin1Char('"') ? State::String : State::Character;
                blank(index);
                ++index;
                continue;
            }
            ++index;
            continue;
        }

        if (state == State::String || state == State::Character) {
            const QChar quote = state == State::String ? QLatin1Char('"') : QLatin1Char('\'');
            blank(index);
            if (character == QLatin1Char('\\') && index + 1 < masked.size()) {
                blank(index + 1);
                index += 2;
                continue;
            }
            if (character == quote)
                state = State::Normal;
            ++index;
            continue;
        }

        if (state == State::LineComment) {
            blank(index);
            if (character == QLatin1Char('\n') || character.unicode() == 0x2029)
                state = State::Normal;
            ++index;
            continue;
        }

        if (state == State::BlockComment) {
            blank(index);
            if (character == QLatin1Char('*') && index + 1 < masked.size()
                && masked.at(index + 1) == QLatin1Char('/')) {
                blank(index + 1);
                state = State::Normal;
                index += 2;
                continue;
            }
            ++index;
            continue;
        }

        // Raw string contents, including the closing delimiter.
        if (character == QLatin1Char(')')) {
            const int quoteIndex = index + 1 + rawDelimiter.size();
            if (quoteIndex < masked.size()
                && masked.mid(index + 1, rawDelimiter.size()) == rawDelimiter
                && masked.at(quoteIndex) == QLatin1Char('"')) {
                for (int position = index; position <= quoteIndex; ++position)
                    blank(position);
                state = State::Normal;
                index = quoteIndex + 1;
                continue;
            }
        }
        blank(index);
        ++index;
    }
    return masked;
}

int matchingAngleEnd(const QString &code, int opening)
{
    if (opening < 0 || opening >= code.size() || code.at(opening) != QLatin1Char('<'))
        return -1;
    int depth = 0;
    for (int index = opening; index < code.size(); ++index) {
        if (code.at(index) == QLatin1Char('<'))
            ++depth;
        else if (code.at(index) == QLatin1Char('>')) {
            --depth;
            if (depth == 0)
                return index;
        }
    }
    return -1;
}

QString readIdentifier(const QString &code, int &position)
{
    while (position < code.size()
           && (code.at(position) == QLatin1Char(' ') || code.at(position) == QLatin1Char('\t')
               || code.at(position) == QLatin1Char('\n') || code.at(position).unicode() == 0x2029))
        ++position;
    const int start = position;
    while (position < code.size() && isIdentifierCharacter(code.at(position)))
        ++position;
    return code.mid(start, position - start);
}

const QSet<QString> &standardTemplateNames()
{
    static const QSet<QString> names = {
        QStringLiteral("vector"), QStringLiteral("map"), QStringLiteral("set"),
        QStringLiteral("unordered_map"), QStringLiteral("unordered_set"),
        QStringLiteral("multimap"), QStringLiteral("multiset"), QStringLiteral("pair"),
        QStringLiteral("tuple"), QStringLiteral("array"), QStringLiteral("queue"),
        QStringLiteral("stack"), QStringLiteral("priority_queue"), QStringLiteral("deque"),
        QStringLiteral("list"), QStringLiteral("forward_list"), QStringLiteral("bitset"),
        QStringLiteral("optional"), QStringLiteral("variant"), QStringLiteral("function"),
        QStringLiteral("shared_ptr"), QStringLiteral("unique_ptr"), QStringLiteral("weak_ptr"),
        QStringLiteral("basic_string"), QStringLiteral("allocator"),
        QStringLiteral("numeric_limits"), QStringLiteral("complex"), QStringLiteral("valarray"),
        QStringLiteral("ratio"), QStringLiteral("duration"), QStringLiteral("time_point"),
        QStringLiteral("integral_constant"), QStringLiteral("enable_if"),
        QStringLiteral("conditional"), QStringLiteral("is_same"), QStringLiteral("decay"),
        QStringLiteral("remove_reference"), QStringLiteral("iterator_traits"),
        QStringLiteral("reverse_iterator"), QStringLiteral("move_iterator"),
        QStringLiteral("basic_istream"), QStringLiteral("basic_ostream"),
        QStringLiteral("stringstream"), QStringLiteral("istringstream"),
        QStringLiteral("ostringstream"), QStringLiteral("fstream"), QStringLiteral("ifstream"),
        QStringLiteral("ofstream"), QStringLiteral("span"),
    };
    return names;
}

bool isCastKeyword(const QString &token)
{
    return token == QStringLiteral("static_cast") || token == QStringLiteral("dynamic_cast")
        || token == QStringLiteral("reinterpret_cast") || token == QStringLiteral("const_cast");
}

} // namespace

SmartEditController::SmartEditController(QObject *parent)
    : QObject(parent)
{
}

void SmartEditController::attach(QQuickTextDocument *document)
{
    attachDocument(document ? document->textDocument() : nullptr);
}

void SmartEditController::attachDocument(QTextDocument *document)
{
    m_document = document;
    m_pairs.clear();
    m_tabs.clear();
    m_customTemplateCacheSource.clear();
    m_customTemplateCache.clear();
}

void SmartEditController::detach()
{
    attachDocument(nullptr);
}

void SmartEditController::clearState()
{
    m_pairs.clear();
    m_tabs.clear();
}

QVariantMap SmartEditController::result(bool handled, int cursorPosition, int selectionStart,
                                        int selectionEnd) const
{
    QVariantMap value;
    value.insert(QStringLiteral("handled"), handled);
    value.insert(QStringLiteral("cursorPosition"), cursorPosition);
    value.insert(QStringLiteral("selectionStart"), selectionStart);
    value.insert(QStringLiteral("selectionEnd"), selectionEnd);
    return value;
}

QVariantMap SmartEditController::unhandled(int cursorPosition, int selectionStart,
                                           int selectionEnd) const
{
    return result(false, cursorPosition, selectionStart, selectionEnd);
}

int SmartEditController::documentLength() const
{
    if (!m_document)
        return 0;
    return std::max(0, m_document->characterCount() - 1);
}

int SmartEditController::validPosition(int position) const
{
    return std::clamp(position, 0, documentLength());
}

QChar SmartEditController::charAt(int position) const
{
    if (!m_document || position < 0 || position >= documentLength())
        return QChar();
    return m_document->characterAt(position);
}

bool SmartEditController::isOpening(QChar character)
{
    return character == QLatin1Char('"') || character == QLatin1Char('\'')
        || character == QLatin1Char('(') || character == QLatin1Char('[')
        || character == QLatin1Char('{') || character == QLatin1Char('<');
}

bool SmartEditController::isClosing(QChar character)
{
    return character == QLatin1Char('"') || character == QLatin1Char('\'')
        || character == QLatin1Char(')') || character == QLatin1Char(']')
        || character == QLatin1Char('}') || character == QLatin1Char('>');
}

QChar SmartEditController::matchingClose(QChar opening)
{
    switch (opening.unicode()) {
    case '"':
        return QLatin1Char('"');
    case '\'':
        return QLatin1Char('\'');
    case '(':
        return QLatin1Char(')');
    case '[':
        return QLatin1Char(']');
    case '{':
        return QLatin1Char('}');
    case '<':
        return QLatin1Char('>');
    default:
        return QChar();
    }
}

bool SmartEditController::isEscapedAt(int position) const
{
    if (!m_document || position <= 0)
        return false;
    const QString text = m_document->toPlainText();
    int index = std::min(position, static_cast<int>(text.size())) - 1;
    int backslashes = 0;
    while (index >= 0 && text.at(index) == QLatin1Char('\\')) {
        ++backslashes;
        --index;
    }
    return (backslashes % 2) == 1;
}

bool SmartEditController::isRawStringPrefixAt(int position) const
{
    if (!m_document || position <= 0)
        return false;
    const QString text = m_document->toPlainText();
    if (position > text.size() || text.at(position - 1) != QLatin1Char('R'))
        return false;
    if (position == 1)
        return true;

    const QChar previous = text.at(position - 2);
    if (!(previous.isLetterOrNumber() || previous == QLatin1Char('_')))
        return true;

    // Valid C++ raw-string prefixes end with R: uR, UR, LR and u8R.
    if (position >= 2) {
        const QString two = text.mid(position - 2, 2);
        if (two == QStringLiteral("uR") || two == QStringLiteral("UR")
            || two == QStringLiteral("LR"))
            return true;
    }
    if (position >= 3 && text.mid(position - 3, 3) == QStringLiteral("u8R"))
        return true;
    return false;
}

bool SmartEditController::isDigitSeparatorAt(int position) const
{
    return position > 0 && position < documentLength() && charAt(position - 1).isDigit()
        && charAt(position).isDigit();
}

bool SmartEditController::isIncludeContextAt(int cursor) const
{
    if (!m_document)
        return false;
    const QTextBlock block = m_document->findBlock(cursor);
    const QString line = block.text().left(std::max(0, cursor - block.position()));
    int index = 0;
    while (index < line.size()
           && (line.at(index) == QLatin1Char(' ') || line.at(index) == QLatin1Char('\t')))
        ++index;
    if (index >= line.size() || line.at(index) != QLatin1Char('#'))
        return false;
    ++index;
    while (index < line.size()
           && (line.at(index) == QLatin1Char(' ') || line.at(index) == QLatin1Char('\t')))
        ++index;

    const int directiveStart = index;
    while (index < line.size() && isIdentifierCharacter(line.at(index)))
        ++index;
    const QString directive = line.mid(directiveStart, index - directiveStart);
    if (directive != QStringLiteral("include") && directive != QStringLiteral("include_next"))
        return false;
    while (index < line.size()
           && (line.at(index) == QLatin1Char(' ') || line.at(index) == QLatin1Char('\t')))
        ++index;
    return index == line.size();
}

bool SmartEditController::hasUntrackedAngleCloseAhead(int cursor)
{
    if (!m_document)
        return false;
    const QTextBlock block = m_document->findBlock(cursor);
    const QString line = block.text();
    const int start = std::max(0, cursor - block.position());
    for (int index = start; index < line.size(); ++index) {
        if (line.at(index) != QLatin1Char('>'))
            continue;
        const int position = block.position() + index;
        if (findPairByClose(position, QLatin1Char('>')) < 0)
            return true;
    }
    return false;
}

QString SmartEditController::previousIdentifierToken(int cursor) const
{
    if (!m_document)
        return {};
    const QString source = m_document->toPlainText();
    int index = std::min(cursor, static_cast<int>(source.size())) - 1;
    while (index >= 0
           && (source.at(index) == QLatin1Char(' ') || source.at(index) == QLatin1Char('\t')))
        --index;
    if (index < 0 || !isIdentifierCharacter(source.at(index)))
        return {};
    const int end = index + 1;
    while (index >= 0 && isIdentifierCharacter(source.at(index)))
        --index;
    return source.mid(index + 1, end - index - 1);
}

QSet<QString> SmartEditController::customTemplateNames() const
{
    if (!m_document)
        return {};
    const QString source = m_document->toPlainText();
    if (m_customTemplateCacheSource == source)
        return m_customTemplateCache;

    m_customTemplateCacheSource = source;
    m_customTemplateCache.clear();
    const QString code = maskCommentsAndStrings(source);
    int index = 0;
    while (index < code.size()) {
        if (!isIdentifierCharacter(code.at(index))) {
            ++index;
            continue;
        }
        const int tokenStart = index;
        while (index < code.size() && isIdentifierCharacter(code.at(index)))
            ++index;
        const QString token = code.mid(tokenStart, index - tokenStart);
        if (token != QStringLiteral("template"))
            continue;

        int opening = index;
        while (opening < code.size()
               && (code.at(opening) == QLatin1Char(' ') || code.at(opening) == QLatin1Char('\t')
                   || code.at(opening) == QLatin1Char('\n')
                   || code.at(opening).unicode() == 0x2029))
            ++opening;
        if (opening >= code.size() || code.at(opening) != QLatin1Char('<'))
            continue;

        const int closing = matchingAngleEnd(code, opening);
        if (closing < 0)
            continue;

        int after = closing + 1;
        const QString keyword = readIdentifier(code, after);
        if (keyword != QStringLiteral("class") && keyword != QStringLiteral("struct")
            && keyword != QStringLiteral("using"))
            continue;
        const QString name = readIdentifier(code, after);
        if (!name.isEmpty())
            m_customTemplateCache.insert(name);
        index = after;
    }
    return m_customTemplateCache;
}

bool SmartEditController::anglePairingAllowed(int cursor)
{
    if (!m_document || contextAt(cursor) != Context::Normal)
        return false;
    if (isIncludeContextAt(cursor)) {
        if (hasUntrackedAngleCloseAhead(cursor))
            return false;
        return true;
    }

    const QString token = previousIdentifierToken(cursor);
    if (token.isEmpty())
        return false;
    const bool highConfidence = token == QStringLiteral("template") || isCastKeyword(token)
        || standardTemplateNames().contains(token) || customTemplateNames().contains(token);
    if (!highConfidence)
        return false;
    return !hasUntrackedAngleCloseAhead(cursor);
}

bool SmartEditController::consumeAngleCloseForOperator(const QString &text, int cursor,
                                                       QVariantMap *result)
{
    if (!m_document || !result || text.size() != 1
        || (text.at(0) != QLatin1Char('<') && text.at(0) != QLatin1Char('=')))
        return false;

    const int pairIndex = findPairByClose(cursor, QLatin1Char('>'));
    if (pairIndex < 0)
        return false;

    const PairMark mark = m_pairs.at(pairIndex);
    const int openPosition = mark.openCursor.position();
    const int closePosition = mark.closeCursor.position();
    if (mark.open != QLatin1Char('<') || openPosition + 1 != closePosition
        || cursor != closePosition)
        return false;

    // Typing '<' or '=' immediately inside an empty auto-paired <> means the
    // user is writing an operator (<<, <=), not a template argument list.
    // Drop the auto-close and insert the operator in the same undo block.
    m_pairs.removeAt(pairIndex);
    QTextCursor textCursor(m_document);
    textCursor.beginEditBlock();
    textCursor.setPosition(closePosition);
    textCursor.deleteChar();
    textCursor.setPosition(cursor);
    textCursor.insertText(text);
    textCursor.endEditBlock();

    *result = this->result(true, cursor + 1, cursor + 1, cursor + 1);
    return true;
}

SmartEditController::Context SmartEditController::contextAt(int position) const
{
    if (!m_document)
        return Context::Normal;

    const QString text = m_document->toPlainText();
    const int limit = std::clamp(position, 0, static_cast<int>(text.size()));
    Context state = Context::Normal;
    QString rawDelimiter;
    int index = 0;

    while (index < limit) {
        const QChar character = text.at(index);

        if (state == Context::Normal) {
            if (character == QLatin1Char('/') && index + 1 < limit
                && text.at(index + 1) == QLatin1Char('/')) {
                state = Context::LineComment;
                index += 2;
                continue;
            }
            if (character == QLatin1Char('/') && index + 1 < limit
                && text.at(index + 1) == QLatin1Char('*')) {
                state = Context::BlockComment;
                index += 2;
                continue;
            }
            if (character == QLatin1Char('R') && index + 1 < limit
                && text.at(index + 1) == QLatin1Char('"')) {
                int delimiterEnd = index + 2;
                QString delimiter;
                bool valid = true;
                while (delimiterEnd < limit && text.at(delimiterEnd) != QLatin1Char('(')) {
                    const QChar delimiterCharacter = text.at(delimiterEnd);
                    if (delimiter.size() >= kMaxRawDelimiter
                        || delimiterCharacter.isSpace() || delimiterCharacter == QLatin1Char('\\')
                        || delimiterCharacter == QLatin1Char(')')) {
                        valid = false;
                        break;
                    }
                    delimiter.append(delimiterCharacter);
                    ++delimiterEnd;
                }

                if (delimiterEnd >= limit) {
                    // The cursor is inside the R" prefix, before its opening
                    // parenthesis.  Treat it as raw so '(' is not auto-paired.
                    return Context::RawString;
                }
                if (valid && text.at(delimiterEnd) == QLatin1Char('(')) {
                    state = Context::RawString;
                    rawDelimiter = delimiter;
                    index = delimiterEnd + 1;
                    continue;
                }
                // Invalid/incomplete raw prefix: let the quote on the next
                // iteration start an ordinary string so we stay conservative.
                ++index;
                continue;
            }
            if (character == QLatin1Char('"')) {
                state = Context::StringLiteral;
                ++index;
                continue;
            }
            if (character == QLatin1Char('\'')) {
                state = Context::CharLiteral;
                ++index;
                continue;
            }
            ++index;
            continue;
        }

        if (state == Context::StringLiteral) {
            if (character == QLatin1Char('\\')) {
                index += (index + 1 < limit) ? 2 : 1;
                continue;
            }
            if (character == QLatin1Char('"'))
                state = Context::Normal;
            ++index;
            continue;
        }

        if (state == Context::CharLiteral) {
            if (character == QLatin1Char('\\')) {
                index += (index + 1 < limit) ? 2 : 1;
                continue;
            }
            if (character == QLatin1Char('\''))
                state = Context::Normal;
            ++index;
            continue;
        }

        if (state == Context::LineComment) {
            if (character == QLatin1Char('\n') || character.unicode() == 0x2029)
                state = Context::Normal;
            ++index;
            continue;
        }

        if (state == Context::BlockComment) {
            if (character == QLatin1Char('*') && index + 1 < limit
                && text.at(index + 1) == QLatin1Char('/')) {
                state = Context::Normal;
                index += 2;
                continue;
            }
            ++index;
            continue;
        }

        // Raw string: look for )delimiter"
        if (character == QLatin1Char(')')) {
            const int quoteIndex = index + 1 + rawDelimiter.size();
            if (quoteIndex < limit
                && text.mid(index + 1, rawDelimiter.size()) == rawDelimiter
                && text.at(quoteIndex) == QLatin1Char('"')) {
                state = Context::Normal;
                index = quoteIndex + 1;
                continue;
            }
        }
        ++index;
    }

    return state;
}

QString SmartEditController::lineIndentAt(int position) const
{
    if (!m_document)
        return {};
    const QTextBlock block = m_document->findBlock(std::clamp(position, 0, documentLength()));
    const QString line = block.text();
    QString indent;
    for (const QChar character : line) {
        if (character != QLatin1Char(' ') && character != QLatin1Char('\t'))
            break;
        indent.append(character);
    }
    return indent;
}

int SmartEditController::lineEndPosition(int position) const
{
    if (!m_document)
        return 0;
    const QTextBlock block = m_document->findBlock(std::clamp(position, 0, documentLength()));
    return block.position() + block.text().size();
}

void SmartEditController::recordPair(int openPosition, int closePosition, QChar open, QChar close)
{
    if (!m_document)
        return;
    pruneInvalidPairs();

    QTextCursor openCursor(m_document);
    openCursor.setPosition(openPosition);
    QTextCursor closeCursor(m_document);
    closeCursor.setPosition(closePosition);
    m_pairs.append({openCursor, closeCursor, open, close});
}

void SmartEditController::pruneInvalidPairs()
{
    if (!m_document) {
        m_pairs.clear();
        return;
    }

    const int length = documentLength();
    for (int index = 0; index < m_pairs.size();) {
        const PairMark &mark = m_pairs.at(index);
        const int openPosition = mark.openCursor.position();
        const int closePosition = mark.closeCursor.position();
        const bool invalid = openPosition < 0 || closePosition <= openPosition
            || closePosition >= length || charAt(openPosition) != mark.open
            || charAt(closePosition) != mark.close;
        if (invalid)
            m_pairs.removeAt(index);
        else
            ++index;
    }
}

void SmartEditController::insertPair(QChar opening, int position)
{
    if (!m_document)
        return;
    const QChar closing = matchingClose(opening);
    if (closing.isNull())
        return;

    QTextCursor cursor(m_document);
    cursor.beginEditBlock();
    cursor.setPosition(position);
    cursor.insertText(QString(opening) + QString(closing));
    cursor.endEditBlock();

    recordPair(position, position + 1, opening, closing);
}

void SmartEditController::wrapSelection(QChar opening, int start, int end)
{
    if (!m_document)
        return;
    const QChar closing = matchingClose(opening);
    if (closing.isNull())
        return;

    QTextCursor cursor(m_document);
    cursor.beginEditBlock();
    cursor.setPosition(end);
    cursor.insertText(QString(closing));
    cursor.setPosition(start);
    cursor.insertText(QString(opening));
    cursor.endEditBlock();

    recordPair(start, end + 1, opening, closing);
}

bool SmartEditController::closeBraceFromBlankLine(int cursor, QVariantMap *result)
{
    if (!m_document || !result || cursor < 0 || cursor > documentLength())
        return false;
    if (contextAt(cursor) != Context::Normal)
        return false;

    const QTextBlock block = m_document->findBlock(cursor);
    const int lineStart = block.position();
    const int lineEnd = lineStart + block.text().size();
    if (cursor < lineStart || cursor > lineEnd)
        return false;

    // Only act when the cursor line contains indentation/whitespace only.
    for (int position = lineStart; position < lineEnd; ++position) {
        const QChar character = charAt(position);
        if (character != QLatin1Char(' ') && character != QLatin1Char('\t'))
            return false;
    }

    const QString text = m_document->toPlainText();
    int closePosition = cursor;
    while (closePosition < text.size()) {
        const QChar character = text.at(closePosition);
        if (character != QLatin1Char(' ') && character != QLatin1Char('\t')
            && character != QLatin1Char('\n') && character.unicode() != 0x2029)
            break;
        ++closePosition;
    }
    if (closePosition >= text.size() || text.at(closePosition) != QLatin1Char('}'))
        return false;

    const QTextBlock closeBlock = m_document->findBlock(closePosition);
    const int closeLineStart = closeBlock.position();
    if (closeLineStart <= lineStart)
        return false;
    if (findPairByClose(closePosition, QLatin1Char('}')) < 0)
        return false;

    // Remove the blank line between the code and the already auto-generated
    // closing brace.  The brace keeps its own indentation; typing '}' then
    // consumes that existing brace instead of creating a duplicate.
    QTextCursor textCursor(m_document);
    textCursor.beginEditBlock();
    textCursor.setPosition(lineStart);
    textCursor.setPosition(closeLineStart, QTextCursor::KeepAnchor);
    textCursor.removeSelectedText();
    textCursor.endEditBlock();

    const int newClosePosition = closePosition - (closeLineStart - lineStart);
    *result = this->result(true, newClosePosition + 1, newClosePosition + 1,
                           newClosePosition + 1);
    return true;
}

void SmartEditController::recordTabGroup(int startPosition)
{
    if (!m_document)
        return;
    pruneInvalidTabs();
    QTextCursor startCursor(m_document);
    startCursor.setPosition(startPosition);
    m_tabs.append({startCursor});
}

void SmartEditController::trackIndent(int startPosition, const QString &indent)
{
    if (!m_document || indent.isEmpty())
        return;

    int start = std::clamp(startPosition, 0, documentLength());
    int available = qMin(static_cast<int>(indent.size()), documentLength() - start);
    for (int offset = 0; offset < available; ++offset) {
        if (charAt(start + offset) != indent.at(offset)) {
            available = offset;
            break;
        }
    }
    if (available <= 0)
        return;

    recordIndentGroups(start, indent.left(available));
}

void SmartEditController::recordIndentGroups(int startPosition, const QString &indent){
    // Record every full four-space run as its own group.  Tabs and a short
    // trailing run remain ordinary characters and are deleted one at a time.
    int runStart = -1;
    for (int index = 0; index <= indent.size(); ++index) {
        const bool isSpace = index < indent.size() && indent.at(index) == QLatin1Char(' ');
        if (isSpace && runStart < 0) {
            runStart = index;
        } else if (!isSpace && runStart >= 0) {
            const int runLength = index - runStart;
            for (int offset = 0; offset + kIndentWidth <= runLength; offset += kIndentWidth)
                recordTabGroup(startPosition + runStart + offset);
            runStart = -1;
        }
    }
}

void SmartEditController::pruneInvalidTabs()
{
    if (!m_document) {
        m_tabs.clear();
        return;
    }

    const int length = documentLength();
    for (int index = 0; index < m_tabs.size();) {
        const int start = m_tabs.at(index).startCursor.position();
        bool valid = start >= 0 && start + kIndentWidth <= length;
        if (valid) {
            for (int offset = 0; offset < kIndentWidth; ++offset) {
                if (charAt(start + offset) != QLatin1Char(' ')) {
                    valid = false;
                    break;
                }
            }
        }
        if (valid)
            ++index;
        else
            m_tabs.removeAt(index);
    }
}

int SmartEditController::findTabGroupEndingAt(int cursor)
{
    pruneInvalidTabs();
    for (int index = 0; index < m_tabs.size(); ++index) {
        if (m_tabs.at(index).startCursor.position() + kIndentWidth == cursor)
            return index;
    }
    return -1;
}

int SmartEditController::findPairByClose(int closePosition, QChar close)
{
    pruneInvalidPairs();
    for (int index = 0; index < m_pairs.size(); ++index) {
        const PairMark &mark = m_pairs.at(index);
        const int openPosition = mark.openCursor.position();
        const int markedClose = mark.closeCursor.position();
        if (markedClose == closePosition && mark.close == close
            && charAt(openPosition) == mark.open && charAt(markedClose) == close)
            return index;
    }
    return -1;
}

QVariantMap SmartEditController::handleTextInput(const QString &text, int cursorPosition,
                                                 int selectionStart, int selectionEnd)
{
    if (!m_document || text.size() != 1)
        return unhandled(cursorPosition, selectionStart, selectionEnd);

    const int length = documentLength();
    const int cursor = validPosition(cursorPosition);
    int start = std::clamp(selectionStart, 0, length);
    int end = std::clamp(selectionEnd, 0, length);
    if (start > end)
        std::swap(start, end);

    const QChar character = text.at(0);

    if (start != end) {
        if (!isOpening(character))
            return unhandled(cursor, start, end);
        if ((character == QLatin1Char('"') || character == QLatin1Char('\''))
            && isRawStringPrefixAt(start))
            return unhandled(cursor, start, end);
        if (contextAt(start) != Context::Normal)
            return unhandled(cursor, start, end);
        if (character == QLatin1Char('<')
            && (!isIncludeContextAt(start) || hasUntrackedAngleCloseAhead(start)))
            return unhandled(cursor, start, end);

        wrapSelection(character, start, end);
        // Keep the wrapped text selected so the user can replace it naturally.
        return result(true, end + 1, start + 1, end + 1);
    }

    if (character == QLatin1Char('}')) {
        QVariantMap braceResult;
        if (closeBraceFromBlankLine(cursor, &braceResult))
            return braceResult;
    }

    if (start == end
        && (character == QLatin1Char('<') || character == QLatin1Char('='))) {
        QVariantMap operatorResult;
        if (consumeAngleCloseForOperator(text, cursor, &operatorResult))
            return operatorResult;
    }

    if (isClosing(character)) {
        const int pairIndex = findPairByClose(cursor, character);
        if (pairIndex >= 0) {
            // A quote preceded by an odd number of backslashes is escaped: it
            // must be inserted before the auto-inserted closing quote, not
            // skipped.
            if ((character == QLatin1Char('"') || character == QLatin1Char('\''))
                && isEscapedAt(cursor))
                return unhandled(cursor, start, end);

            return result(true, cursor + 1, cursor + 1, cursor + 1);
        }

        // Quotes are both opening and closing characters.  With no tracked
        // closing quote they may start a new string/char literal and must fall
        // through to the opening-pair logic.  Brackets never do.
        if (character != QLatin1Char('"') && character != QLatin1Char('\''))
            return unhandled(cursor, start, end);
    }

    if (!isOpening(character))
        return unhandled(cursor, start, end);

    if ((character == QLatin1Char('"') || character == QLatin1Char('\''))
        && isRawStringPrefixAt(cursor))
        return unhandled(cursor, start, end);
    if (contextAt(cursor) != Context::Normal)
        return unhandled(cursor, start, end);

    if (character == QLatin1Char('<') && !anglePairingAllowed(cursor))
        return unhandled(cursor, start, end);

    const QChar closing = matchingClose(character);
    if (!closing.isNull() && charAt(cursor) == closing) {
        // A nested template may be written immediately before the outer
        // auto-generated '>'.  That outer close is reusable, so allow the new
        // '<' to create its own inner pair before it.
        if (character != QLatin1Char('<') || findPairByClose(cursor, QLatin1Char('>')) < 0)
            return unhandled(cursor, start, end);
    }

    if (character == QLatin1Char('\'') && isDigitSeparatorAt(cursor))
        return unhandled(cursor, start, end);

    insertPair(character, cursor);
    return result(true, cursor + 1, cursor + 1, cursor + 1);
}

QVariantMap SmartEditController::handleTab(int cursorPosition, int selectionStart,
                                           int selectionEnd)
{
    if (!m_document)
        return unhandled(cursorPosition, selectionStart, selectionEnd);

    const int length = documentLength();
    const int cursor = validPosition(cursorPosition);
    int start = std::clamp(selectionStart, 0, length);
    int end = std::clamp(selectionEnd, 0, length);
    if (start > end)
        std::swap(start, end);

    int insertPosition = cursor;
    QTextCursor textCursor(m_document);
    textCursor.beginEditBlock();
    if (start != end) {
        textCursor.setPosition(start);
        textCursor.setPosition(end, QTextCursor::KeepAnchor);
        textCursor.removeSelectedText();
        insertPosition = start;
    }
    textCursor.setPosition(insertPosition);
    textCursor.insertText(QString(kIndentWidth, QLatin1Char(' ')));
    textCursor.endEditBlock();

    recordTabGroup(insertPosition);
    return result(true, insertPosition + kIndentWidth, insertPosition + kIndentWidth,
                  insertPosition + kIndentWidth);
}

QVariantMap SmartEditController::handleBackspace(int cursorPosition, int selectionStart,
                                                 int selectionEnd)
{
    if (!m_document)
        return unhandled(cursorPosition, selectionStart, selectionEnd);

    const int length = documentLength();
    const int cursor = validPosition(cursorPosition);
    int start = std::clamp(selectionStart, 0, length);
    int end = std::clamp(selectionEnd, 0, length);
    if (start > end)
        std::swap(start, end);

    if (start != end || cursor <= 0)
        return unhandled(cursor, start, end);

    const int pairIndex = findPairByClose(cursor, charAt(cursor));
    if (pairIndex >= 0) {
        const PairMark mark = m_pairs.at(pairIndex);
        const int openPosition = mark.openCursor.position();
        const int closePosition = mark.closeCursor.position();
        if (openPosition == cursor - 1 && closePosition == cursor) {
            m_pairs.removeAt(pairIndex);
            QTextCursor textCursor(m_document);
            textCursor.beginEditBlock();
            textCursor.setPosition(openPosition);
            textCursor.setPosition(closePosition + 1, QTextCursor::KeepAnchor);
            textCursor.removeSelectedText();
            textCursor.endEditBlock();

            return result(true, openPosition, openPosition, openPosition);
        }
    }

    // Delete a Tab-generated four-space group as one edit.  Spaces typed
    // individually are not tracked: they fall through to the TextArea's normal
    // one-character Backspace.
    const int tabIndex = findTabGroupEndingAt(cursor);
    if (tabIndex >= 0) {
        const int tabStart = m_tabs.at(tabIndex).startCursor.position();
        m_tabs.removeAt(tabIndex);
        QTextCursor textCursor(m_document);
        textCursor.beginEditBlock();
        textCursor.setPosition(tabStart);
        textCursor.setPosition(cursor, QTextCursor::KeepAnchor);
        textCursor.removeSelectedText();
        textCursor.endEditBlock();

        return result(true, tabStart, tabStart, tabStart);
    }

    return unhandled(cursor, start, end);
}

QVariantMap SmartEditController::handleEnter(int cursorPosition, int selectionStart,
                                             int selectionEnd)
{
    if (!m_document)
        return unhandled(cursorPosition, selectionStart, selectionEnd);

    const int length = documentLength();
    const int cursor = validPosition(cursorPosition);
    int start = std::clamp(selectionStart, 0, length);
    int end = std::clamp(selectionEnd, 0, length);
    if (start > end)
        std::swap(start, end);

    if (start != end)
        return unhandled(cursor, start, end);

    // Expand an empty auto-generated brace pair.
    const int braceIndex = findPairByClose(cursor, QLatin1Char('}'));
    if (braceIndex >= 0) {
        const PairMark mark = m_pairs.at(braceIndex);
        const int openPosition = mark.openCursor.position();
        const int closePosition = mark.closeCursor.position();
        if (mark.open == QLatin1Char('{') && openPosition + 1 == closePosition
            && cursor == openPosition + 1) {
            const QString baseIndent = lineIndentAt(openPosition);
            const QString innerIndent = baseIndent + QString(kIndentWidth, QLatin1Char(' '));

            QTextCursor textCursor(m_document);
            textCursor.beginEditBlock();
            textCursor.setPosition(cursor);
            textCursor.insertText(QStringLiteral("\n") + innerIndent + QStringLiteral("\n")
                                  + baseIndent);
            textCursor.endEditBlock();

            recordIndentGroups(cursor + 1, innerIndent);
            recordIndentGroups(cursor + 1 + innerIndent.size() + 1, baseIndent);

            const int newCursor = cursor + 1 + innerIndent.size();
            return result(true, newCursor, newCursor, newCursor);
        }
    }

    // Ordinary Enter: only at the end of a line, and only in normal code.
    if (contextAt(cursor) != Context::Normal)
        return unhandled(cursor, start, end);
    if (cursor != lineEndPosition(cursor))
        return unhandled(cursor, start, end);

    const QString indent = lineIndentAt(cursor);
    QTextCursor textCursor(m_document);
    textCursor.beginEditBlock();
    textCursor.setPosition(cursor);
    textCursor.insertText(QStringLiteral("\n") + indent);
    textCursor.endEditBlock();

    recordIndentGroups(cursor + 1, indent);
    const int newCursor = cursor + 1 + indent.size();
    return result(true, newCursor, newCursor, newCursor);
}
