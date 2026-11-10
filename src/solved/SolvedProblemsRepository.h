#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

struct SolvedProblemRecord
{
    QString ojCode;
    QString problemId;
    int difficulty = -1; // -1 = unknown / not recorded
    QDateTime acceptedAt;
};

// Account-scoped in-memory model of KIDE's solved-problem relations.  Network
// transfer and pending-queue persistence live in KideAccountController; this
// object is intentionally a pure, QML-readable data store.
class SolvedProblemsRepository : public QObject
{
    Q_OBJECT

    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(bool syncing READ syncing NOTIFY syncingChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit SolvedProblemsRepository(QObject *parent = nullptr);

    int count() const { return m_items.size(); }
    bool syncing() const { return m_syncing; }
    bool ready() const { return m_ready; }
    QString lastError() const { return m_lastError; }

    Q_INVOKABLE bool isSolved(const QString &ojCode, const QString &problemId) const;
    Q_INVOKABLE int difficulty(const QString &ojCode, const QString &problemId) const;
    Q_INVOKABLE QDateTime acceptedAt(const QString &ojCode,
                                     const QString &problemId) const;
    Q_INVOKABLE int countForOJ(const QString &ojCode) const;
    Q_INVOKABLE QStringList problemIdsForOJ(const QString &ojCode) const;
    Q_INVOKABLE QVariantList all() const;

    // Centralised OJ difficulty presentation.  Data stays numeric in the
    // database; future OJs must provide their own mapper instead of reusing
    // Luogu's 0..8 scale.
    Q_INVOKABLE QString difficultyLabel(const QString &ojCode, int value) const;
    Q_INVOKABLE QString difficultyColor(const QString &ojCode, int value) const;

    void clear();
    void beginSync();
    void finishSync();
    void failSync(const QString &message);
    void upsert(const SolvedProblemRecord &record);

signals:
    void changed();
    void syncingChanged();
    void readyChanged();
    void lastErrorChanged();
    void problemAdded(const QString &ojCode, const QString &problemId);

private:
    static QString keyFor(const QString &ojCode, const QString &problemId);
    QHash<QString, SolvedProblemRecord> m_items;
    bool m_syncing = false;
    bool m_ready = false;
    QString m_lastError;
};
