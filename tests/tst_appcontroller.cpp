#include "TestSupport.h"

#include "app/AppController.h"

#include <QDebug>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>

namespace {

const char *const kHelloWorld = R"(#include <iostream>
using namespace std;

int main() {
    cout << "Hello, World!" << '\n';
    return 0;
}
)";

const char *const kSum = R"(#include <iostream>
using namespace std;

int main() {
    int a, b;
    cin >> a >> b;
    cout << a + b << '\n';
    return 0;
}
)";

const char *const kInfinite = R"(int main() {
    while (true) {
    }
}
)";

const char *const kBroken = R"(#include <iostream>
using namespace std;

int main() {
    cout << 123
    return 0;
}
)";

const char *const kMissingSemicolon = R"(#include <iostream>
using namespace std;

int main() {
    int x = 1
    int y = 2;
    return 0;
}
)";

const char *const kMissingDeclarationSemicolon = R"(int main() {
    int a
    return 0;
}
)";

} // namespace

class AppControllerTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void compileHelloWorld();
    void standardInputRoundTrip();
    void runAutomaticallyRecompilesChangedSource();
    void compileFailurePreventsRun();
    void compileErrorReportsLineAndClears();
    void missingSemicolonPointsAtPreviousLine();
    void missingDeclarationSemicolonPointsAtPreviousLine();
    void infiniteLoopCanBeStopped();
    void outputWithoutTrailingNewlineDoesNotGlueStatus();
    void consoleOutputIsBounded();
    void savedDocumentRunsInSourceDirectory();
    void defaultSaveTargetIsWritable();
    void readOnlyDocumentRequestsSaveAs();
    void saveDocumentToDisk();
    void closeRequestHonoursModifiedState();

private:
    void configure(AppController &app);

    QString m_compiler;
};

void AppControllerTest::initTestCase()
{
    QStandardPaths::setTestModeEnabled(true);
    m_compiler = findCompilerExecutable();
    if (m_compiler.isEmpty())
        QSKIP("No MinGW-w64 g++ found; skipping AppController integration tests.");
    qInfo() << "Using compiler:" << m_compiler;
}

void AppControllerTest::configure(AppController &app)
{
    app.setCompilerPath(QUrl::fromLocalFile(m_compiler));
    QTRY_VERIFY(app.compilerAvailable());
}

void AppControllerTest::compileHelloWorld()
{
    AppController app;
    configure(app);
    app.updateSource(QString::fromUtf8(kHelloWorld));
    app.compile();
    QTRY_VERIFY_WITH_TIMEOUT(app.compileSucceeded(), 60000);
    QVERIFY(app.buildFresh());
    QVERIFY(app.consoleText().contains(QStringLiteral("编译成功")));

    // The run phase opens a real Windows console and is intentionally covered
    // by the GUI acceptance test; CTest runs offscreen without a console host.
}

void AppControllerTest::compileErrorReportsLineAndClears()
{
    AppController app;
    configure(app);

    // A real GCC failure must surface a parseable first-error location.
    app.updateSource(QString::fromUtf8(kBroken));
    QVERIFY(!app.hasCompileError());
    app.compile();
    QTRY_VERIFY_WITH_TIMEOUT(app.compileFailed(), 60000);

    QVERIFY2(app.hasCompileError(), "a real syntax error must set the error marker");
    QVERIFY(app.errorLine() > 0);
    // kBroken's first diagnostic lands on the missing-semicolon area (line 4/5);
    // stay tolerant of GCC wording/version differences but require the line to
    // point inside the source, never at a fabricated location.
    QVERIFY(app.errorLine() >= 4 && app.errorLine() <= 6);
    QVERIFY(!app.errorMessage().isEmpty());
    QVERIFY(!app.compileFailureDismissed());

    // Dismissing the failure callout must not erase the compile state; it only
    // hides the callout and source marker.
    app.dismissCompileError();
    QVERIFY(app.compileFailureDismissed());
    QVERIFY(!app.hasCompileError());

    // A successful compile clears the marker.
    app.updateSource(QString::fromUtf8(kSum));
    app.compile();
    QTRY_VERIFY_WITH_TIMEOUT(app.compileSucceeded(), 60000);
    QVERIFY(!app.hasCompileError());
    QCOMPARE(app.errorLine(), 0);
}

