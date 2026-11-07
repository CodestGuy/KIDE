#pragma once

#include "utility/Utf8StreamDecoder.h"

#include <QElapsedTimer>
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>

struct CompileRequest
{
    QString workingDirectory;   // directory containing the source snapshot
    QString sourceFileName;     // relative to workingDirectory, keeps diagnostics short
    QString outputFilePath;     // absolute path of the executable to produce
    QStringList extraArguments; // e.g. -I<directory>
    quint64 documentRevision = 0;
};

// Asynchronous g++ driver.  It never blocks the GUI thread and owns exactly one
// compiler process at a time.
class CompilerManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(State state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString compilerPath READ compilerPath WRITE setCompilerPath NOTIFY compilerPathChanged)
    Q_PROPERTY(int elapsedMs READ elapsedMs NOTIFY stateChanged)

public:
    enum State { Idle, Compiling, Success, Failed, Canceled };
    Q_ENUM(State)

    explicit CompilerManager(QObject *parent = nullptr);
    ~CompilerManager() override;

    void setCompilerPath(const QString &path);
    QString compilerPath() const { return m_compilerPath; }

    State state() const { return m_state; }
    bool isBusy() const { return m_state == Compiling; }
    int elapsedMs() const { return m_elapsedMs; }

    // Returns false when a compilation is already in progress.
    bool compile(const CompileRequest &request);
    void cancel();
    void shutdown(int timeoutMs = 2000);

signals:
    void stateChanged();
    void compilerPathChanged();
    void compileStarted(const QString &commandLine);
    void outputReceived(const QString &text);
    void finished(bool success, quint64 revision, const QString &executablePath,
                  const QString &summary, int elapsedMs);

private:
    void handleFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void handleProcessError(QProcess::ProcessError error);
    void reportStartupFailure(const QString &message);
    QString describeCommand(const CompileRequest &request) const;
    void setState(State state);

    QProcess *m_process = nullptr;
    QTimer m_timeoutTimer;
    Utf8StreamDecoder m_decoder;
    CompileRequest m_request;
    QElapsedTimer m_elapsed;
    QString m_compilerPath;
    State m_state = Idle;
    int m_elapsedMs = 0;
    bool m_cancelRequested = false;
    bool m_timeoutTriggered = false;
    bool m_failureReported = false;
};
