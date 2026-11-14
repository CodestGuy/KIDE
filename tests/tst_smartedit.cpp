#include "editor/SmartEditController.h"

#include <QTextCursor>
#include <QTextDocument>
#include <QtTest>

namespace {

class Fixture
{
public:
    explicit Fixture(const QString &initial = {})
    {
        document.setPlainText(initial);
        document.clearUndoRedoStacks();
        controller.attachDocument(&document);
    }

    QVariantMap type(const QString &text, int cursor, int selectionStart = -1,
                     int selectionEnd = -1)
    {
        if (selectionStart < 0)
            selectionStart = cursor;
        if (selectionEnd < 0)
            selectionEnd = selectionStart;
        return controller.handleTextInput(text, cursor, selectionStart, selectionEnd);
    }

    QVariantMap backspace(int cursor, int selectionStart = -1, int selectionEnd = -1)
    {
        if (selectionStart < 0)
            selectionStart = cursor;
        if (selectionEnd < 0)
            selectionEnd = selectionStart;
        return controller.handleBackspace(cursor, selectionStart, selectionEnd);
    }

    QVariantMap enter(int cursor, int selectionStart = -1, int selectionEnd = -1)
    {
        if (selectionStart < 0)
            selectionStart = cursor;
        if (selectionEnd < 0)
            selectionEnd = selectionStart;
        return controller.handleEnter(cursor, selectionStart, selectionEnd);
    }

    void insert(int position, const QString &text)
    {
        QTextCursor cursor(&document);
        cursor.setPosition(position);
        cursor.insertText(text);
    }

    QString text() const { return document.toPlainText(); }
    int length() const { return document.characterCount() - 1; }

    QTextDocument document;
    SmartEditController controller;
};

} // namespace

class SmartEditTest : public QObject
{
    Q_OBJECT

private slots:
    void pairs_data();
    void pairs();
    void nestedPairs();
    void skipClosingSymbols();
    void angleContext();
    void angleNestedTemplates();
    void angleIncludesWrapSelection();
    void angleOperatorsDoNotLeaveClosingBracket();
    void backspaceDeletesEmptyPair();
    void backspaceDeletesEmptyQuotePairs();
    void backspaceDeletesTabIndentGroup();
    void backspaceDeletesEnterIndentGroup();
    void backspaceDeletesTemplateIndentGroup();
    void wrapsSelection_data();
    void wrapsSelection();
    void wrapsMultiLineSelection();
    void braceExpansion();
    void braceExpansionKeepsOuterIndent();
    void closingBraceOnBlankLineDoesNotDuplicate();
    void ordinaryEnterInheritsIndent();
    void contextsDoNotPair();
    void escapedQuoteIsInsertedBeforeAutoClose();
    void rawStringDoesNotPair();
    void bookkeepingSurvivesEditsBeforePair();
    void clearStateDropsBookkeeping();
    void pairInsertionIsOneUndoStep();
    void wrapIsOneUndoStep();
    void braceExpansionIsOneUndoStep();
    void sameTypeNestingCanContinueWithDefaultClose();
};

void SmartEditTest::pairs_data()
{
    QTest::addColumn<QString>("opening");
    QTest::addColumn<QString>("expected");
    QTest::newRow("double quote") << QStringLiteral("\"") << QStringLiteral("\"\"");
    QTest::newRow("single quote") << QStringLiteral("'") << QStringLiteral("''");
    QTest::newRow("paren") << QStringLiteral("(") << QStringLiteral("()");
    QTest::newRow("bracket") << QStringLiteral("[") << QStringLiteral("[]");
    QTest::newRow("brace") << QStringLiteral("{") << QStringLiteral("{}");
}

void SmartEditTest::pairs()
{
    QFETCH(QString, opening);
    QFETCH(QString, expected);

    Fixture fixture;
    const QVariantMap result = fixture.type(opening, 0);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), expected);
    QCOMPARE(result.value(QStringLiteral("cursorPosition")).toInt(), 1);
    QCOMPARE(result.value(QStringLiteral("selectionStart")).toInt(), 1);
    QCOMPARE(result.value(QStringLiteral("selectionEnd")).toInt(), 1);
}

