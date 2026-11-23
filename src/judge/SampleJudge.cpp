#include "judge/SampleJudge.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

#include <algorithm>

SampleJudge::SampleJudge(QObject *parent)
    : QObject(parent)
{
    m_sampleTimer.setSingleShot(true);
    connect(&m_compiler, &CompilerManager::outputReceived, this,
            [this](const QString &text) { m_compileOutput.append(text); });
    connect(&m_compiler, &CompilerManager::finished, this, &SampleJudge::handleCompileFinished);
    connect(&m_runner, &ProcessRunner::started, this, [this] {
        if (!m_sampleActive)
            return;
        m_runner.sendInput(m_sampleInput, false);
        m_runner.closeInput();
    });
    connect(&m_runner, &ProcessRunner::outputReceived, this,
            [this](const QString &text, bool isError) {
                if (isError)
                    m_errorOutput += text;
                else
                    m_actualOutput += text;
            });
    connect(&m_runner, &ProcessRunner::startFailed, this, [this](const QString &detail) {
        if (m_sampleActive)
            finishSample(QStringLiteral("RuntimeError"), detail);
    });
    connect(&m_runner, &ProcessRunner::finished, this,
            [this](int exitCode, QProcess::ExitStatus exitStatus, const QString &detail) {
                if (!m_sampleActive)
                    return;
                m_sampleTimer.stop();
                m_sampleExitCode = exitCode;
                QString status;
                QString message;
                if (m_sampleTimedOut) {
                    status = QStringLiteral("TimeLimitExceeded");
                    message = QStringLiteral("本地样例运行超时。");
                } else if (exitStatus != QProcess::NormalExit) {
                    status = QStringLiteral("RuntimeError");
                    message = detail;
                } else if (exitCode != 0) {
                    status = QStringLiteral("RuntimeError");
                    message = QStringLiteral("程序退出代码 %1。").arg(exitCode);
                } else if (m_customSample) {
                    // A custom test has no expected output by design.  It is a
                    // successful run, not a wrong answer.
                    status = QStringLiteral("Ran");
                    message = QStringLiteral("自定义测试运行完成。");
                } else if (normalizeOutput(m_actualOutput) == normalizeOutput(m_expectedOutput)) {
                    status = QStringLiteral("Passed");
                    message = QStringLiteral("输出与样例一致。");
                } else {
                    status = QStringLiteral("WrongAnswer");
                    message = QStringLiteral("实际输出与样例输出不一致。");
                }
                finishSample(status, message, exitCode);
            });
    connect(&m_sampleTimer, &QTimer::timeout, this, [this] {
        if (!m_sampleActive)
            return;
        m_sampleTimedOut = true;
        m_runner.stop();
    });
}

SampleJudge::~SampleJudge()
{
    m_sampleTimer.stop();
    m_runner.shutdown();
    m_compiler.shutdown();
}

