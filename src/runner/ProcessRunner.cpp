#include "runner/ProcessRunner.h"

#include "utility/ProcessPlatform.h"

#include <QFileInfo>

#include <utility>

namespace {
// The console keeps at most this many characters per run; the QML side also
// applies its own display cap.  Dropping old output is preferable to letting a
// runaway program exhaust memory.
constexpr qsizetype kMaxOutputChars = 4 * 1024 * 1024;
constexpr int kFlushIntervalMs = 40;
constexpr int kTerminateGraceMs = 1200;
}

ProcessRunner::ProcessRunner(QObject *parent)
    : QObject(parent)
    , m_process(new QProcess(this))
    , m_flushTimer(this)
    , m_killTimer(this)
{
    m_process->setProcessChannelMode(QProcess::SeparateChannels);
    ProcessPlatform::configureBackgroundProcess(m_process);

    m_flushTimer.setSingleShot(true);
    m_flushTimer.setInterval(kFlushIntervalMs);
    connect(&m_flushTimer, &QTimer::timeout, this, &ProcessRunner::flushOutput);

    m_killTimer.setSingleShot(true);
    m_killTimer.setInterval(kTerminateGraceMs);
    connect(&m_killTimer, &QTimer::timeout, this, [this] {
        if (m_process->state() != QProcess::NotRunning)
            m_process->kill();
    });

    connect(m_process, &QProcess::readyReadStandardOutput, this, [this] { readChannel(false); });
    connect(m_process, &QProcess::readyReadStandardError, this, [this] { readChannel(true); });
    connect(m_process, &QProcess::started, this, [this] {
        if (m_state != Starting)
            return;
        setDetail(QStringLiteral("运行中"));
        setState(Running);
        emit started();
    });
    connect(m_process, &QProcess::finished, this, &ProcessRunner::handleFinished);
    connect(m_process, &QProcess::errorOccurred, this, &ProcessRunner::handleProcessError);
}

ProcessRunner::~ProcessRunner()
{
    if (m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(2000);
    }
}

void ProcessRunner::setState(State state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged();
}

void ProcessRunner::setDetail(const QString &detail)
{
    if (m_detail == detail)
        return;
    m_detail = detail;
    emit stateChanged();
}

void ProcessRunner::readChannel(bool errorChannel)
{
    const QByteArray bytes = errorChannel ? m_process->readAllStandardError()
                                          : m_process->readAllStandardOutput();
    if (bytes.isEmpty())
        return;

    Utf8StreamDecoder &decoder = errorChannel ? m_stderrDecoder : m_stdoutDecoder;
    const QString text = decoder.decode(bytes);
    if (!text.isEmpty())
        enqueue(text, errorChannel);
}

void ProcessRunner::queueTruncationNotice()
{
    if (m_truncationNoticeQueued)
        return;
    m_truncationNoticeQueued = true;
    m_pending.append({QStringLiteral(
                          "\n[提示] 程序输出已超过 4 MiB，后续输出已被丢弃。\n"),
                      true});
    if (!m_flushTimer.isActive())
        m_flushTimer.start();
}

void ProcessRunner::enqueue(const QString &text, bool isError)
{
    if (text.isEmpty())
        return;

    if (m_totalChars >= kMaxOutputChars) {
        queueTruncationNotice();
        return;
    }

    const qsizetype remaining = kMaxOutputChars - m_totalChars;
    const bool truncated = text.size() > remaining;
    const QString clipped = truncated ? text.left(remaining) : text;
    m_totalChars += clipped.size();
    m_pending.append({clipped, isError});
    if (!m_flushTimer.isActive())
        m_flushTimer.start();

    // A single large read can cross the limit; make sure the user is told even
    // when no further readyRead arrives.
    if (truncated)
        queueTruncationNotice();
}

