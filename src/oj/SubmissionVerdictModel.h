#pragma once

#include <QObject>
#include <QString>
#include <QTimer>

// UI-facing state for the inline submit button.  The WebView2 submission
// controller remains the source of truth for phase, record id and verdict;
// this model only projects that state into safe, context-checked button text.
class SubmissionVerdictModel : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString label READ label NOTIFY changed)
    Q_PROPERTY(QString backgroundColor READ backgroundColor NOTIFY changed)
    Q_PROPERTY(QString foregroundColor READ foregroundColor NOTIFY changed)
    Q_PROPERTY(bool clickEnabled READ clickEnabled NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString state READ state NOTIFY changed)

public:
    explicit SubmissionVerdictModel(QObject *parent = nullptr);

    QString label() const { return m_label; }
    QString backgroundColor() const { return m_background; }
    QString foregroundColor() const { return m_foreground; }
    bool clickEnabled() const { return m_clickEnabled; }
    bool busy() const { return m_busy; }
    QString state() const { return m_stateName; }

    Q_INVOKABLE bool begin(const QString &problemId, const QString &platformId);
    Q_INVOKABLE void observe(const QString &phase, const QString &status,
                             const QString &message,
                             const QString &submissionProblem,
                             const QString &currentProblem,
                             const QString &currentPlatform,
                             bool autoActive);
    Q_INVOKABLE void reset();

    // Kept short in tests so the 2.5 s product behaviour can be checked
    // without a slow test run.
    void setResetDelayMs(int delayMs);

signals:
    void changed();
    void errorReported(const QString &message);

private:
    enum class State {
        Idle,
        Submitting,
        Judging,
        Accepted,
        Verdict
    };

    void setSubmitting();
    void setJudging();
    void showVerdict(const QString &label, const QString &background,
                     const QString &foreground);
    void showError(const QString &phase);
    void showAccepted();
    void applyOutputs(const QString &label, const QString &background,
                      const QString &foreground, const QString &state,
                      bool clickEnabled, bool busy);
    void resetInternal();
    static bool activePhase(const QString &phase);
    static bool errorPhase(const QString &phase);
    static bool ongoingStatus(const QString &status);

    QTimer m_resetTimer;
    QTimer m_beginTimer;
    int m_generation = 0;
    State m_state = State::Idle;
    QString m_stateName = QStringLiteral("idle");
    QString m_label = QStringLiteral("递交");
    QString m_background = QStringLiteral("transparent");
    QString m_foreground = QStringLiteral("transparent");
    QString m_problemId;
    QString m_platformId;
    bool m_clickEnabled = true;
    bool m_busy = false;
};