void SmartEditTest::nestedPairs()
{
    Fixture fixture;
    auto result = fixture.type(QStringLiteral("("), 0);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    result = fixture.type(QStringLiteral("["), 1);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    result = fixture.type(QStringLiteral("{"), 2);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());

    QCOMPARE(fixture.text(), QStringLiteral("([{}])"));
    QCOMPARE(result.value(QStringLiteral("cursorPosition")).toInt(), 3);

    result = fixture.type(QStringLiteral("}"), 3);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(result.value(QStringLiteral("cursorPosition")).toInt(), 4);

    result = fixture.type(QStringLiteral("]"), 4);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(result.value(QStringLiteral("cursorPosition")).toInt(), 5);

    result = fixture.type(QStringLiteral(")"), 5);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(result.value(QStringLiteral("cursorPosition")).toInt(), 6);
    QCOMPARE(fixture.text(), QStringLiteral("([{}])"));
}

void SmartEditTest::skipClosingSymbols()
{
    Fixture fixture;
    QVERIFY(fixture.type(QStringLiteral("("), 0).value(QStringLiteral("handled")).toBool());
    QVERIFY(fixture.type(QStringLiteral(")"), 1).value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("()"));

    Fixture angle(QStringLiteral("vector"));
    QVERIFY(angle.type(QStringLiteral("<"), 6).value(QStringLiteral("handled")).toBool());
    QVERIFY(angle.type(QStringLiteral(">"), 7).value(QStringLiteral("handled")).toBool());
    QCOMPARE(angle.text(), QStringLiteral("vector<>"));
}

void SmartEditTest::angleContext()
{
    {
        Fixture fixture;
        QVERIFY(!fixture.type(QStringLiteral("<"), 0).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QString());
    }
    {
        Fixture fixture(QStringLiteral("vector"));
        QVERIFY(fixture.type(QStringLiteral("<"), 6).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("vector<>"));
    }
    {
        Fixture fixture(QStringLiteral("std::vector"));
        QVERIFY(fixture.type(QStringLiteral("<"), 11).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("std::vector<>"));
    }
    {
        Fixture fixture(QStringLiteral("map"));
        QVERIFY(fixture.type(QStringLiteral("<"), 3).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("map<>"));
    }
    {
        Fixture fixture(QStringLiteral("#include "));
        QVERIFY(fixture.type(QStringLiteral("<"), 9).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("#include <>"));
    }
    {
        Fixture fixture(QStringLiteral("    # include "));
        QVERIFY(fixture.type(QStringLiteral("<"), 14).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("    # include <>"));
    }
    {
        Fixture fixture(QStringLiteral("#include_next "));
        QVERIFY(fixture.type(QStringLiteral("<"), 14).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("#include_next <>"));
    }
    {
        Fixture fixture(QStringLiteral("template "));
        QVERIFY(fixture.type(QStringLiteral("<"), 9).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("template <>"));
    }
    {
        Fixture fixture(QStringLiteral("static_cast"));
        QVERIFY(fixture.type(QStringLiteral("<"), 11).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("static_cast<>"));
    }
    {
        Fixture fixture(QStringLiteral("template<typename T>\nstruct Box {};\nBox"));
        QVERIFY(fixture.type(QStringLiteral("<"), fixture.length())
                    .value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(),
                 QStringLiteral("template<typename T>\nstruct Box {};\nBox<>"));
    }
    {
        Fixture fixture(QStringLiteral("foo"));
        QVERIFY(!fixture.type(QStringLiteral("<"), 3).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("foo"));
    }
    {
        Fixture fixture(QStringLiteral("mytemplate"));
        QVERIFY(!fixture.type(QStringLiteral("<"), 10).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("mytemplate"));
    }
    {
        Fixture fixture(QStringLiteral("vector "));
        QVERIFY(fixture.type(QStringLiteral("<"), 7).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("vector <>"));
    }
    {
        Fixture fixture(QStringLiteral("a"));
        QVERIFY(!fixture.type(QStringLiteral("<"), 1).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("a"));
    }
    {
        Fixture fixture(QStringLiteral("a "));
        QVERIFY(!fixture.type(QStringLiteral("<"), 2).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("a "));
    }
    {
        Fixture fixture(QStringLiteral("cout "));
        QVERIFY(!fixture.type(QStringLiteral("<"), 5).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("cout "));
    }
    {
        Fixture fixture(QStringLiteral("vector<int, (1 "));
        QVERIFY(!fixture.type(QStringLiteral("<"), fixture.length())
                    .value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("vector<int, (1 "));
    }
    for (const QString &cast : {QStringLiteral("static_cast"), QStringLiteral("dynamic_cast"),
                                QStringLiteral("reinterpret_cast"),
                                QStringLiteral("const_cast")}) {
        Fixture fixture(cast);
        QVERIFY(fixture.type(QStringLiteral("<"), cast.size())
                    .value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), cast + QStringLiteral("<>"));
    }
    {
        Fixture fixture(QStringLiteral("operator"));
        QVERIFY(!fixture.type(QStringLiteral("<"), 8).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("operator"));
    }
    {
        Fixture fixture(QStringLiteral("// "));
        QVERIFY(!fixture.type(QStringLiteral("<"), 3).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("// "));
    }
    {
        Fixture fixture(QStringLiteral("\""));
        QVERIFY(!fixture.type(QStringLiteral("<"), 1).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("\""));
    }
    {
        Fixture fixture(QStringLiteral("#include vector>"));
        QVERIFY(!fixture.type(QStringLiteral("<"), 9).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("#include vector>"));
    }
    {
        Fixture fixture(QStringLiteral("vector<int>"));
        QVERIFY(!fixture.type(QStringLiteral("<"), 6).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("vector<int>"));
    }
}

