#include "compiler/CompileDiagnostics.h"

#include <QtTest>

using CompileDiagnostics::FirstError;
using CompileDiagnostics::firstError;

class CompileDiagnosticsTest : public QObject
{
    Q_OBJECT

private slots:
    void parsesGccErrorWithColumn();
    void parsesFatalErrorMissingHeader();
    void skipsWarningsAndNotes();
    void remapsMissingSemicolonBeforeNextStatement();
    void remapsMissingSemicolonBeforeBrace();
    void remapsMissingSemicolonOnSameLine();
    void remapsMissingInitializerSemicolon();
    void ignoresCommentsWhenRemappingSemicolon();
    void returnsFirstOfMultipleErrors();
    void windowsDrivePathWithColon();
    void ignoresErrorsFromIncludedHeaders_data();
    void ignoresErrorsFromIncludedHeaders();
    void noErrorWhenOnlyLinkerFailure();
    void invalidWhenEmpty();
};

void CompileDiagnosticsTest::parsesGccErrorWithColumn()
{
    const QString out =
        QStringLiteral("main.cpp: In function 'int main()':\n"
                       "main.cpp:16:17: error: 'b' was not declared in this scope\n"
                       "   16 |         sum += b[i];\n");
    const FirstError e = firstError(out);
    QVERIFY(e.valid);
    QCOMPARE(e.line, 16);
    QCOMPARE(e.column, 17);
    QCOMPARE(e.message, QStringLiteral("'b' was not declared in this scope"));
}

void CompileDiagnosticsTest::parsesFatalErrorMissingHeader()
{
    const QString out =
        QStringLiteral("main.cpp:2:10: fatal error: nope.h: No such file or directory\n");
    const FirstError e = firstError(out);
    QVERIFY(e.valid);
    QCOMPARE(e.line, 2);
    QCOMPARE(e.column, 10);
    QVERIFY(e.message.contains(QStringLiteral("No such file")));
}

void CompileDiagnosticsTest::skipsWarningsAndNotes()
{
    const QString out =
        QStringLiteral("main.cpp:3:5: warning: unused variable 'x' [-Wunused-variable]\n"
                       "main.cpp:7:9: note: candidate here\n"
                       "main.cpp:9:1: error: expected ';' before '}' token\n");
    const FirstError e = firstError(out);
    QVERIFY(e.valid);
    QCOMPARE(e.line, 9);
    QCOMPARE(e.column, 1);
}

void CompileDiagnosticsTest::remapsMissingSemicolonBeforeNextStatement()
{
    const QString source =
        QStringLiteral("int main() {\n"
                       "    int x = 1\n"
                       "    int y = 2;\n"
                       "    return 0;\n"
                       "}\n");
    const QString out =
        QStringLiteral("main.cpp:3:5: error: expected ',' or ';' before 'int'\n");
    const FirstError e = firstError(out, QStringLiteral("main.cpp"), source);
    QVERIFY(e.valid);
    QCOMPARE(e.line, 2);
    QCOMPARE(e.column, 14);
}

void CompileDiagnosticsTest::remapsMissingSemicolonBeforeBrace()
{
    const QString source =
        QStringLiteral("int main() {\n"
                       "    int x = 1\n"
                       "}\n");
    const QString out =
        QStringLiteral("main.cpp:3:1: error: expected ';' before '}' token\n");
    const FirstError e = firstError(out, QStringLiteral("main.cpp"), source);
    QVERIFY(e.valid);
    QCOMPARE(e.line, 2);
    QCOMPARE(e.column, 14);
}

void CompileDiagnosticsTest::remapsMissingSemicolonOnSameLine()
{
    const QString source =
        QStringLiteral("int main() { int x = 1 int y = 2; return 0; }\n");
    const QString out =
        QStringLiteral("main.cpp:1:24: error: expected ';' before 'int'\n");
    const FirstError e = firstError(out, QStringLiteral("main.cpp"), source);
    QVERIFY(e.valid);
    QCOMPARE(e.line, 1);
    QCOMPARE(e.column, 23);
}

