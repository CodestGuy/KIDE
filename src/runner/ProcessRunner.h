#pragma once

#include "utility/Utf8StreamDecoder.h"

#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QVector>

// Owns the single student program process.
//
// Responsibilities: start the executable, feed stdin, stream stdout/stderr in
// batches, keep memory bounded and report the real exit status.  Keyboard
// handling, console rendering and run-state presentation belong to the UI.
class ProcessRunner : public QObject
{
    Q_OBJECT
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(bool running READ isRunning NOTIFY stateChanged)
    Q_PROPERTY(int exitCode READ exitCode NOTIFY stateChanged)
    Q_PROPERTY(QString detail READ detail NOTIFY stateChanged)

public:
    enum State { Idle, Starting, Running, Finished, Failed, Stopped };
    Q_ENUM(State)

    explicit ProcessRunner(QObject *parent = nullptr);
    ~ProcessRunner() override;

    bool start(const QString &program, const QStringList &arguments,
               const QString &workingDirectory);
    bool sendInput(const QString &text, bool appendNewline = true);
    void closeInput();
    void stop();
    void shutdown(int timeoutMs = 2000);
    void setRuntimeBinDirectory(const QString &directory);

    State state() const { return m_state; }
    bool isRunning() const { return m_state == Starting || m_state == Running; }
    int exitCode() const { return m_exitCode; }
    QString detail() const { return m_detail; }
    QString programPath() const { return m_programPath; }

signals:
    void stateChanged();
    void started();
    void outputReceived(const QString &text, bool isError);
    void inputRejected(const QString &reason);
    void startFailed(const QString &detail);
    void finished(int exitCode, QProcess::ExitStatus exitStatus, const QString &detail);

private:
    struct OutputChunk
    {
        QString text;
        bool isError = false;
    };

    void setState(State state);
    void enqueue(const QString &text, bool isError);
    void queueTruncationNotice();
    void flushOutput();
    void readChannel(bool errorChannel);
    void handleFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void handleProcessError(QProcess::ProcessError error);
    void setDetail(const QString &detail);

    QProcess *m_process = nullptr;
    QTimer m_flushTimer;
    QTimer m_killTimer;
    Utf8StreamDecoder m_stdoutDecoder;
    Utf8StreamDecoder m_stderrDecoder;
    QVector<OutputChunk> m_pending;
    State m_state = Idle;
    QString m_detail;
    QString m_programPath;
    QString m_runtimeBinDirectory;
    int m_exitCode = 0;
    qsizetype m_totalChars = 0;
    bool m_stopRequested = false;
    bool m_failureReported = false;
    bool m_truncationNoticeQueued = false;
};