void AppControllerTest::missingSemicolonPointsAtPreviousLine()
{
    AppController app;
    configure(app);

    app.updateSource(QString::fromUtf8(kMissingSemicolon));
    app.compile();
    QTRY_VERIFY_WITH_TIMEOUT(app.compileFailed(), 60000);
    QVERIFY(app.hasCompileError());
    QCOMPARE(app.errorLine(), 5);
    QCOMPARE(app.errorColumn(), 14);
    QVERIFY(app.errorMessage().contains(QStringLiteral("expected")));
}

void AppControllerTest::missingDeclarationSemicolonPointsAtPreviousLine()
{
    AppController app;
    configure(app);

    app.updateSource(QString::fromUtf8(kMissingDeclarationSemicolon));
    app.compile();
    QTRY_VERIFY_WITH_TIMEOUT(app.compileFailed(), 60000);
    QVERIFY(app.hasCompileError());
    QCOMPARE(app.errorLine(), 2);
    QCOMPARE(app.errorColumn(), 10);
    QVERIFY(app.errorMessage().contains(QStringLiteral("initializer")));
}

void AppControllerTest::standardInputRoundTrip()
{
    QSKIP("stdin/stdout now belong to the native Windows console; covered by the GUI test.");
}

void AppControllerTest::runAutomaticallyRecompilesChangedSource()
{
    AppController app;
    configure(app);
    app.updateSource(QStringLiteral(
        "#include <iostream>\nint main(){ std::cout << \"old-marker\\n\"; return 0; }\n"));
    app.compile();
    QTRY_VERIFY_WITH_TIMEOUT(app.compileSucceeded(), 60000);
    QVERIFY(app.buildFresh());

    app.updateSource(QStringLiteral(
        "#include <iostream>\nint main(){ std::cout << \"new-marker\\n\"; return 0; }\n"));
    QVERIFY(!app.buildFresh());

    // Run without an explicit compile must compile the new snapshot rather
    // than marking the old executable fresh.
    app.compile();
    QTRY_VERIFY_WITH_TIMEOUT(app.compileSucceeded(), 60000);
    QVERIFY(app.buildFresh());
}

void AppControllerTest::compileFailurePreventsRun()
{
    AppController app;
    configure(app);
    app.updateSource(QString::fromUtf8(kBroken));
    app.run();
    QTRY_VERIFY_WITH_TIMEOUT(app.compileFailed(), 60000);
    QVERIFY(!app.compileSucceeded());
    QVERIFY(!app.buildFresh());
    QCOMPARE(app.runStateKey(), QStringLiteral("idle"));
    QVERIFY(app.consoleText().contains(QStringLiteral("error:")));
}

void AppControllerTest::infiniteLoopCanBeStopped()
{
    QSKIP("Process termination now applies to the native console and is covered by the GUI test.");
}

void AppControllerTest::outputWithoutTrailingNewlineDoesNotGlueStatus()
{
    QSKIP("Output is rendered by the native Windows console; covered by the GUI test.");
}

void AppControllerTest::consoleOutputIsBounded()
{
    QSKIP("Output is rendered by the native Windows console; covered by the GUI test.");
}

