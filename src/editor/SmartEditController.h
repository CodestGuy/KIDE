#pragma once

#include <QObject>
#include <QPointer>
#include <QQuickTextDocument>
#include <QSet>
#include <QTextCursor>
#include <QTextDocument>
#include <QVariantMap>
#include <QVector>

// Editor-level smart typing for the single QML TextArea.
//
// The controller edits the TextArea's QTextDocument with QTextCursor inside an
// edit block, so a pair insertion / wrapping / block expansion is one undo
// command.  It never replaces the whole document and never touches the file
// model.  QML remains responsible for forwarding keys and applying the returned
// cursor/selection positions.
class SmartEditController : public QObject
{
    Q_OBJECT

public:
    explicit SmartEditController(QObject *parent = nullptr);

    // QML entry point: pass TextArea.textDocument.
    Q_INVOKABLE void attach(QQuickTextDocument *document);
    Q_INVOKABLE void detach();
    Q_INVOKABLE void clearState();

    Q_INVOKABLE QVariantMap handleTextInput(const QString &text,
                                            int cursorPosition,
                                            int selectionStart,
                                            int selectionEnd);
    Q_INVOKABLE QVariantMap handleTab(int cursorPosition,
                                      int selectionStart,
                                      int selectionEnd);
    Q_INVOKABLE QVariantMap handleBackspace(int cursorPosition,
                                            int selectionStart,
                                            int selectionEnd);
    Q_INVOKABLE QVariantMap handleEnter(int cursorPosition,
                                        int selectionStart,
                                        int selectionEnd);

    // Register a pre-existing indentation run (for example the four spaces in
    // the new-file template) with the same four-space Backspace groups used by
    // Tab and Enter.  This keeps the template's indentation deletable as one
    // unit without changing ordinary typed spaces.
    Q_INVOKABLE void trackIndent(int startPosition, const QString &indent);

    // Direct QTextDocument attachment is used by the unit tests and keeps the
    // editing logic independent of Qt Quick.
    void attachDocument(QTextDocument *document);
    QTextDocument *document() const { return m_document.data(); }

private:
    enum class Context {
        Normal,
        StringLiteral,
        CharLiteral,
        LineComment,
        BlockComment,
        RawString,
    };

    // QTextCursor stays registered with the document, so both ends follow
    // typing, deletion, paste and undo/redo automatically.  Character checks
    // in pruneInvalidPairs() reject cursors whose symbol was deleted or
    // replaced.
    struct PairMark
    {
        QTextCursor openCursor;
        QTextCursor closeCursor;
        QChar open;
        QChar close;
    };

    struct TabMark
    {
        QTextCursor startCursor;
    };

    QVariantMap result(bool handled, int cursorPosition, int selectionStart,
                       int selectionEnd) const;
    QVariantMap unhandled(int cursorPosition, int selectionStart, int selectionEnd) const;

    int documentLength() const;
    int validPosition(int position) const;
    QChar charAt(int position) const;
    bool isEscapedAt(int position) const;
    bool isRawStringPrefixAt(int position) const;
    bool isDigitSeparatorAt(int position) const;
    bool anglePairingAllowed(int cursor);
    bool consumeAngleCloseForOperator(const QString &text, int cursor, QVariantMap *result);
    bool isIncludeContextAt(int cursor) const;
    bool hasUntrackedAngleCloseAhead(int cursor);
    QString previousIdentifierToken(int cursor) const;
    QSet<QString> customTemplateNames() const;

    Context contextAt(int position) const;
    QString lineIndentAt(int position) const;
    int lineEndPosition(int position) const;

    static bool isOpening(QChar character);
    static bool isClosing(QChar character);
    static QChar matchingClose(QChar opening);

    void insertPair(QChar opening, int position);
    void wrapSelection(QChar opening, int start, int end);
    bool closeBraceFromBlankLine(int cursor, QVariantMap *result);
    int findPairByClose(int closePosition, QChar close);
    void recordPair(int openPosition, int closePosition, QChar open, QChar close);
    void pruneInvalidPairs();
    void recordTabGroup(int startPosition);
    void recordIndentGroups(int startPosition, const QString &indent);
    void pruneInvalidTabs();
    int findTabGroupEndingAt(int cursor);

    QPointer<QTextDocument> m_document;
    QVector<PairMark> m_pairs;
    QVector<TabMark> m_tabs;
    mutable QString m_customTemplateCacheSource;
    mutable QSet<QString> m_customTemplateCache;
};
