#include "TestSupport.h"

#include "compiler/CompilerManager.h"
#include "runner/ProcessRunner.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QtTest>

class CompileRunTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void compileAndRunWithStandardInput();
    void continuousInteractiveInput();
    void emptyInputLineIsSent();
    void promptBeforeInputIsShown();
    void compileFailureShowsGccDiagnostics();
    void unicodeOutput();
    void compileInPathWithSpacesAndUnicode();
    void infiniteLoopCanBeStopped();
    void crashIsReportedAsAbnormalExit();
    void abortIsReportedAsNonZeroExit();
    void outputIsBounded();
    void missingCompilerIsReported();
    void missingProgramIsReported();

private:
    QString compile(const QString &directory, const QString &sourceName,
                    const QString &outputName = QStringLiteral("program.exe"));
    QString m_compiler;
};

void CompileRunTest::initTestCase()
{
    m_compiler = findCompilerExecutable();
    if (m_compiler.isEmpty())
        QSKIP("No MinGW-w64 g++ found; skipping real compiler/process tests.");
    qInfo() << "Using compiler:" << m_compiler;
}

QString CompileRunTest::compile(const QString &directory, const QString &sourceName,
                                const QString &outputName)
{
    CompilerManager compiler;
    compiler.setCompilerPath(m_compiler);

    QSignalSpy finishedSpy(&compiler, &CompilerManager::finished);
    if (!finishedSpy.isValid())
        return {};

    CompileRequest request;
    request.workingDirectory = directory;
    request.sourceFileName = sourceName;
    request.outputFilePath = QDir(directory).filePath(outputName);
    request.documentRevision = 1;

    if (!compiler.compile(request))
        return {};
    if (!finishedSpy.wait(60000))
        return {};
    const QList<QVariant> arguments = finishedSpy.takeFirst();
    if (!arguments.at(0).toBool())
        qWarning() << "Compilation failed:" << arguments.at(3).toString();
    return arguments.at(0).toBool() ? arguments.at(2).toString() : QString();
}

void CompileRunTest::compileAndRunWithStandardInput()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = QStringLiteral(
        "#include <iostream>\n"
        "using namespace std;\n"
        "int main() {\n"
        "    int a, b;\n"
        "    cin >> a >> b;\n"
        "    cout << a + b << '\\n';\n"
        "    return 0;\n"
        "}\n");
    QVERIFY(writeTextFile(QDir(directory.path()).filePath(QStringLiteral("main.cpp")),
                          source.toUtf8()));
    const QString executable = compile(directory.path(), QStringLiteral("main.cpp"));
    QVERIFY2(!executable.isEmpty(), "compiler did not produce an executable");
    QVERIFY(QFileInfo::exists(executable));

    ProcessRunner runner;
    QString output;
    QSignalSpy startedSpy(&runner, &ProcessRunner::started);
    QSignalSpy finishedSpy(&runner, &ProcessRunner::finished);
    connect(&runner, &ProcessRunner::outputReceived, this,
            [&output](const QString &text, bool) { output += text; });

    QVERIFY(runner.start(executable, {}, directory.path()));
    QTRY_COMPARE_WITH_TIMEOUT(startedSpy.count(), 1, 5000);
    QVERIFY(runner.sendInput(QStringLiteral("3 5")));
    QTRY_VERIFY_WITH_TIMEOUT(output.contains(QStringLiteral("8")), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 10000);

    QCOMPARE(runner.state(), ProcessRunner::Finished);
    QCOMPARE(runner.exitCode(), 0);
    QVERIFY(runner.detail().contains(QStringLiteral("退出代码：0")));
    QVERIFY(output.contains(QStringLiteral("8")));
    QVERIFY(!output.contains(QChar::ReplacementCharacter));
}

void CompileRunTest::continuousInteractiveInput()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = QStringLiteral(
        "#include <iostream>\n"
        "using namespace std;\n"
        "int main() {\n"
        "    int x;\n"
        "    while (cin >> x) {\n"
        "        if (x == 0) break;\n"
        "        cout << \"sq=\" << x * x << '\\n';\n"
        "    }\n"
        "    return 0;\n"
        "}\n");
    QVERIFY(writeTextFile(QDir(directory.path()).filePath(QStringLiteral("main.cpp")),
                          source.toUtf8()));
    const QString executable = compile(directory.path(), QStringLiteral("main.cpp"));
    QVERIFY(!executable.isEmpty());

    ProcessRunner runner;
    QString output;
    QSignalSpy startedSpy(&runner, &ProcessRunner::started);
    QSignalSpy finishedSpy(&runner, &ProcessRunner::finished);
    connect(&runner, &ProcessRunner::outputReceived, this,
            [&output](const QString &text, bool) { output += text; });

    QVERIFY(runner.start(executable, {}, directory.path()));
    QTRY_COMPARE_WITH_TIMEOUT(startedSpy.count(), 1, 5000);

    QVERIFY(runner.sendInput(QStringLiteral("2")));
    QTRY_VERIFY_WITH_TIMEOUT(output.contains(QStringLiteral("sq=4")), 10000);
    QVERIFY(runner.sendInput(QStringLiteral("3")));
    QTRY_VERIFY_WITH_TIMEOUT(output.contains(QStringLiteral("sq=9")), 10000);
    QVERIFY(runner.sendInput(QStringLiteral("4")));
    QTRY_VERIFY_WITH_TIMEOUT(output.contains(QStringLiteral("sq=16")), 10000);
    QVERIFY(runner.sendInput(QStringLiteral("0")));
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 10000);
    QCOMPARE(runner.exitCode(), 0);
    QCOMPARE(runner.state(), ProcessRunner::Finished);
}

