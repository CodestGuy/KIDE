#include "ac/AcStarAssetManager.h"

#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QImageReader>
#include <QRegularExpression>
#include <QUrl>
#include <algorithm>
#include <random>

namespace {
const QStringList kColors = {
    QStringLiteral("gray"), QStringLiteral("red"), QStringLiteral("orange"),
    QStringLiteral("yellow"), QStringLiteral("green"), QStringLiteral("cyan"),
    QStringLiteral("blue"), QStringLiteral("purple"), QStringLiteral("black")
};

const QRegularExpression &starNamePattern()
{
    static const QRegularExpression re(
        QStringLiteral("^(gray|red|orange|yellow|green|cyan|blue|purple|black)"
                       "_star_[0-9]+\\.png$"),
        QRegularExpression::CaseInsensitiveOption);
    return re;
}

bool isUsablePng(const QString &path)
{
    QImageReader reader(path);
    reader.setDecideFormatFromContent(true);
    if (!reader.canRead())
        return false;
    const QSize size = reader.size();
    return size.isValid() && size.width() >= 64 && size.height() >= 64;
}
}

AcStarAssetManager::AcStarAssetManager(QObject *parent)
    : QObject(parent)
    , m_rng(std::random_device{}())
{
    m_rootPath = QDir(QCoreApplication::applicationDirPath())
        .filePath(QStringLiteral("assets/paperstars"));
}

void AcStarAssetManager::setRootPathForTesting(const QString &path)
{
    m_rootPath = path;
    clear();
    ensureLoaded();
}

void AcStarAssetManager::setRandomSeed(quint32 seed)
{
    m_rng.seed(seed);
    m_bags.clear();
    m_lastPick.clear();
}

QString AcStarAssetManager::colorForDifficultyValue(int difficulty)
{
    // Luogu difficulty: 1 red ... 7 purple, 8 black; 0/unknown gray.
    switch (difficulty) {
    case 1: return QStringLiteral("red");
    case 2: return QStringLiteral("orange");
    case 3: return QStringLiteral("yellow");
    case 4: return QStringLiteral("green");
    case 5: return QStringLiteral("cyan");
    case 6: return QStringLiteral("blue");
    case 7: return QStringLiteral("purple");
    case 8: return QStringLiteral("black");
    default: return QStringLiteral("gray");
    }
}

QString AcStarAssetManager::colorForDifficulty(int difficulty) const
{
    return colorForDifficultyValue(difficulty);
}

void AcStarAssetManager::clear()
{
    m_files.clear();
    m_bags.clear();
    m_lastPick.clear();
    m_totalStars = 0;
    m_lastError.clear();
    m_loaded = false;
    emit changed();
}

void AcStarAssetManager::reload()
{
    clear();
    ensureLoaded();
}

void AcStarAssetManager::ensureLoaded()
{
    if (!m_loaded)
        scan();
}

void AcStarAssetManager::scan()
{
    QElapsedTimer timer;
    timer.start();
    m_files.clear();
    m_bags.clear();
    m_lastPick.clear();
    m_totalStars = 0;
    m_lastError.clear();

    const QDir root(m_rootPath);
    if (!root.exists()) {
        m_loaded = true;
        m_lastError = QStringLiteral("paper-star asset directory not found");
        emit changed();
        return;
    }

    int skipped = 0;
    for (const QString &color : kColors) {
        QStringList valid;
        const QDir dir(root.filePath(color));
        if (!dir.exists())
            continue;
        const QFileInfoList entries = dir.entryInfoList(
            {QStringLiteral("*.png")}, QDir::Files, QDir::Name);
        for (const QFileInfo &fi : entries) {
            if (!starNamePattern().match(fi.fileName()).hasMatch()) {
                ++skipped;
                continue;
            }
            if (!isUsablePng(fi.absoluteFilePath())) {
                ++skipped;
                continue;
            }
            valid.append(fi.absoluteFilePath());
        }
        if (!valid.isEmpty())
            m_files.insert(color, valid);
        m_totalStars += valid.size();
    }

    m_loaded = true;
    if (m_totalStars == 0) {
        m_lastError = QStringLiteral("no valid paper-star assets found");
    } else if (skipped > 0) {
        m_lastError = QStringLiteral("ignored %1 invalid asset(s)").arg(skipped);
    }
    qInfo("paper-star library: %d valid asset(s) in %lld ms",
          m_totalStars, static_cast<long long>(timer.elapsed()));
    emit changed();
}

void AcStarAssetManager::refillBag(const QString &color)
{
    const QStringList &files = m_files.value(color);
    QVector<int> bag;
    bag.reserve(files.size());
    for (int i = 0; i < files.size(); ++i)
        bag.append(i);
    std::shuffle(bag.begin(), bag.end(), m_rng);
    // The bag is consumed from the back.  Avoid repeating the last texture
    // across a bag boundary.
    const int last = m_lastPick.value(color, -1);
    if (bag.size() > 1 && bag.last() == last)
        std::swap(bag[bag.size() - 1], bag[0]);
    m_bags.insert(color, bag);
}

QString AcStarAssetManager::nextStar(int difficulty)
{
    ensureLoaded();
    const QString color = colorForDifficultyValue(difficulty);
    const QStringList &files = m_files.value(color);
    if (files.isEmpty())
        return QString();

    if (!m_bags.contains(color) || m_bags.value(color).isEmpty())
        refillBag(color);
    // refillBag may replace the hash node; fetch the current vector.
    QVector<int> &current = m_bags[color];    if (current.isEmpty())
        return QString();
    const int index = current.takeLast();
    m_lastPick.insert(color, index);
    return QUrl::fromLocalFile(files.at(index)).toString(QUrl::FullyEncoded);
}

int AcStarAssetManager::countForDifficulty(int difficulty)
{
    ensureLoaded();
    const QString color = colorForDifficultyValue(difficulty);
    return m_files.value(color).size();
}
