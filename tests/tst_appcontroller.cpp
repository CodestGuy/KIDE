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

} // namespace

class AppControllerTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void compileAndRunHelloWorld();
    void standardInputRoundTrip();
    void runAutomaticallyRecompilesChangedSource();
    void compileFailurePreventsRun();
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

void AppControllerTest::compileAndRunHelloWorld()
{
    AppController app;
    configure(app);
    app.updateSource(QString::fromUtf8(kHelloWorld));
    app.compile();
    QTRY_VERIFY_WITH_TIMEOUT(app.compileSucceeded(), 60000);
    QVERIFY(app.buildFresh());
    QVERIFY(app.consoleText().contains(QStringLiteral("编译成功")));

    app.run();
    QTRY_VERIFY_WITH_TIMEOUT(app.consoleText().contains(QStringLiteral("Hello, World!")), 15000);
    QTRY_VERIFY_WITH_TIMEOUT(app.runStateKey() == QStringLiteral("finished"), 15000);
    QCOMPARE(app.runExitCode(), 0);
    QVERIFY(app.consoleText().contains(QStringLiteral("退出代码：0")));
    QVERIFY(!app.consoleText().contains(QChar::ReplacementCharacter));
}

void AppControllerTest::standardInputRoundTrip()
{
    AppController app;
    configure(app);
    app.updateSource(QString::fromUtf8(kSum));
    app.run();
    QTRY_VERIFY_WITH_TIMEOUT(app.isRunning(), 60000);
    app.sendInput(QStringLiteral("7 8"));
    QTRY_VERIFY_WITH_TIMEOUT(app.consoleText().contains(QStringLiteral("» 7 8")), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(app.consoleText().contains(QStringLiteral("15")), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(app.runStateKey() == QStringLiteral("finished"), 10000);
    QCOMPARE(app.runExitCode(), 0);
}

void AppControllerTest::runAutomaticallyRecompilesChangedSource()
{
    AppController app;
    configure(app);
    app.updateSource(QStringLiteral(
        "#include <iostream>\nint main(){ std::cout << \"old-marker\\n\"; return 0; }\n"));
    app.run();
    QTRY_VERIFY_WITH_TIMEOUT(app.consoleText().contains(QStringLiteral("old-marker")), 60000);
    QTRY_VERIFY_WITH_TIMEOUT(app.runStateKey() == QStringLiteral("finished"), 15000);
    QVERIFY(app.buildFresh());

    app.updateSource(QStringLiteral(
        "#include <iostream>\nint main(){ std::cout << \"new-marker\\n\"; return 0; }\n"));
    QVERIFY(!app.buildFresh());

    // Run without an explicit compile: the IDE must compile the new snapshot
    // and must not execute the previous executable.
    app.run();
    QTRY_VERIFY_WITH_TIMEOUT(app.consoleText().contains(QStringLiteral("new-marker")), 60000);
    QTRY_VERIFY_WITH_TIMEOUT(app.runStateKey() == QStringLiteral("finished"), 15000);
    QVERIFY(!app.consoleText().contains(QStringLiteral("old-marker")));
    QCOMPARE(app.runExitCode(), 0);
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
    AppController app;
    configure(app);
    app.updateSource(QString::fromUtf8(kInfinite));
    app.run();
    QTRY_VERIFY_WITH_TIMEOUT(app.isRunning(), 60000);
    QTest::qWait(150);
    app.stop();
    QTRY_VERIFY_WITH_TIMEOUT(!app.isRunning(), 8000);
    QCOMPARE(app.runStateKey(), QStringLiteral("stopped"));
    QVERIFY(app.consoleText().contains(QStringLiteral("停止")));
}

void AppControllerTest::outputWithoutTrailingNewlineDoesNotGlueStatus()
{
    AppController app;
    configure(app);
    app.updateSource(QStringLiteral(
        "#include <iostream>\n"
        "int main() {\n"
        "    std::cout << \"no-newline\";\n"
        "    return 0;\n"
        "}\n"));
    app.run();
    QTRY_VERIFY_WITH_TIMEOUT(app.runStateKey() == QStringLiteral("finished"), 60000);
    QVERIFY(app.consoleText().contains(QStringLiteral("no-newline\n程序已结束")));
}

void AppControllerTest::consoleOutputIsBounded()
{
    AppController app;
    configure(app);
    app.updateSource(QStringLiteral(
        "#include <iostream>\n"
        "int main() {\n"
        "    for (int i = 0; i < 40000; ++i)\n"
        "        std::cout << \"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\\n\";\n"
        "    return 0;\n"
        "}\n"));
    app.run();
    QTRY_VERIFY_WITH_TIMEOUT(app.runStateKey() == QStringLiteral("finished"), 60000);
    QCOMPARE(app.runExitCode(), 0);
    // The console mirror is capped at 2 MiB; since it is UTF-16 code units and
    // the output is ASCII, the character count is a good upper-bound check.
    QVERIFY(app.consoleText().size() <= (2 * 1024 * 1024) + 4096);
    QVERIFY(app.consoleTruncated());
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
    app.run();
    QTRY_VERIFY_WITH_TIMEOUT(app.consoleText().contains(QStringLiteral("42")), 60000);
    QTRY_VERIFY_WITH_TIMEOUT(app.runStateKey() == QStringLiteral("finished"), 15000);
    QCOMPARE(app.runExitCode(), 0);
    QCOMPARE(app.runWorkingDirectory(), QFileInfo(sourceDirectory).absoluteFilePath());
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