void SmartEditTest::angleNestedTemplates()
{
    Fixture fixture(QStringLiteral("vector"));
    QVERIFY(fixture.type(QStringLiteral("<"), 6).value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("vector<>"));

    fixture.insert(7, QStringLiteral("vector"));
    QCOMPARE(fixture.text(), QStringLiteral("vector<vector>"));
    QVERIFY(fixture.type(QStringLiteral("<"), 13).value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("vector<vector<>>"));

    fixture.insert(14, QStringLiteral("int"));
    QCOMPARE(fixture.text(), QStringLiteral("vector<vector<int>>"));
    QVERIFY(fixture.type(QStringLiteral(">"), 17).value(QStringLiteral("handled")).toBool());
    QVERIFY(fixture.type(QStringLiteral(">"), 18).value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("vector<vector<int>>"));
}

void SmartEditTest::angleIncludesWrapSelection()
{
    Fixture fixture(QStringLiteral("#include vector"));
    const QVariantMap result = fixture.type(QStringLiteral("<"), 15, 9, 15);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("#include <vector>"));
    QCOMPARE(result.value(QStringLiteral("selectionStart")).toInt(), 10);
    QCOMPARE(result.value(QStringLiteral("selectionEnd")).toInt(), 16);

    fixture.document.undo();
    QCOMPARE(fixture.text(), QStringLiteral("#include vector"));
    fixture.document.redo();
    QCOMPARE(fixture.text(), QStringLiteral("#include <vector>"));
}

void SmartEditTest::angleOperatorsDoNotLeaveClosingBracket()
{
    {
        Fixture fixture(QStringLiteral("vector"));
        QVERIFY(fixture.type(QStringLiteral("<"), 6).value(QStringLiteral("handled")).toBool());
        QVERIFY(fixture.type(QStringLiteral("<"), 7).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("vector<<"));
        fixture.document.undo();
        QCOMPARE(fixture.text(), QStringLiteral("vector<>"));
    }
    {
        Fixture fixture(QStringLiteral("vector"));
        QVERIFY(fixture.type(QStringLiteral("<"), 6).value(QStringLiteral("handled")).toBool());
        QVERIFY(fixture.type(QStringLiteral("="), 7).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("vector<="));
    }
    {
        Fixture fixture(QStringLiteral("x"));
        QVERIFY(!fixture.type(QStringLiteral("<"), 1).value(QStringLiteral("handled")).toBool());
        QVERIFY(!fixture.type(QStringLiteral("<"), 1).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("x"));
    }
}

