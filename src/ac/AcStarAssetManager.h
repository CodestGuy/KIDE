#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <random>

// Selects a random paper-star texture for the current Luogu difficulty.
//
// Assets are external files, not QRC entries:
//   <applicationDirPath>/assets/paperstars/<color>/<color>_star_<n>.png
//
// The manager only scans the nine known color folders, never recurses across
// the user's disk, and keeps the decoded image out of memory.  Selection uses
// a per-color shuffle bag so every texture gets a turn and two consecutive
// rewards do not show the same file when more than one is available.
class AcStarAssetManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString rootPath READ rootPath NOTIFY changed)
    Q_PROPERTY(QString lastError READ lastError NOTIFY changed)
    Q_PROPERTY(int totalStars READ totalStars NOTIFY changed)

public:
    explicit AcStarAssetManager(QObject *parent = nullptr);

    QString rootPath() const { return m_rootPath; }
    QString lastError() const { return m_lastError; }
    int totalStars() const { return m_totalStars; }

    // QML entry point.  Returns a file URL, or an empty string when the
    // matching folder is absent/empty.  The caller must use its built-in PNG
    // fallback in that case.
    Q_INVOKABLE QString nextStar(int difficulty);
    Q_INVOKABLE int countForDifficulty(int difficulty);
    Q_INVOKABLE QString colorForDifficulty(int difficulty) const;
    Q_INVOKABLE void reload();

    // Test/development hooks.  Not exposed as QML methods.
    void setRootPathForTesting(const QString &path);
    void setRandomSeed(quint32 seed);

    static QString colorForDifficultyValue(int difficulty);

signals:
    void changed();

private:
    void ensureLoaded();
    void scan();
    void clear();
    void refillBag(const QString &color);

    QString m_rootPath;
    QString m_lastError;
    int m_totalStars = 0;
    bool m_loaded = false;
    QHash<QString, QStringList> m_files;
    QHash<QString, QVector<int>> m_bags;
    QHash<QString, int> m_lastPick;
    std::mt19937 m_rng;
};
