#include "compiler/CompilerManager.h"

#include "compiler/CompileSettings.h"
#include "utility/ProcessPlatform.h"

#include <QDir>
#include <QFileInfo>
#include <QProcessEnvironment>
#include <QTimer>

#include <utility>

namespace {
constexpr int kCompileTimeoutMs = 120000;

QString quoted(const QString &argument)
{
    if (argument.isEmpty() || argument.contains(QLatin1Char(' ')) || argument.contains(QLatin1Char('\t')))
        return QLatin1Char('"') + argument + QLatin1Char('"');
    return argument;
}
}

CompilerManager::CompilerManager(QObject *parent)
    : QObject(parent)
    , m_process(new QProcess(this))
    , m_timeoutTimer(this)
{
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    ProcessPlatform::configureBackgroundProcess(m_process);

    m_timeoutTimer.setSingleShot(true);
    m_timeoutTimer.setInterval(kCompileTimeoutMs);
    connect(&m_timeoutTimer, &QTimer::timeout, this, [this] {
        if (m_state != Compiling)
            return;
        m_timeoutTriggered = true;
        m_process->kill();
    });

    connect(m_process, &QProcess::readyReadStandardOutput, this, [this] {
        const QString text = m_decoder.decode(m_process->readAllStandardOutput());
        if (!text.isEmpty())
            emit outputReceived(text);
    });

    connect(m_process, &QProcess::finished, this, &CompilerManager::handleFinished);
    connect(m_process, &QProcess::errorOccurred, this, &CompilerManager::handleProcessError);
}

CompilerManager::~CompilerManager()
{
    if (m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(2000);
    }
}

void CompilerManager::setCompilerPath(const QString &path)
{
    if (m_compilerPath == path)
        return;
    m_compilerPath = path;
    emit compilerPathChanged();
}

void CompilerManager::setState(State state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged();
}

QString CompilerManager::describeCommand(const CompileRequest &request) const
{
    QStringList parts;
    parts.reserve(4 + CompileSettings::arguments().size() + request.extraArguments.size());
    parts << m_compilerPath;
    parts << request.sourceFileName;
    parts << QStringLiteral("-o") << request.outputFilePath;
    parts << CompileSettings::arguments();
    parts << request.extraArguments;

    QString result;
    for (const QString &part : std::as_const(parts)) {
        if (!result.isEmpty())
            result += QLatin1Char(' ');
        result += quoted(part);
    }
    return result;
}

bool CompilerManager::compile(const CompileRequest &request)
{
    if (isBusy())
        return false;

    m_request = request;
    m_cancelRequested = false;
    m_timeoutTriggered = false;
    m_failureReported = false;
    m_elapsedMs = 0;
    m_decoder.reset();
    setState(Compiling);
    m_elapsed.start();

    if (m_compilerPath.isEmpty() || !QFileInfo(m_compilerPath).isExecutable()) {
        reportStartupFailure(QStringLiteral("未找到可执行的编译器：%1")
                                 .arg(m_compilerPath.isEmpty() ? QStringLiteral("(未配置)")
                                                               : m_compilerPath));
        return true;
    }
    if (!QFileInfo(request.workingDirectory).isDir()) {
        reportStartupFailure(QStringLiteral("编译工作目录不存在：%1").arg(request.workingDirectory));
        return true;
    }
    if (!QFileInfo(QDir(request.workingDirectory).filePath(request.sourceFileName)).isFile()) {
        reportStartupFailure(QStringLiteral("待编译的源文件不存在：%1").arg(request.sourceFileName));
        return true;
    }

    QStringList arguments;
    arguments << request.sourceFileName;
    arguments << QStringLiteral("-o") << QDir::toNativeSeparators(request.outputFilePath);
    arguments << CompileSettings::arguments();
    arguments << request.extraArguments;

    m_process->setWorkingDirectory(request.workingDirectory);
    ProcessPlatform::prependToProcessPath(m_process, QFileInfo(m_compilerPath).absolutePath());
    // g++ writes its intermediate files (cc1plus temp, response files) to
    // TMP/TEMP.  A low-integrity process cannot write the user's %TEMP%, so
    // point the compiler at a writable directory next to the build output.
    {
        // Preserve the compiler directory that ProcessPlatform just prepended
        // to PATH; recreating the environment from systemEnvironment() would
        // discard it.  cc1plus/as/ld and the resulting executable need that
        // directory for the MinGW runtime.
        QProcessEnvironment env = m_process->processEnvironment();
        if (env.isEmpty())
            env = QProcessEnvironment::systemEnvironment();
        const QString scratch = request.workingDirectory + QStringLiteral("/.tmp");
        if (QDir().mkpath(scratch)) {
            env.insert(QStringLiteral("TMP"), scratch);
            env.insert(QStringLiteral("TEMP"), scratch);
        }
        m_process->setProcessEnvironment(env);
    }
    emit compileStarted(describeCommand(request));
    m_process->start(m_compilerPath, arguments);
    m_timeoutTimer.start();
    return true;
}