bool SampleJudge::runAll(const QString &source, const QVariantList &samples,
                         const QString &sourcePath, const QString &compilerPath, int timeoutMs)
{
    if (m_running)
        return false;
    if (source.trimmed().isEmpty()) {
        setStatus(QStringLiteral("源代码为空，无法运行样例。"));
        return false;
    }
    if (samples.isEmpty()) {
        setStatus(QStringLiteral("当前题目没有可用样例。"));
        return false;
    }
    if (compilerPath.isEmpty()) {
        setStatus(QStringLiteral("尚未找到可用的 g++.exe。"));
        return false;
    }

    // KIDE can be launched from a low-integrity workspace (for example
    // D:\KIDE), where the inherited user %TEMP% is readable but not writable.
    // A normal AppController build has fallback locations; the sample judge
    // must use the same strategy or Run Samples fails before compilation.
    const QStringList sessionBases{
        QDir::tempPath(),
        QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation),
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation),
        QCoreApplication::applicationDirPath() + QStringLiteral("/kide-judge"),
    };
    QStringList attemptedBases;
    for (const QString &base : sessionBases) {
        if (base.isEmpty())
            continue;
        QDir().mkpath(base);
        auto candidate = std::make_unique<QTemporaryDir>(
            QDir(base).filePath(QStringLiteral("KIDE-judge-XXXXXX")));
        if (candidate->isValid()) {
            m_session = std::move(candidate);
            break;
        }
        attemptedBases.append(base);
    }
    if (!m_session || !m_session->isValid()) {
        setStatus(QStringLiteral("无法创建本地评测临时目录（已尝试：%1）。")
                      .arg(attemptedBases.join(QStringLiteral("；"))));
        return false;
    }
    const QString sourceFile = m_session->filePath(QStringLiteral("main.cpp"));
    QSaveFile file(sourceFile);
    if (!file.open(QIODevice::WriteOnly) || file.write(source.toUtf8()) < 0
        || !file.commit()) {
        setStatus(QStringLiteral("无法写入评测源码：%1").arg(file.errorString()));
        return false;
    }
    if (!QDir().mkpath(m_session->filePath(QStringLiteral("work")))) {
        setStatus(QStringLiteral("无法创建本地评测工作目录。"));
        return false;
    }

    m_source = source;
    m_sourcePath = sourcePath;
    m_samples = samples;
    m_results.clear();
    m_compileOutput.clear();
    m_actualOutput.clear();
    m_errorOutput.clear();
    m_compileError.clear();
    m_compileFailed = false;
    m_executable.clear();
    m_total = samples.size();
    m_current = 0;
    m_passed = 0;
    m_timeoutMs = std::max(1000, timeoutMs);
    m_sampleActive = false;
    m_sampleTimedOut = false;
    m_sampleExitCode = 0;
    m_sampleClock.invalidate();

    setRunning(true);
    emit resultsChanged();
    setStatus(QStringLiteral("正在编译当前代码…"));

    m_compiler.setCompilerPath(compilerPath);
    // The sample executable must find the MinGW runtime DLLs even when the
    // deployment is launched with a minimal system PATH.  This mirrors what
    // AppController does for the normal Run action.
    m_runner.setRuntimeBinDirectory(QFileInfo(compilerPath).absolutePath());
    CompileRequest request;
    request.workingDirectory = m_session->path();
    request.sourceFileName = QStringLiteral("main.cpp");
    request.outputFilePath = m_session->filePath(QStringLiteral("main.exe"));
    if (!sourcePath.isEmpty()) {
        const QFileInfo info(sourcePath);
        if (info.exists())
            request.extraArguments.append(QStringLiteral("-I%1").arg(info.absolutePath()));
    }
    if (!m_compiler.compile(request)) {
        failRun(QStringLiteral("无法启动编译：已有编译进程正在运行。"));
        return false;
    }
    return true;
}

QString SampleJudge::normalizeOutput(const QString &output)
{
    QString normalized = output;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    normalized.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    while (normalized.endsWith(QLatin1Char('\n')))
        normalized.chop(1);
    return normalized;
}

QVariantMap SampleJudge::resultAt(int index) const
{
    if (index < 0 || index >= m_results.size())
        return {};
    return m_results.at(index).toMap();
}

void SampleJudge::cancel()
{
    if (!m_running)
        return;
    m_sampleTimer.stop();
    // A runner's finished callback must not append a bogus sample result after
    // cancellation.
    m_sampleActive = false;
    if (m_runner.isRunning())
        m_runner.stop();
    m_compiler.cancel();
    setRunning(false);
    setStatus(QStringLiteral("本地评测已取消。"));
    emit finished();
}

void SampleJudge::reset()
{
    if (m_running)
        cancel();
    m_sampleTimer.stop();
    m_sampleActive = false;
    m_sampleClock.invalidate();
    m_results.clear();
    m_total = 0;
    m_passed = 0;
    m_current = 0;
    m_actualOutput.clear();
    m_errorOutput.clear();
    m_compileError.clear();
    m_compileFailed = false;
    m_executable.clear();
    m_samples.clear();
    m_compileOutput.clear();
    m_source.clear();
    m_sourcePath.clear();
    setStatus(QString());
    emit resultsChanged();
}

