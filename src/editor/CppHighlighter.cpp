#include "editor/CppHighlighter.h"

#include "utility/Palette.h"

#include <QTextDocument>

#include <utility>

namespace {

QTextCharFormat makeFormat(const char *colour, bool bold = false)
{
    QTextCharFormat format;
    format.setForeground(Palette::fromHex(colour));
    if (bold)
        format.setFontWeight(QFont::DemiBold);
    return format;
}

const char *const kKeywords =
    R"(\b(?:alignas|alignof|and|and_eq|asm|auto|bitand|bitor|break|case|catch|char|char8_t|char16_t|char32_t|class|compl|concept|const|consteval|constexpr|constinit|const_cast|continue|co_await|co_return|co_yield|decltype|default|delete|do|dynamic_cast|else|enum|explicit|export|extern|false|float|for|friend|goto|if|inline|int|long|mutable|namespace|new|noexcept|not|not_eq|nullptr|operator|or|or_eq|private|protected|public|register|reinterpret_cast|requires|return|short|signed|sizeof|static|static_assert|static_cast|struct|switch|template|this|thread_local|throw|true|try|typedef|typeid|typename|union|unsigned|using|virtual|void|volatile|wchar_t|while|xor|xor_eq)\b)";

const char *const kTypes =
    R"(\b(?:std|string|vector|map|set|unordered_map|unordered_set|queue|priority_queue|stack|deque|pair|tuple|array|list|cin|cout|cerr|endl|size_t|int8_t|int16_t|int32_t|int64_t|uint8_t|uint16_t|uint32_t|uint64_t)\b)";

const char *const kNumber =
    R"(\b(?:0[xX][0-9A-Fa-f]+|0[bB][01]+|(?:\d+\.\d*|\.\d+|\d+)(?:[eE][+-]?\d+)?)[uUlLfF]*\b)";

} // namespace

CppHighlighter::CppHighlighter(QTextDocument *document)
    : QSyntaxHighlighter(document)
{
    m_commentFormat = makeFormat(Palette::kSyntaxComment);
    m_commentFormat.setFontItalic(true);
    m_stringFormat = makeFormat(Palette::kSyntaxString);

    Rule keywordRule{QRegularExpression(QString::fromLatin1(kKeywords)),
                     makeFormat(Palette::kSyntaxKeyword)};
    m_rules.append(keywordRule);

    Rule typeRule{QRegularExpression(QString::fromLatin1(kTypes)),
                  makeFormat(Palette::kSyntaxType)};
    m_rules.append(typeRule);

    Rule numberRule{QRegularExpression(QString::fromLatin1(kNumber)),
                    makeFormat(Palette::kSyntaxNumber)};
    m_rules.append(numberRule);

    m_preprocessorPattern = QRegularExpression(QStringLiteral("^\\s*#\\s*\\w+"));
    m_preprocessorFormat = makeFormat(Palette::kSyntaxPreprocessor);
}

bool CppHighlighter::isProtected(int position, int length) const
{
    const int end = position + length;
    for (const auto &range : m_protectedRanges) {
        if (position < range.first + range.second && end > range.first)
            return true;
    }
    return false;
}

void CppHighlighter::highlightBlock(const QString &text)
{
    m_protectedRanges.clear();

    const int length = text.size();
    int index = 0;

    // A block comment can continue from the previous line.  State 1 means
    // "inside a block comment".
    if (previousBlockState() == 1) {
        const int end = text.indexOf(QStringLiteral("*/"));
        if (end < 0) {
            setFormat(0, length, m_commentFormat);
            setCurrentBlockState(1);
            return;
        }
        const int terminate = end + 2;
        setFormat(0, terminate, m_commentFormat);
        m_protectedRanges.append({0, terminate});
        index = terminate;
    }
    setCurrentBlockState(0);

    while (index < length) {
        const QChar current = text.at(index);
        const QChar next = index + 1 < length ? text.at(index + 1) : QChar();

        if (current == QLatin1Char('"') || current == QLatin1Char('\'')) {
            const QChar quote = current;
            int cursor = index + 1;
            while (cursor < length) {
                if (text.at(cursor) == QLatin1Char('\\')) {
                    cursor += 2;
                    continue;
                }
                if (text.at(cursor) == quote) {
                    ++cursor;
                    break;
                }
                ++cursor;
            }
            if (cursor > length)
                cursor = length;
            const int span = cursor - index;
            setFormat(index, span, m_stringFormat);
            m_protectedRanges.append({index, span});
            index = cursor;
            continue;
        }

        if (current == QLatin1Char('/') && next == QLatin1Char('/')) {
            setFormat(index, length - index, m_commentFormat);
            m_protectedRanges.append({index, length - index});
            break;
        }

        if (current == QLatin1Char('/') && next == QLatin1Char('*')) {
            const int end = text.indexOf(QStringLiteral("*/"), index + 2);
            if (end < 0) {
                setFormat(index, length - index, m_commentFormat);
                m_protectedRanges.append({index, length - index});
                setCurrentBlockState(1);
                break;
            }
            const int terminate = end + 2;
            const int span = terminate - index;
            setFormat(index, span, m_commentFormat);
            m_protectedRanges.append({index, span});
            index = terminate;
            continue;
        }

        ++index;
    }

    for (const Rule &rule : std::as_const(m_rules)) {
        auto iterator = rule.pattern.globalMatch(text);
        while (iterator.hasNext()) {
            const auto match = iterator.next();
            if (isProtected(match.capturedStart(), match.capturedLength()))
                continue;
            setFormat(match.capturedStart(), match.capturedLength(), rule.format);
        }
    }

    const auto preprocessor = m_preprocessorPattern.match(text);
    if (preprocessor.hasMatch() && !isProtected(preprocessor.capturedStart(), preprocessor.capturedLength()))
        setFormat(preprocessor.capturedStart(), preprocessor.capturedLength(), m_preprocessorFormat);
}
