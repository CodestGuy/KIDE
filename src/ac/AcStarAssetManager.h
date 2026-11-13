#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <random>

// Selects the visual for one AC reward.
//
// The reward is a single decision:
//   - 80%: permanent QRC plain star for the Luogu difficulty colour.
//   - 20%: a shuffled paper-star texture from that colour's external folder.
// If the 20% branch is selected but the folder/file is missing, the caller
// falls back to the permanent plain star.  No second probability roll occurs.
//
// External paper-star assets:
//   <applicationDirPath>/assets/paperstars/<color>/<color>_star_<n>.png
//
// The manager only scans the nine known colour folders, never recurses across
// the user's disk, and keeps the decoded image out of memory.  Selection uses
// a per-colour shuffle bag so every texture gets a turn and two consecutive
// special rewards do not show the same file when more than one is available.
class AcStarAssetManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString rootPath READ rootPath NOTIFY changed)
    Q_PROPERTY(QString lastError READ lastError NOTIFY changed)
    Q_PROPERTY(int totalStars READ totalStars NOTIFY changed)

public:
    enum class Appearance {
        Plain,
        Special
    };

    static constexpr int kSpecialRolls = 20; // rolls 0..19 are special
    static constexpr int kRollCount = 100;

    explicit AcStarAssetManager(QObject *parent = nullptr);

    QString rootPath() const { return m_rootPath; }
    QString lastError() const { return m_lastError; }
    int totalStars() const { return m_totalStars; }

    // QML entry point.  Performs exactly one 80/20 roll and returns the
    // selected special-paper file URL, or an empty string when the permanent
    // plain star should be shown (either the 80% branch or a special fallback).
    Q_INVOKABLE QString selectStar(int difficulty);

    // Permanent QRC fallback, independent of the external asset library.
    Q_INVOKABLE QString plainStar(int difficulty) const;

    // Official Luogu difficulty colour used by the plain star, e.g. #FE4C61.
    Q_INVOKABLE QString baseColor(int difficulty) const;

    Q_INVOKABLE int countForDifficulty(int difficulty);
    Q_INVOKABLE QString colorForDifficulty(int difficulty) const;
    Q_INVOKABLE void reload();

    // Deterministic decision helper used by the unit tests.  It is public but
    // not exposed to QML, and never contains a second random source.
    QString selectStarForRoll(int difficulty, int roll);

    static bool isSpecialRoll(int roll);
    static Appearance appearanceForRoll(int roll);
    static QString colorForDifficultyValue(int difficulty);
    static QString baseColorForDifficultyValue(int difficulty);

    // Test/development hooks.  Not exposed as QML methods.
    void setRootPathForTesting(const QString &path);
    void setRandomSeed(quint32 seed);

signals:
    void changed();

private:
    void ensureLoaded();
    void scan();
    void clear();
    void refillBag(const QString &color);
    QString takeSpecialStar(const QString &color);

    QString m_rootPath;
    QString m_lastError;
    int m_totalStars = 0;
    bool m_loaded = false;
    QHash<QString, QStringList> m_files;
    QHash<QString, QVector<int>> m_bags;
    QHash<QString, int> m_lastPick;
    std::mt19937 m_rng;
};