void SmartEditTest::backspaceDeletesEmptyPair()
{
    Fixture fixture;
    QVERIFY(fixture.type(QStringLiteral("("), 0).value(QStringLiteral("handled")).toBool());
    const QVariantMap deleted = fixture.backspace(1);
    QVERIFY(deleted.value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QString());
    QCOMPARE(deleted.value(QStringLiteral("cursorPosition")).toInt(), 0);

    fixture.document.undo();
    QCOMPARE(fixture.text(), QStringLiteral("()"));
    fixture.document.redo();
    QCOMPARE(fixture.text(), QString());

    Fixture angle(QStringLiteral("vector"));
    QVERIFY(angle.type(QStringLiteral("<"), 6).value(QStringLiteral("handled")).toBool());
    QVERIFY(angle.backspace(7).value(QStringLiteral("handled")).toBool());
    QCOMPARE(angle.text(), QStringLiteral("vector"));
    angle.document.undo();
    QCOMPARE(angle.text(), QStringLiteral("vector<>"));
}

void SmartEditTest::backspaceDeletesEmptyQuotePairs()
{
    for (const QString &quote : {QStringLiteral("\""), QStringLiteral("'")}) {
        Fixture fixture;
        QVERIFY(fixture.type(quote, 0).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), quote + quote);

        const QVariantMap deleted = fixture.backspace(1);
        QVERIFY(deleted.value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QString());

        fixture.document.undo();
        QCOMPARE(fixture.text(), quote + quote);
    }
}

void SmartEditTest::backspaceDeletesTabIndentGroup()
{
    {
        Fixture fixture;
        QVERIFY(fixture.controller.handleTab(0, 0, 0)
                    .value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("    "));

        const QVariantMap result = fixture.backspace(4);
        QVERIFY(result.value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QString());
        QCOMPARE(result.value(QStringLiteral("cursorPosition")).toInt(), 0);

        fixture.document.undo();
        QCOMPARE(fixture.text(), QStringLiteral("    "));
        fixture.document.redo();
        QCOMPARE(fixture.text(), QString());
    }
    {
        Fixture fixture;
        QVERIFY(fixture.controller.handleTab(0, 0, 0)
                    .value(QStringLiteral("handled")).toBool());
        QVERIFY(fixture.controller.handleTab(4, 4, 4)
                    .value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("        "));

        QVERIFY(fixture.backspace(8).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("    "));
        QVERIFY(fixture.backspace(4).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QString());
    }
    {
        Fixture fixture;
        QVERIFY(fixture.controller.handleTab(0, 0, 0)
                    .value(QStringLiteral("handled")).toBool());
        fixture.insert(4, QStringLiteral("   "));
        QCOMPARE(fixture.text(), QStringLiteral("       "));

        // Manually typed spaces are not part of a Tab group: the controller
        // must leave them to the normal one-character Backspace.
        for (int index = 0; index < 3; ++index) {
            const int end = fixture.length();
            QVERIFY(!fixture.backspace(end).value(QStringLiteral("handled")).toBool());
            QTextCursor cursor(&fixture.document);
            cursor.setPosition(end - 1);
            cursor.setPosition(end, QTextCursor::KeepAnchor);
            cursor.removeSelectedText();
        }
        QCOMPARE(fixture.text(), QStringLiteral("    "));
        QVERIFY(fixture.backspace(4).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QString());
    }
    {
        Fixture fixture(QStringLiteral("    "));
        QVERIFY(!fixture.backspace(4).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("    "));
    }
    {
        Fixture fixture(QStringLiteral("  "));
        QVERIFY(!fixture.backspace(2).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("  "));
    }
    {
        Fixture fixture(QStringLiteral("\t"));
        QVERIFY(!fixture.backspace(1).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("\t"));
    }
    {
        Fixture fixture(QStringLiteral("int    "));
        QVERIFY(!fixture.backspace(7).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("int    "));
    }
}