void CompileRunTest::emptyInputLineIsSent()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = QStringLiteral(
        "#include <iostream>\n"
        "#include <string>\n"
        "int main() {\n"
        "    std::string line;\n"
        "    std::getline(std::cin, line);\n"
        "    std::cout << \"line=[\" << line << \"]\\n\";\n"
        "    return 0;\n"
        "}\n");
    QVERIFY(writeTextFile(QDir(directory.path()).filePath(QStringLiteral("main.cpp")),
                          source.toUtf8()));
    const QString executable = compile(directory.path(), QStringLiteral("main.cpp"));
    QVERIFY(!executable.isEmpty());

    ProcessRunner runner;
    QString output;
    QSignalSpy startedSpy(&runner, &ProcessRunner::started);
    QSignalSpy finishedSpy(&runner, &ProcessRunner::finished);
    connect(&runner, &ProcessRunner::outputReceived, this,
            [&output](const QString &text, bool) { output += text; });
    QVERIFY(runner.start(executable, {}, directory.path()));
    QTRY_COMPARE_WITH_TIMEOUT(startedSpy.count(), 1, 5000);
    QVERIFY(runner.sendInput(QString()));
    QTRY_VERIFY_WITH_TIMEOUT(output.contains(QStringLiteral("line=[]")), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 10000);
    QCOMPARE(runner.exitCode(), 0);
}

void CompileRunTest::promptBeforeInputIsShown()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = QStringLiteral(
        "#include <iostream>\n"
        "int main() {\n"
        "    std::cout << \"prompt> \" << std::flush;\n"
        "    int x = 0;\n"
        "    std::cin >> x;\n"
        "    std::cout << x << '\\n';\n"
        "    return 0;\n"
        "}\n");
    QVERIFY(writeTextFile(QDir(directory.path()).filePath(QStringLiteral("main.cpp")),
                          source.toUtf8()));
    const QString executable = compile(directory.path(), QStringLiteral("main.cpp"));
    QVERIFY(!executable.isEmpty());

    ProcessRunner runner;
    QString output;
    QSignalSpy startedSpy(&runner, &ProcessRunner::started);
    QSignalSpy finishedSpy(&runner, &ProcessRunner::finished);
    connect(&runner, &ProcessRunner::outputReceived, this,
            [&output](const QString &text, bool) { output += text; });
    QVERIFY(runner.start(executable, {}, directory.path()));
    QTRY_COMPARE_WITH_TIMEOUT(startedSpy.count(), 1, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(output.contains(QStringLiteral("prompt>")), 10000);
    QVERIFY(runner.sendInput(QStringLiteral("7")));
    QTRY_VERIFY_WITH_TIMEOUT(output.contains(QStringLiteral("7")), 10000);
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 10000);
    QCOMPARE(runner.exitCode(), 0);
}

void CompileRunTest::compileFailureShowsGccDiagnostics()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = QStringLiteral(
        "#include <iostream>\n"
        "using namespace std;\n"
        "int main() {\n"
        "    cout << 123\n"
        "    return 0;\n"
        "}\n");
    QVERIFY(writeTextFile(QDir(directory.path()).filePath(QStringLiteral("main.cpp")),
                          source.toUtf8()));

    CompilerManager compiler;
    compiler.setCompilerPath(m_compiler);
    QString output;
    connect(&compiler, &CompilerManager::outputReceived, this,
            [&output](const QString &text) { output += text; });

    QSignalSpy finishedSpy(&compiler, &CompilerManager::finished);
    CompileRequest request;
    request.workingDirectory = directory.path();
    request.sourceFileName = QStringLiteral("main.cpp");
    request.outputFilePath = QDir(directory.path()).filePath(QStringLiteral("program.exe"));
    request.documentRevision = 2;
    QVERIFY(compiler.compile(request));
    QVERIFY(finishedSpy.wait(60000));

    const QList<QVariant> arguments = finishedSpy.takeFirst();
    QVERIFY(!arguments.at(0).toBool());
    QVERIFY(output.contains(QStringLiteral("error:")));
    QVERIFY(output.contains(QStringLiteral("main.cpp")));
    QVERIFY(!QFileInfo::exists(request.outputFilePath));
    QCOMPARE(compiler.state(), CompilerManager::Failed);
}

