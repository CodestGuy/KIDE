#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <QVariantMap>
#include <optional>

// One local practice-session snapshot plus the exact AC settlement payload.
//
// Practice session:
//   begins only after a successful problem load;
//   records each officially accepted submission record once;
//   increments for terminal non-AC failures only;
//   freezes the retry count when an AC reward begins.
//
// Settlement:
//   keeps missing values distinct from real zero;
//   accepts late record-detail updates only for the same record id;
//   never re-opens a closed reward.
class AcSettlement : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool rewardActive READ rewardActive NOTIFY dataChanged)
    Q_PROPERTY(int retryCount READ retryCount NOTIFY dataChanged)
    Q_PROPERTY(bool timeAvailable READ timeAvailable NOTIFY dataChanged)
    Q_PROPERTY(qint64 timeMs READ timeMs NOTIFY dataChanged)
    Q_PROPERTY(bool memoryAvailable READ memoryAvailable NOTIFY dataChanged)
    Q_PROPERTY(qint64 memoryKb READ memoryKb NOTIFY dataChanged)
    Q_PROPERTY(bool codeAvailable READ codeAvailable NOTIFY dataChanged)
    Q_PROPERTY(qint64 codeBytes READ codeBytes NOTIFY dataChanged)
    Q_PROPERTY(QString recordId READ recordId NOTIFY dataChanged)

public:
    explicit AcSettlement(QObject *parent = nullptr);

    bool rewardActive() const { return m_rewardActive; }
    int retryCount() const { return m_rewardRetryCount; }
    bool timeAvailable() const { return m_time.has_value(); }
    qint64 timeMs() const { return m_time.value_or(0); }
    bool memoryAvailable() const { return m_memoryKb.has_value(); }
    qint64 memoryKb() const { return m_memoryKb.value_or(0); }
    bool codeAvailable() const { return m_codeBytes.has_value(); }
    qint64 codeBytes() const { return m_codeBytes.value_or(0); }
    QString recordId() const { return m_rewardRecordId; }
    int sessionRetryCount() const { return m_retryCount; }
    bool sessionActive() const { return m_sessionActive; }

    Q_INVOKABLE void beginPractice(const QString &oj, const QString &problemId,
                                   const QString &kideUser,
                                   const QString &ojUser);
    Q_INVOKABLE void invalidatePractice();
    Q_INVOKABLE void noteAccountIdentity(const QString &kideUser,
                                          const QString &ojUser);
    Q_INVOKABLE void noteTerminalSubmission(const QString &oj,
                                            const QString &problemId,
                                            const QString &recordId,
                                            const QString &status,
                                            bool actualSubmission,
                                            const QString &kideUser,
                                            const QString &ojUser);

    // Called by LuoguBrowserDialog once, immediately before acceptedReward().
    Q_INVOKABLE bool beginReward(const QString &oj, const QString &problemId,
                                 const QString &recordId,
                                 const QString &timeText,
                                 const QString &memoryText,
                                 const QString &codeLengthText);
    Q_INVOKABLE void updateRecordDetails(const QString &recordId,
                                         const QString &timeText,
                                         const QString &memoryText,
                                         const QString &codeLengthText);
    Q_INVOKABLE void clearReward();
    Q_INVOKABLE void beginDemo();
    Q_INVOKABLE QVariantMap parseRecordMetrics(const QString &text) const;

    static bool isTerminalStatus(const QString &status);
    static bool isFailureStatus(const QString &status);
    static std::optional<qint64> parseTimeMs(const QString &text);
    static std::optional<qint64> parseMemoryKb(const QString &text);
    static std::optional<qint64> parseCodeBytes(const QString &text);

signals:
    void dataChanged();
    void practiceChanged();

private:
    void resetRewardData();
    void setTime(const std::optional<qint64> &value);
    void setMemory(const std::optional<qint64> &value);
    void setCode(const std::optional<qint64> &value);
    bool sessionMatches(const QString &oj, const QString &problemId,
                        const QString &kideUser, const QString &ojUser) const;

    QString m_sessionOj;
    QString m_sessionProblemId;
    QString m_sessionKideUser;
    QString m_sessionOjUser;
    bool m_sessionActive = false;
    int m_retryCount = 0;
    int m_sessionGeneration = 0;
    QString m_acceptedRecordId;
    QSet<QString> m_seenRecords;

    bool m_rewardActive = false;
    int m_rewardRetryCount = 0;
    QString m_rewardOj;
    QString m_rewardProblemId;
    QString m_rewardRecordId;
    std::optional<qint64> m_time;
    std::optional<qint64> m_memoryKb;
    std::optional<qint64> m_codeBytes;
};