void ProcessRunner::flushOutput()
{
    m_flushTimer.stop();
    if (m_pending.isEmpty())
        return;

    const QVector<OutputChunk> chunks = std::move(m_pending);
    m_pending.clear();
    for (const OutputChunk &chunk : chunks)
        emit outputReceived(chunk.text, chunk.isError);
}

bool ProcessRunner::start(const QString &program, const QStringList &arguments,
                          const QString &workingDirectory)
{
    if (isRunning())
        return false;

    if (!QFileInfo(program).isExecutable()) {
        setDetail(QStringLiteral("可执行文件不存在：%1").arg(program));
        setState(Failed);
        emit startFailed(m_detail);
        return false;
    }

    m_pending.clear();
    m_flushTimer.stop();
    m_killTimer.stop();
    m_stdoutDecoder.reset();
    m_stderrDecoder.reset();
    m_totalChars = 0;
    m_stopRequested = false;
    m_failureReported = false;
    m_truncationNoticeQueued = false;
    m_exitCode = 0;
    m_programPath = program;
    m_detail = QStringLiteral("正在启动…");

    m_process->setWorkingDirectory(workingDirectory);
    ProcessPlatform::prependToProcessPath(m_process, m_runtimeBinDirectory);
    setState(Starting);
    m_process->start(program, arguments);
    return true;
}

void ProcessRunner::setRuntimeBinDirectory(const QString &directory)
{
    m_runtimeBinDirectory = directory;
}

bool ProcessRunner::sendInput(const QString &text, bool appendNewline)
{
    if (!isRunning()) {
        emit inputRejected(QStringLiteral("程序未运行，无法发送输入。"));
        return false;
    }

    QByteArray data = text.toUtf8();
    if (appendNewline)
        data.append('\n');
    const qint64 written = m_process->write(data);
    if (written < 0) {
        emit inputRejected(QStringLiteral("写入程序标准输入失败：%1").arg(m_process->errorString()));
        return false;
    }
    return true;
}

void ProcessRunner::closeInput()
{
    if (m_process && m_process->isOpen())
        m_process->closeWriteChannel();
}

void ProcessRunner::stop()
{
    if (!isRunning()) {
        emit inputRejected(QStringLiteral("当前没有正在运行的程序。"));
        return;
    }

    m_stopRequested = true;
    setDetail(QStringLiteral("正在停止…"));
    m_process->terminate();
    if (m_process->state() != QProcess::NotRunning)
        m_killTimer.start();
}

void ProcessRunner::handleProcessError(QProcess::ProcessError error)
{
    if (error != QProcess::FailedToStart || m_failureReported)
        return;

    m_failureReported = true;
    m_killTimer.stop();
    setDetail(QStringLiteral("程序启动失败：%1").arg(m_process->errorString()));
    setState(Failed);
    emit startFailed(m_detail);
}

void ProcessRunner::handleFinished(int exitCode, QProcess::ExitStatus exitStatus)
{
    if (m_failureReported)
        return;
    m_failureReported = true;
    m_killTimer.stop();

    // Drain whatever Qt has buffered before reporting the final state.
    readChannel(false);
    readChannel(true);
    flushOutput();
    m_exitCode = exitCode;

    if (m_stopRequested) {
        setDetail(QStringLiteral("程序已被用户停止。"));
        setState(Stopped);
    } else if (exitStatus == QProcess::CrashExit
               || ProcessPlatform::isAbnormalExitCode(exitCode)) {
        setDetail(QStringLiteral("程序异常退出（退出代码 %1）。").arg(exitCode));
        setState(Failed);
    } else {
        setDetail(QStringLiteral("程序已结束，退出代码：%1").arg(exitCode));
        setState(Finished);
    }

    emit finished(exitCode, exitStatus, m_detail);
}

void ProcessRunner::shutdown(int timeoutMs)
{
    m_flushTimer.stop();
    m_killTimer.stop();
    if (m_process->state() == QProcess::NotRunning)
        return;

    m_process->kill();
    m_process->waitForFinished(timeoutMs);
    m_pending.clear();
}
