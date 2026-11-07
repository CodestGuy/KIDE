#pragma once

#include <QRegularExpression>
#include <QSyntaxHighlighter>
#include <QTextCharFormat>
#include <QVector>

// Basic C++ colouring applied directly to the QTextDocument owned by the QML
// TextArea.  It never rewrites the document text, so it cannot disturb the
// cursor, selection or undo stack.
class CppHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT

public:
    explicit CppHighlighter(QTextDocument *document);

protected:
    void highlightBlock(const QString &text) override;

private:
    struct Rule
    {
        QRegularExpression pattern;
        QTextCharFormat format;
    };

    bool isProtected(int position, int length) const;

    QVector<Rule> m_rules;
    QVector<QPair<int, int>> m_protectedRanges;
    QTextCharFormat m_commentFormat;
    QTextCharFormat m_stringFormat;
    QRegularExpression m_preprocessorPattern;
    QTextCharFormat m_preprocessorFormat;
};