void CompileRunTest::unicodeOutput()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = QStringLiteral(
        "#include <iostream>\n"
        "using namespace std;\n"
        "int main() {\n"
        "    cout << \"你好，信息学竞赛！\" << '\\n';\n"
        "    return 0;\n"
        "}\n");
    QVERIFY(writeTextFile(QDir(directory.path()).filePath(QStringLiteral("main.cpp")),
                          source.toUtf8()));
    const QString executable = compile(directory.path(), QStringLiteral("main.cpp"));
    QVERIFY(!executable.isEmpty());

    ProcessRunner runner;
    QString output;
    QSignalSpy finishedSpy(&runner, &ProcessRunner::finished);
    connect(&runner, &ProcessRunner::outputReceived, this,
            [&output](const QString &text, bool) { output += text; });
    QVERIFY(runner.start(executable, {}, directory.path()));
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 10000);
    QVERIFY2(output.contains(QStringLiteral("你好，信息学竞赛！")),
             qPrintable(QStringLiteral("actual output: %1").arg(output)));
}

void CompileRunTest::compileInPathWithSpacesAndUnicode()
{
    QTemporaryDir parent;
    QVERIFY(parent.isValid());
    const QString directory = QDir(parent.path()).filePath(QStringLiteral("编译 目录"));
    QVERIFY(QDir().mkpath(directory));

    const QString source = QStringLiteral(
        "#include <iostream>\n"
        "int main() {\n"
        "    std::cout << \"path-ok\\n\";\n"
        "    return 0;\n"
        "}\n");
    QVERIFY(writeTextFile(QDir(directory).filePath(QStringLiteral("main 源.cpp")),
                          source.toUtf8()));
    const QString executable = compile(directory, QStringLiteral("main 源.cpp"),
                                       QStringLiteral("program 输出.exe"));
    QVERIFY(!executable.isEmpty());
    QVERIFY(QFileInfo::exists(executable));

    ProcessRunner runner;
    QString output;
    QSignalSpy finishedSpy(&runner, &ProcessRunner::finished);
    connect(&runner, &ProcessRunner::outputReceived, this,
            [&output](const QString &text, bool) { output += text; });
    QVERIFY(runner.start(executable, {}, directory));
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 10000);
    QVERIFY(output.contains(QStringLiteral("path-ok")));
    QCOMPARE(runner.exitCode(), 0);
}

void CompileRunTest::infiniteLoopCanBeStopped()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = QStringLiteral(
        "int main() {\n"
        "    while (true) {\n"
        "    }\n"
        "}\n");
    QVERIFY(writeTextFile(QDir(directory.path()).filePath(QStringLiteral("main.cpp")),
                          source.toUtf8()));
    const QString executable = compile(directory.path(), QStringLiteral("main.cpp"));
    QVERIFY(!executable.isEmpty());

    ProcessRunner runner;
    QSignalSpy startedSpy(&runner, &ProcessRunner::started);
    QSignalSpy finishedSpy(&runner, &ProcessRunner::finished);
    QVERIFY(runner.start(executable, {}, directory.path()));
    QTRY_COMPARE_WITH_TIMEOUT(startedSpy.count(), 1, 5000);
    QCOMPARE(runner.state(), ProcessRunner::Running);

    QElapsedTimer timer;
    timer.start();
    runner.stop();
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 8000);
    QVERIFY(timer.elapsed() < 8000);
    QCOMPARE(runner.state(), ProcessRunner::Stopped);
    QVERIFY(runner.detail().contains(QStringLiteral("停止")));
    QVERIFY(!runner.isRunning());
}

void CompileRunTest::crashIsReportedAsAbnormalExit()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = QStringLiteral(
        "int main() {\n"
        "    volatile int *p = nullptr;\n"
        "    *p = 42;\n"
        "    return 0;\n"
        "}\n");
    QVERIFY(writeTextFile(QDir(directory.path()).filePath(QStringLiteral("main.cpp")),
                          source.toUtf8()));
    const QString executable = compile(directory.path(), QStringLiteral("main.cpp"));
    QVERIFY(!executable.isEmpty());

    ProcessRunner runner;
    QSignalSpy finishedSpy(&runner, &ProcessRunner::finished);
    QVERIFY(runner.start(executable, {}, directory.path()));
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 10000);
    QCOMPARE(runner.state(), ProcessRunner::Failed);
    QVERIFY(runner.detail().contains(QStringLiteral("异常退出")));
}