void SmartEditTest::backspaceDeletesEnterIndentGroup()
{
    {
        Fixture fixture(QStringLiteral("    int a = 1;"));
        const int cursor = fixture.length();
        const QVariantMap entered = fixture.enter(cursor);
        QVERIFY(entered.value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("    int a = 1;\n    "));

        const int newCursor = entered.value(QStringLiteral("cursorPosition")).toInt();
        const QVariantMap deleted = fixture.backspace(newCursor);
        QVERIFY(deleted.value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("    int a = 1;\n"));
        QCOMPARE(deleted.value(QStringLiteral("cursorPosition")).toInt(), cursor + 1);

        fixture.document.undo();
        QCOMPARE(fixture.text(), QStringLiteral("    int a = 1;\n    "));
    }
    {
        Fixture fixture(QStringLiteral("int main() "));
        QVERIFY(fixture.type(QStringLiteral("{"), 11).value(QStringLiteral("handled")).toBool());
        const QVariantMap entered = fixture.enter(12);
        QVERIFY(entered.value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("int main() {\n    \n}"));

        const int newCursor = entered.value(QStringLiteral("cursorPosition")).toInt();
        QVERIFY(fixture.backspace(newCursor).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("int main() {\n\n}"));
    }
    {
        Fixture fixture(QStringLiteral("    if (x) "));
        QVERIFY(fixture.type(QStringLiteral("{"), 11).value(QStringLiteral("handled")).toBool());
        const QVariantMap entered = fixture.enter(12);
        QVERIFY(entered.value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("    if (x) {\n        \n    }"));

        const int newCursor = entered.value(QStringLiteral("cursorPosition")).toInt();
        QVERIFY(fixture.backspace(newCursor).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("    if (x) {\n    \n    }"));
        QVERIFY(fixture.backspace(newCursor - 4).value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("    if (x) {\n\n    }"));
    }
}

void SmartEditTest::backspaceDeletesTemplateIndentGroup()
{
    const QString source = QStringLiteral("int main() {\n    \n    return 0;\n}\n");
    Fixture fixture(source);
    const int bodyStart = source.indexOf(QLatin1Char('\n')) + 1;
    fixture.controller.trackIndent(bodyStart, QStringLiteral("    "));

    const QVariantMap deleted = fixture.backspace(bodyStart + 4);
    QVERIFY(deleted.value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(),
             QStringLiteral("int main() {\n\n    return 0;\n}\n"));
    QCOMPARE(deleted.value(QStringLiteral("cursorPosition")).toInt(), bodyStart);

    fixture.document.undo();
    QCOMPARE(fixture.text(), source);
    fixture.document.redo();
    QCOMPARE(fixture.text(),
             QStringLiteral("int main() {\n\n    return 0;\n}\n"));
}

void SmartEditTest::wrapsSelection_data()
{
    QTest::addColumn<QString>("opening");
    QTest::addColumn<QString>("expected");
    QTest::newRow("paren") << QStringLiteral("(") << QStringLiteral("(abc)");
    QTest::newRow("quote") << QStringLiteral("\"") << QStringLiteral("\"abc\"");
    QTest::newRow("brace") << QStringLiteral("{") << QStringLiteral("{abc}");
}

void SmartEditTest::wrapsSelection()
{
    QFETCH(QString, opening);
    QFETCH(QString, expected);

    Fixture fixture(QStringLiteral("abc"));
    const QVariantMap result = fixture.type(opening, 3, 0, 3);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), expected);
    QCOMPARE(result.value(QStringLiteral("selectionStart")).toInt(), 1);
    QCOMPARE(result.value(QStringLiteral("selectionEnd")).toInt(), 4);

    fixture.document.undo();
    QCOMPARE(fixture.text(), QStringLiteral("abc"));
    fixture.document.redo();
    QCOMPARE(fixture.text(), expected);
}

void SmartEditTest::wrapsMultiLineSelection()
{
    Fixture fixture(QStringLiteral("a\nb"));
    const QVariantMap result = fixture.type(QStringLiteral("("), 3, 0, 3);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("(a\nb)"));
    QCOMPARE(result.value(QStringLiteral("selectionStart")).toInt(), 1);
    QCOMPARE(result.value(QStringLiteral("selectionEnd")).toInt(), 4);
}