void CompilerManager::cancel()
{
    if (!isBusy())
        return;
    m_cancelRequested = true;
    m_timeoutTimer.stop();
    if (m_process->state() != QProcess::NotRunning)
        m_process->kill();
}

void CompilerManager::shutdown(int timeoutMs)
{
    m_timeoutTimer.stop();
    if (m_process->state() == QProcess::NotRunning)
        return;
    m_process->kill();
    m_process->waitForFinished(timeoutMs);
}

void CompilerManager::handleProcessError(QProcess::ProcessError error)
{
    if (error != QProcess::FailedToStart || m_failureReported)
        return;

    m_failureReported = true;
    m_timeoutTimer.stop();
    m_elapsedMs = static_cast<int>(m_elapsed.elapsed());
    setState(Failed);
    const QString message = QStringLiteral("无法启动编译器进程：%1").arg(m_process->errorString());
    emit outputReceived(message + QLatin1Char('\n'));
    emit finished(false, m_request.documentRevision, QString(), message, m_elapsedMs);
}

void CompilerManager::reportStartupFailure(const QString &message)
{
    m_failureReported = true;
    m_timeoutTimer.stop();
    m_elapsedMs = static_cast<int>(m_elapsed.elapsed());
    setState(Failed);
    emit outputReceived(message + QLatin1Char('\n'));
    emit finished(false, m_request.documentRevision, QString(), message, m_elapsedMs);
}

void CompilerManager::handleFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    if (m_failureReported)
        return;
    m_failureReported = true;
    m_timeoutTimer.stop();
    m_elapsedMs = static_cast<int>(m_elapsed.elapsed());

    const QString trailing = m_decoder.decode(m_process->readAllStandardOutput());
    if (!trailing.isEmpty())
        emit outputReceived(trailing);

    if (m_cancelRequested) {
        setState(Canceled);
        emit finished(false, m_request.documentRevision, QString(),
                      QStringLiteral("编译已取消。"), m_elapsedMs);
        return;
    }

    if (m_timeoutTriggered) {
        setState(Failed);
        emit finished(false, m_request.documentRevision, QString(),
                      QStringLiteral("编译超时（超过 %1 秒），已终止编译器。")
                          .arg(kCompileTimeoutMs / 1000),
                      m_elapsedMs);
        return;
    }

    if (exitStatus != QProcess::NormalExit) {
        setState(Failed);
        emit finished(false, m_request.documentRevision, QString(),
                      QStringLiteral("编译器进程异常终止。"), m_elapsedMs);
        return;
    }

    if (exitCode != 0) {
        setState(Failed);
        emit finished(false, m_request.documentRevision, QString(),
                      QStringLiteral("编译失败（编译器退出代码 %1）。").arg(exitCode),
                      m_elapsedMs);
        return;
    }

    const QFileInfo outputInfo(m_request.outputFilePath);
    if (!outputInfo.isFile() || outputInfo.size() <= 0) {
        setState(Failed);
        emit finished(false, m_request.documentRevision, QString(),
                      QStringLiteral("编译器返回成功，但没有生成可执行文件：%1")
                          .arg(m_request.outputFilePath),
                      m_elapsedMs);
        return;
    }

    setState(Success);
    emit finished(true, m_request.documentRevision, outputInfo.absoluteFilePath(),
                  QStringLiteral("编译成功。"), m_elapsedMs);
}