void CompileRunTest::abortIsReportedAsNonZeroExit()
{
    // On Windows/MinGW, abort() terminates through the C runtime with exit
    // code 3.  QProcess reports this as a normal exit, so the IDE reports the
    // non-zero exit code instead of pretending it was a success.  True crash
    // codes (NTSTATUS, negative values) are handled by the previous test.
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = QStringLiteral(
        "#include <cstdlib>\n"
        "int main() {\n"
        "    std::abort();\n"
        "}\n");
    QVERIFY(writeTextFile(QDir(directory.path()).filePath(QStringLiteral("main.cpp")),
                          source.toUtf8()));
    const QString executable = compile(directory.path(), QStringLiteral("main.cpp"));
    QVERIFY(!executable.isEmpty());

    ProcessRunner runner;
    QSignalSpy finishedSpy(&runner, &ProcessRunner::finished);
    QVERIFY(runner.start(executable, {}, directory.path()));
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 10000);
    QCOMPARE(runner.exitCode(), 3);
    QCOMPARE(runner.state(), ProcessRunner::Finished);
    QVERIFY(runner.detail().contains(QStringLiteral("退出代码：3")));
    QVERIFY(!runner.isRunning());
}

void CompileRunTest::outputIsBounded()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString source = QStringLiteral(
        "#include <iostream>\n"
        "using namespace std;\n"
        "int main() {\n"
        "    for (int i = 0; i < 120000; ++i)\n"
        "        cout << \"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef\\n\";\n"
        "    return 0;\n"
        "}\n");
    QVERIFY(writeTextFile(QDir(directory.path()).filePath(QStringLiteral("main.cpp")),
                          source.toUtf8()));
    const QString executable = compile(directory.path(), QStringLiteral("main.cpp"));
    QVERIFY(!executable.isEmpty());

    ProcessRunner runner;
    qsizetype received = 0;
    QString lastChunk;
    QSignalSpy finishedSpy(&runner, &ProcessRunner::finished);
    connect(&runner, &ProcessRunner::outputReceived, this,
            [&received, &lastChunk](const QString &text, bool) {
                received += text.size();
                lastChunk = text.right(200);
            });
    QVERIFY(runner.start(executable, {}, directory.path()));
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 60000);
    QCOMPARE(runner.state(), ProcessRunner::Finished);
    qInfo() << "bounded output chars:" << received;
    QVERIFY2(received <= (4 * 1024 * 1024) + 256,
             qPrintable(QStringLiteral("received %1 chars").arg(received)));
    QVERIFY(lastChunk.contains(QStringLiteral("已被丢弃")));
}

void CompileRunTest::missingCompilerIsReported()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    CompilerManager compiler;
    compiler.setCompilerPath(QStringLiteral("D:/definitely/not/here/g++.exe"));

    QString output;
    connect(&compiler, &CompilerManager::outputReceived, this,
            [&output](const QString &text) { output += text; });
    QSignalSpy finishedSpy(&compiler, &CompilerManager::finished);

    CompileRequest request;
    request.workingDirectory = directory.path();
    request.sourceFileName = QStringLiteral("main.cpp");
    request.outputFilePath = QDir(directory.path()).filePath(QStringLiteral("program.exe"));
    request.documentRevision = 7;

    QVERIFY(compiler.compile(request));
    // A missing compiler is reported synchronously by compile(); wait() would
    // block for a signal that has already been emitted.
    QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.count(), 1, 5000);
    const QList<QVariant> arguments = finishedSpy.takeFirst();
    QVERIFY(!arguments.at(0).toBool());
    QCOMPARE(arguments.at(1).toULongLong(), quint64(7));
    QVERIFY(arguments.at(3).toString().contains(QStringLiteral("未找到")));
    QCOMPARE(compiler.state(), CompilerManager::Failed);
    QVERIFY(output.contains(QStringLiteral("未找到")));
    QVERIFY(!QFileInfo::exists(request.outputFilePath));
}

void CompileRunTest::missingProgramIsReported()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    ProcessRunner runner;
    QSignalSpy failedSpy(&runner, &ProcessRunner::startFailed);
    QVERIFY(!runner.start(QDir(directory.path()).filePath(QStringLiteral("nope.exe")),
                          {}, directory.path()));
    QCOMPARE(runner.state(), ProcessRunner::Failed);
    QCOMPARE(failedSpy.count(), 1);
    QVERIFY(failedSpy.takeFirst().at(0).toString().contains(QStringLiteral("不存在")));
    QVERIFY(!runner.isRunning());
}

QTEST_MAIN(CompileRunTest)
#include "tst_compile_run.moc"