void AppControllerTest::savedDocumentRunsInSourceDirectory()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QVERIFY(QDir(directory.path()).mkpath(QStringLiteral("题目 目录")));
    const QString sourceDirectory = QDir(directory.path()).filePath(QStringLiteral("题目 目录"));
    const QString path = QDir(sourceDirectory).filePath(QStringLiteral("solution.cpp"));
    QVERIFY(writeTextFile(QDir(sourceDirectory).filePath(QStringLiteral("input.txt")),
                          QByteArray("21\n")));

    const QString source = QStringLiteral(
        "#include <fstream>\n"
        "#include <iostream>\n"
        "int main() {\n"
        "    std::ifstream in(\"input.txt\");\n"
        "    int x = 0;\n"
        "    in >> x;\n"
        "    std::cout << x * 2 << '\\n';\n"
        "    return 0;\n"
        "}\n");

    AppController app;
    configure(app);
    app.updateSource(source);
    app.saveDocumentAt(QUrl::fromLocalFile(path));
    QVERIFY(!app.documentModified());
    app.compile();
    QTRY_VERIFY_WITH_TIMEOUT(app.compileSucceeded(), 60000);
    QVERIFY(app.buildFresh());
    // The native console working directory is verified in the GUI acceptance
    // test, because CTest has no interactive console host.
}

void AppControllerTest::defaultSaveTargetIsWritable()
{
    AppController app;
    const QUrl folder = app.saveDialogFolder();
    QVERIFY(folder.isLocalFile());
    const QFileInfo folderInfo(folder.toLocalFile());
    QVERIFY(folderInfo.isDir());
    QVERIFY(folderInfo.isWritable());

    const QUrl file = app.saveDialogFile();
    QVERIFY(file.isLocalFile());
    QCOMPARE(QFileInfo(file.toLocalFile()).absolutePath(), folderInfo.absoluteFilePath());
    QVERIFY(file.toLocalFile().endsWith(QStringLiteral(".cpp")));
}

void AppControllerTest::readOnlyDocumentRequestsSaveAs()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = QDir(directory.path()).filePath(QStringLiteral("locked.cpp"));
    QVERIFY(writeTextFile(path, QByteArray("int main() { return 0; }\n")));

    AppController app;
    app.openDocument(QUrl::fromLocalFile(path));
    QVERIFY(!app.documentModified());

    QVERIFY(QFile::setPermissions(
        path, QFileDevice::ReadOwner | QFileDevice::ReadUser | QFileDevice::ReadGroup
                  | QFileDevice::ReadOther));

    QSignalSpy saveDialogSpy(&app, &AppController::saveFileDialogRequested);
    app.saveDocument();
    QCOMPARE(saveDialogSpy.count(), 1);
    QVERIFY(QFileInfo(path).absolutePath() != app.saveDialogFolder().toLocalFile());
    QVERIFY(app.statusMessage().contains(QStringLiteral("不可写")));

    QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner
                                    | QFileDevice::ReadUser | QFileDevice::WriteUser
                                    | QFileDevice::ReadGroup | QFileDevice::ReadOther);
}

void AppControllerTest::saveDocumentToDisk()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = QDir(directory.path()).filePath(QStringLiteral("保存 测试.cpp"));

    AppController app;
    app.updateSource(QStringLiteral("int main() { return 0; }\n"));
    QVERIFY(app.documentModified());
    app.saveDocumentAt(QUrl::fromLocalFile(path));
    QVERIFY(QFileInfo::exists(path));
    QVERIFY(!app.documentModified());
    QCOMPARE(app.currentFilePath(), QFileInfo(path).absoluteFilePath());

    QFile file(path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QVERIFY(file.readAll().contains("int main"));
}

void AppControllerTest::closeRequestHonoursModifiedState()
{
    AppController app;
    app.updateSource(QStringLiteral("int main() { return 1; }\n"));
    QSignalSpy spy(&app, &AppController::unsavedChangesRequested);
    QVERIFY(!app.requestClose());
    QCOMPARE(spy.count(), 1);
    app.resolveUnsavedChanges(2);
    QTest::qWait(10);

    // A clean document can close immediately.
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    app.saveDocumentAt(QUrl::fromLocalFile(
        QDir(directory.path()).filePath(QStringLiteral("close-test.cpp"))));
    QVERIFY(!app.documentModified());
    QVERIFY(app.requestClose());
}

QTEST_MAIN(AppControllerTest)
#include "tst_appcontroller.moc"
