#pragma once

#include "compiler/CompilerManager.h"
#include "runner/ProcessRunner.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTemporaryDir>
#include <QTimer>
#include <QVariantList>

#include <memory>

// Compiles the current editor source with the same CompilerManager used by the
// IDE and runs every public sample in its own ProcessRunner session.  It never
// fabricates a timing/memory value and never reuses an executable from older
// source.
class SampleJudge : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool running READ isRunning NOTIFY runningChanged)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    Q_PROPERTY(QVariantList results READ results NOTIFY resultsChanged)
    Q_PROPERTY(int passedCount READ passedCount NOTIFY resultsChanged)
    Q_PROPERTY(int totalCount READ totalCount NOTIFY resultsChanged)

public:
    explicit SampleJudge(QObject *parent = nullptr);
    ~SampleJudge() override;

    Q_INVOKABLE bool runAll(const QString &source, const QVariantList &samples,
                            const QString &sourcePath, const QString &compilerPath,
                            int timeoutMs = 10000);
    Q_INVOKABLE QVariantMap resultAt(int index) const;
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void reset();

    bool isRunning() const { return m_running; }
    QString status() const { return m_status; }
    QVariantList results() const { return m_results; }
    int passedCount() const { return m_passed; }
    int totalCount() const { return m_total; }

    static QString normalizeOutput(const QString &output);

signals:
    void runningChanged();
    void statusChanged();
    void resultsChanged();
    void finished();

private:
    void setRunning(bool running);
    void setStatus(const QString &status);
    void failRun(const QString &message);
    void handleCompileFinished(bool success, quint64 revision, const QString &executablePath,
                               const QString &summary, int elapsedMs);
    void startNextSample();
    void finishSample(const QString &status, const QString &message, int exitCode = 0);
    void appendResult(const QString &status, const QString &message);
    QString workingDirectory() const;

    CompilerManager m_compiler;
    ProcessRunner m_runner;
    QTimer m_sampleTimer;
    QElapsedTimer m_sampleClock;
    std::unique_ptr<QTemporaryDir> m_session;
    QVariantList m_samples;
    QVariantList m_results;
    QStringList m_compileOutput;
    QString m_source;
    QString m_sourcePath;
    QString m_executable;
    QString m_compileError;
    QString m_actualOutput;
    QString m_errorOutput;
    QString m_status;
    QString m_expectedOutput;
    QString m_sampleInput;
    int m_total = 0;
    int m_passed = 0;
    int m_current = 0;
    int m_timeoutMs = 10000;
    int m_sampleExitCode = 0;
    bool m_running = false;
    bool m_sampleActive = false;
    bool m_sampleTimedOut = false;
    bool m_customSample = false;
    bool m_compileFailed = false;
};