void CompileDiagnosticsTest::remapsMissingInitializerSemicolon()
{
    const QString source =
        QStringLiteral("int main() {\n"
                       "    int a\n"
                       "    return 0;\n"
                       "}\n");
    const QString out =
        QStringLiteral("main.cpp:3:5: error: expected initializer before 'return'\n");
    const FirstError e = firstError(out, QStringLiteral("main.cpp"), source);
    QVERIFY(e.valid);
    QCOMPARE(e.line, 2);
    QCOMPARE(e.column, 10);
}

void CompileDiagnosticsTest::ignoresCommentsWhenRemappingSemicolon()
{
    const QString source =
        QStringLiteral("int x = 1 // missing semicolon here\n"
                       "int y = 2;\n");
    const QString out =
        QStringLiteral("main.cpp:2:1: error: expected ';' before 'int'\n");
    const FirstError e = firstError(out, QStringLiteral("main.cpp"), source);
    QVERIFY(e.valid);
    QCOMPARE(e.line, 1);
    QCOMPARE(e.column, 10);
}

void CompileDiagnosticsTest::returnsFirstOfMultipleErrors()
{
    const QString out =
        QStringLiteral("main.cpp:5:3: error: first problem\n"
                       "main.cpp:12:8: error: second problem\n"
                       "main.cpp:20:1: error: third problem\n");
    const FirstError e = firstError(out);
    QVERIFY(e.valid);
    QCOMPARE(e.line, 5);
    QCOMPARE(e.message, QStringLiteral("first problem"));
}

void CompileDiagnosticsTest::windowsDrivePathWithColon()
{
    const QString out =
        QStringLiteral("C:\\Users\\zk\\main.cpp:8:14: error: 'cout' was not declared\n");
    const FirstError e = firstError(out);
    QVERIFY(e.valid);
    QCOMPARE(e.line, 8);
    QCOMPARE(e.column, 14);
}

void CompileDiagnosticsTest::ignoresErrorsFromIncludedHeaders_data()
{
    QTest::addColumn<QString>("output");
    QTest::addColumn<int>("expectedLine");

    QTest::newRow("header first") << QStringLiteral(
        "C:\\project\\include\\vector:4:7: error: header problem\n"
        "main.cpp:9:3: error: source problem\n") << 9;
    QTest::newRow("header only") << QStringLiteral(
        "C:\\project\\include\\vector:4:7: error: header problem\n") << 0;
}

void CompileDiagnosticsTest::ignoresErrorsFromIncludedHeaders()
{
    QFETCH(QString, output);
    QFETCH(int, expectedLine);
    const FirstError e = firstError(output, QStringLiteral("main.cpp"));
    if (expectedLine == 0) {
        QVERIFY(!e.valid);
        return;
    }
    QVERIFY(e.valid);
    QCOMPARE(e.line, expectedLine);
    QCOMPARE(e.message, QStringLiteral("source problem"));
}

void CompileDiagnosticsTest::noErrorWhenOnlyLinkerFailure()
{
    // Linker lines carry no file:line:col prefix; no false marker should appear.
    const QString out =
        QStringLiteral("main.o: In function `main':\n"
                       "main.cpp:(.text+0x20): undefined reference to `foo()'\n"
                       "collect2.exe: error: ld returned 1 exit status\n");
    const FirstError e = firstError(out);
    QVERIFY(!e.valid);
}

void CompileDiagnosticsTest::invalidWhenEmpty()
{
    QVERIFY(!firstError(QString()).valid);
    QVERIFY(!firstError(QStringLiteral("编译成功，用时 42 ms。")).valid);
}

QTEST_MAIN(CompileDiagnosticsTest)
#include "tst_compile_diagnostics.moc"