void SampleJudge::setRunning(bool running)
{
    if (m_running == running)
        return;
    m_running = running;
    emit runningChanged();
}

void SampleJudge::setStatus(const QString &status)
{
    if (m_status == status)
        return;
    m_status = status;
    emit statusChanged();
}

void SampleJudge::failRun(const QString &message)
{
    m_compileFailed = true;
    m_compileError = message;
    appendResult(QStringLiteral("CompileError"), message);
    setRunning(false);
    setStatus(QStringLiteral("编译失败：%1").arg(message));
    emit finished();
}

void SampleJudge::handleCompileFinished(bool success, quint64 revision, const QString &executablePath,
                                        const QString &summary, int elapsedMs)
{
    Q_UNUSED(revision);
    Q_UNUSED(elapsedMs);
    if (!m_running)
        return;
    if (!success) {
        const QString output = m_compileOutput.join(QString());
        failRun(output.trimmed().isEmpty() ? summary : output.trimmed());
        return;
    }
    m_executable = executablePath;
    if (m_executable.isEmpty()) {
        failRun(QStringLiteral("编译器没有生成可执行文件。"));
        return;
    }
    startNextSample();
}

void SampleJudge::startNextSample()
{
    if (!m_running)
        return;
    if (m_current >= m_total) {
        setRunning(false);
        setStatus(QStringLiteral("本地样例完成：%1 / %2 通过。").arg(m_passed).arg(m_total));
        emit finished();
        return;
    }

    const QVariantMap sample = m_samples.at(m_current).toMap();
    m_sampleInput = sample.value(QStringLiteral("input")).toString();
    m_expectedOutput = sample.value(QStringLiteral("expectedOutput")).toString();
    m_customSample = sample.value(QStringLiteral("custom")).toBool();
    m_actualOutput.clear();
    m_errorOutput.clear();
    m_sampleExitCode = 0;
    m_sampleTimedOut = false;
    m_sampleActive = true;
    m_sampleClock.restart();
    m_sampleTimer.start(m_timeoutMs);
    setStatus(QStringLiteral("正在运行样例 %1 / %2 …").arg(m_current + 1).arg(m_total));

    if (!m_runner.start(m_executable, {}, workingDirectory())) {
        if (m_sampleActive) {
            m_sampleTimer.stop();
            finishSample(QStringLiteral("RuntimeError"),
                         m_runner.detail().isEmpty() ? QStringLiteral("程序启动失败。")
                                                     : m_runner.detail());
        }
    }
}

QString SampleJudge::workingDirectory() const
{
    if (!m_sourcePath.isEmpty()) {
        const QFileInfo info(m_sourcePath);
        if (info.exists())
            return info.absolutePath();
    }
    if (m_session)
        return m_session->filePath(QStringLiteral("work"));
    return QDir::tempPath();
}

void SampleJudge::finishSample(const QString &status, const QString &message, int exitCode)
{
    if (!m_sampleActive)
        return;
    m_sampleActive = false;
    m_sampleTimer.stop();
    m_sampleExitCode = exitCode;
    appendResult(status, message);
    ++m_current;
    QTimer::singleShot(0, this, [this] { startNextSample(); });
}

void SampleJudge::appendResult(const QString &status, const QString &message)
{
    QVariantMap result;
    result.insert(QStringLiteral("index"), m_current);
    result.insert(QStringLiteral("status"), status);
    result.insert(QStringLiteral("input"), m_sampleInput);
    result.insert(QStringLiteral("expectedOutput"), m_expectedOutput);
    result.insert(QStringLiteral("custom"), m_customSample);
    result.insert(QStringLiteral("actualOutput"), m_actualOutput);
    result.insert(QStringLiteral("stderr"), m_errorOutput);
    result.insert(QStringLiteral("timeMs"), m_sampleClock.isValid()
                      ? static_cast<qint64>(m_sampleClock.elapsed()) : 0);
    result.insert(QStringLiteral("exitCode"), m_sampleExitCode);
    result.insert(QStringLiteral("message"), message);
    m_results.append(result);
    if (status == QStringLiteral("Passed"))
        ++m_passed;
    emit resultsChanged();
}
