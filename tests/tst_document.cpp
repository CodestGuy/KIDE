#include "TestSupport.h"

#include "editor/DocumentManager.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

class DocumentTest : public QObject
{
    Q_OBJECT

private slots:
    void templateAndRevision();
    void editingMarksModified();
    void saveOpenRoundTripWithUnicodePath();
    void crlfAndBomArePreserved();
    void saveFailureReportsReason();
    void legacyEncodingFallbackLoads();
};

void DocumentTest::templateAndRevision()
{
    DocumentManager document;
    QVERIFY(document.sourceText().contains(QStringLiteral("int main()")));
    QVERIFY(document.sourceText().contains(QStringLiteral("#include <bits/stdc++.h>")));
    QVERIFY(document.sourceText().contains(QStringLiteral("    return 0;")));
    QVERIFY(document.sourceText().contains(QStringLiteral("int main() {\n    \n")));
    QVERIFY(!document.sourceText().contains(QLatin1Char('\t')));
    QVERIFY(!document.isModified());
    QVERIFY(!document.hasPath());
    QCOMPARE(document.fileName(), QStringLiteral("未命名.cpp"));
}

void DocumentTest::editingMarksModified()
{
    DocumentManager document;
    const quint64 initialRevision = document.revision();
    QSignalSpy modifiedSpy(&document, &DocumentManager::modifiedChanged);
    document.updateFromEditor(QStringLiteral("int main() { return 0; }\n"));
    QVERIFY(document.isModified());
    QCOMPARE(modifiedSpy.count(), 1);
    QVERIFY(document.revision() > initialRevision);

    const quint64 revisionAfterEdit = document.revision();
    document.updateFromEditor(document.sourceText());
    QCOMPARE(document.revision(), revisionAfterEdit);
}

void DocumentTest::saveOpenRoundTripWithUnicodePath()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(QDir(directory.path()).mkpath(QStringLiteral("我的 程序")));
    const QString path = QDir(directory.path()).filePath(QStringLiteral("我的 程序/测试.cpp"));

    const QString source = QStringLiteral(
        "// 中文注释\n"
        "#include <iostream>\n"
        "using namespace std;\n"
        "int main() {\n"
        "    cout << \"你好，信息学竞赛！\" << '\\n';\n"
        "    return 0;\n"
        "}\n");

    DocumentManager document;
    document.replaceContent(source, path, false);
    QString error;
    QVERIFY2(document.saveToFile(path, &error), qPrintable(error));
    QVERIFY(!document.isModified());
    QCOMPARE(document.filePath(), QFileInfo(path).absoluteFilePath());

    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray bytes = file.readAll();
    QVERIFY(bytes.contains("中文注释"));
    QVERIFY(bytes.contains("你好，信息学竞赛！"));

    DocumentManager reloaded;
    QVERIFY2(reloaded.loadFromFile(path, &error), qPrintable(error));
    QCOMPARE(reloaded.sourceText(), source);
    QVERIFY(!reloaded.isModified());
    QCOMPARE(reloaded.fileName(), QStringLiteral("测试.cpp"));
}

void DocumentTest::crlfAndBomArePreserved()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = QDir(directory.path()).filePath(QStringLiteral("bom.cpp"));

    QByteArray original("\xEF\xBB\xBF");
    original += "// comment\r\nint main() {\r\n    return 0;\r\n}\r\n";
    QString error;
    QVERIFY2(writeTextFile(path, original, &error), qPrintable(error));

    DocumentManager document;
    QVERIFY2(document.loadFromFile(path, &error), qPrintable(error));
    QVERIFY(document.hasUtf8Bom());
    QCOMPARE(document.lineEnding(), DocumentManager::LineEnding::CrLf);
    QVERIFY(!document.sourceText().contains(QLatin1Char('\r')));
    QCOMPARE(document.sourceText().count(QLatin1Char('\n')), 4);

    QVERIFY2(document.saveToFile(path, &error), qPrintable(error));
    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    const QByteArray saved = file.readAll();
    QVERIFY(saved.startsWith("\xEF\xBB\xBF"));
    QVERIFY(saved.contains("\r\n"));
    QVERIFY(!saved.contains("\n\n"));
}

void DocumentTest::saveFailureReportsReason()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = QDir(directory.path()).filePath(QStringLiteral("missing/child.cpp"));

    DocumentManager document;
    QString error;
    QVERIFY(!document.saveToFile(path, &error));
    QVERIFY(!error.isEmpty());
    QVERIFY(document.isModified() == false); // fresh template is not modified
}

void DocumentTest::legacyEncodingFallbackLoads()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = QDir(directory.path()).filePath(QStringLiteral("legacy.cpp"));

    // GBK bytes for "你好" followed by valid C++ source.
    QByteArray bytes = "// ";
    bytes += QByteArray::fromHex("C4E3BAC3");
    bytes += "\nint main() { return 0; }\n";
    QString error;
    QVERIFY2(writeTextFile(path, bytes, &error), qPrintable(error));

    DocumentManager document;
    QVERIFY2(document.loadFromFile(path, &error), qPrintable(error));
    QVERIFY(document.sourceText().contains(QStringLiteral("int main()")));
    QVERIFY(!document.sourceText().contains(QChar::ReplacementCharacter));
}

QTEST_MAIN(DocumentTest)
#include "tst_document.moc"