void SmartEditTest::braceExpansion()
{
    Fixture fixture(QStringLiteral("int main() "));
    auto result = fixture.type(QStringLiteral("{"), 11);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("int main() {}"));

    result = fixture.enter(12);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("int main() {\n    \n}"));
    QCOMPARE(result.value(QStringLiteral("cursorPosition")).toInt(), 17);
}

void SmartEditTest::braceExpansionKeepsOuterIndent()
{
    Fixture fixture(QStringLiteral("    if (x) "));
    auto result = fixture.type(QStringLiteral("{"), 11);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    result = fixture.enter(12);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("    if (x) {\n        \n    }"));
    QCOMPARE(result.value(QStringLiteral("cursorPosition")).toInt(), 21);
}

void SmartEditTest::closingBraceOnBlankLineDoesNotDuplicate()
{
    Fixture fixture(QStringLiteral("int main() "));
    QVERIFY(fixture.type(QStringLiteral("{"), 11).value(QStringLiteral("handled")).toBool());
    QVariantMap result = fixture.enter(12);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(result.value(QStringLiteral("cursorPosition")).toInt(), 17);

    const QString body = QStringLiteral("cout << 1;");
    fixture.insert(17, body);
    const int bodyEnd = 17 + body.size();
    result = fixture.enter(bodyEnd);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("int main() {\n    cout << 1;\n    \n}"));

    const int blankLineCursor = result.value(QStringLiteral("cursorPosition")).toInt();
    result = fixture.type(QStringLiteral("}"), blankLineCursor);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("int main() {\n    cout << 1;\n}"));
    QCOMPARE(fixture.text().count(QLatin1Char('}')), 1);
    QCOMPARE(result.value(QStringLiteral("cursorPosition")).toInt(),
             fixture.text().size());
}

void SmartEditTest::ordinaryEnterInheritsIndent()
{
    Fixture fixture(QStringLiteral("    int a = 1;"));
    const int cursor = fixture.length();
    const QVariantMap result = fixture.enter(cursor);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("    int a = 1;\n    "));
    QCOMPARE(result.value(QStringLiteral("cursorPosition")).toInt(), cursor + 5);
}

void SmartEditTest::contextsDoNotPair()
{
    {
        Fixture fixture(QStringLiteral("// comment "));
        const QVariantMap result = fixture.type(QStringLiteral("("), fixture.length());
        QVERIFY(!result.value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("// comment "));
    }
    {
        Fixture fixture(QStringLiteral("/* comment "));
        const QVariantMap result = fixture.type(QStringLiteral("("), fixture.length());
        QVERIFY(!result.value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("/* comment "));
    }
    {
        Fixture fixture(QStringLiteral("cout << \"hello "));
        const QVariantMap result = fixture.type(QStringLiteral("("), fixture.length());
        QVERIFY(!result.value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("cout << \"hello "));
    }
    {
        Fixture fixture(QStringLiteral("// 中文注释\n"));
        const QVariantMap result = fixture.type(QStringLiteral("{"), fixture.length());
        QVERIFY(result.value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("// 中文注释\n{}"));
    }
}

void SmartEditTest::escapedQuoteIsInsertedBeforeAutoClose()
{
    Fixture fixture;
    auto result = fixture.type(QStringLiteral("\""), 0);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("\"\""));

    fixture.insert(1, QStringLiteral("\\"));
    QCOMPARE(fixture.text(), QStringLiteral("\"\\\""));

    result = fixture.type(QStringLiteral("\""), 2);
    QVERIFY(!result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("\"\\\""));

    // Simulate the QML default insertion of the escaped quote.
    fixture.insert(2, QStringLiteral("\""));
    QCOMPARE(fixture.text(), QStringLiteral("\"\\\"\""));

    result = fixture.type(QStringLiteral("\""), 3);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(result.value(QStringLiteral("cursorPosition")).toInt(), 4);
    QCOMPARE(fixture.text(), QStringLiteral("\"\\\"\""));
}

void SmartEditTest::rawStringDoesNotPair()
{
    {
        Fixture fixture(QStringLiteral("auto s = R\"(a(b)c)\";"));
        const int position = fixture.text().indexOf(QStringLiteral("b"));
        const QVariantMap result = fixture.type(QStringLiteral("("), position);
        QVERIFY(!result.value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("auto s = R\"(a(b)c)\";"));
    }
    {
        Fixture fixture(QStringLiteral("auto s = R"));
        const QVariantMap result = fixture.type(QStringLiteral("\""), fixture.length());
        QVERIFY(!result.value(QStringLiteral("handled")).toBool());
        QCOMPARE(fixture.text(), QStringLiteral("auto s = R"));
    }
}

void SmartEditTest::bookkeepingSurvivesEditsBeforePair()
{
    Fixture fixture;
    QVERIFY(fixture.type(QStringLiteral("("), 0).value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("()"));

    fixture.insert(0, QStringLiteral("abc"));
    QCOMPARE(fixture.text(), QStringLiteral("abc()"));

    const QVariantMap result = fixture.type(QStringLiteral(")"), 4);
    QVERIFY(result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(result.value(QStringLiteral("cursorPosition")).toInt(), 5);
    QCOMPARE(fixture.text(), QStringLiteral("abc()"));
}

void SmartEditTest::clearStateDropsBookkeeping()
{
    Fixture fixture;
    QVERIFY(fixture.type(QStringLiteral("("), 0).value(QStringLiteral("handled")).toBool());
    fixture.controller.clearState();
    const QVariantMap result = fixture.type(QStringLiteral(")"), 1);
    QVERIFY(!result.value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("()"));
}

void SmartEditTest::pairInsertionIsOneUndoStep()
{
    Fixture fixture;
    QVERIFY(fixture.type(QStringLiteral("("), 0).value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("()"));
    QVERIFY(fixture.document.isUndoAvailable());

    fixture.document.undo();
    QCOMPARE(fixture.text(), QString());
    fixture.document.redo();
    QCOMPARE(fixture.text(), QStringLiteral("()"));
}

void SmartEditTest::wrapIsOneUndoStep()
{
    Fixture fixture(QStringLiteral("abc"));
    QVERIFY(fixture.type(QStringLiteral("("), 3, 0, 3).value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("(abc)"));
    fixture.document.undo();
    QCOMPARE(fixture.text(), QStringLiteral("abc"));
    fixture.document.redo();
    QCOMPARE(fixture.text(), QStringLiteral("(abc)"));
}

void SmartEditTest::braceExpansionIsOneUndoStep()
{
    Fixture fixture(QStringLiteral("int main() "));
    QVERIFY(fixture.type(QStringLiteral("{"), 11).value(QStringLiteral("handled")).toBool());
    QVERIFY(fixture.enter(12).value(QStringLiteral("handled")).toBool());
    QCOMPARE(fixture.text(), QStringLiteral("int main() {\n    \n}"));

    fixture.document.undo();
    QCOMPARE(fixture.text(), QStringLiteral("int main() {}"));
    fixture.document.redo();
    QCOMPARE(fixture.text(), QStringLiteral("int main() {\n    \n}"));
}

void SmartEditTest::sameTypeNestingCanContinueWithDefaultClose()
{
    Fixture fixture;
    QVERIFY(fixture.type(QStringLiteral("("), 0).value(QStringLiteral("handled")).toBool());
    // Before an existing ')' we deliberately insert only the new '('; the
    // user can type the inner ')' normally and then skip the tracked outer ')'.
    const QVariantMap inner = fixture.type(QStringLiteral("("), 1);
    QVERIFY(!inner.value(QStringLiteral("handled")).toBool());

    fixture.insert(1, QStringLiteral("("));
    QCOMPARE(fixture.text(), QStringLiteral("(()"));

    fixture.insert(2, QStringLiteral(")"));
    QCOMPARE(fixture.text(), QStringLiteral("(())"));

    const QVariantMap outer = fixture.type(QStringLiteral(")"), 3);
    QVERIFY(outer.value(QStringLiteral("handled")).toBool());
    QCOMPARE(outer.value(QStringLiteral("cursorPosition")).toInt(), 4);
    QCOMPARE(fixture.text(), QStringLiteral("(())"));
}

QTEST_GUILESS_MAIN(SmartEditTest)
#include "tst_smartedit.moc"
