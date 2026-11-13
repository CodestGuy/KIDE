#include "ac/AcStarAssetManager.h"

#include "oj/LuoguDifficultyPalette.h"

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
const QStringList &starColors()
{
    static const QStringList colors = [] {
        QStringList result;
        for (const LuoguDifficultyPalette::Entry &entry
             : LuoguDifficultyPalette::kEntries)
            result.append(QString::fromLatin1(entry.color));
        return result;
    }();
    return colors;
}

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

bool AcStarAssetManager::isSpecialRoll(int roll)
{
    return roll >= 0 && roll < kSpecialRolls;
}

AcStarAssetManager::Appearance AcStarAssetManager::appearanceForRoll(int roll)
{
    return isSpecialRoll(roll) ? Appearance::Special : Appearance::Plain;
}

QString AcStarAssetManager::colorForDifficultyValue(int difficulty)
{
    return LuoguDifficultyPalette::colorName(difficulty);
}

QString AcStarAssetManager::baseColorForDifficultyValue(int difficulty)
{
    return LuoguDifficultyPalette::hex(difficulty);
}

QString AcStarAssetManager::colorForDifficulty(int difficulty) const
{
    return colorForDifficultyValue(difficulty);
}

QString AcStarAssetManager::baseColor(int difficulty) const
{
    return baseColorForDifficultyValue(difficulty);
}

QString AcStarAssetManager::plainStar(int difficulty) const
{
    // This is a QRC resource embedded in KIDE.exe, not an external asset.  The
    // fallback therefore remains available even when assets/paperstars is
    // completely absent.
    return QStringLiteral(
               "qrc:/qt/qml/KIDE/qml/components/ac/assets/plain_%1.png")
        .arg(colorForDifficultyValue(difficulty));
}

QString AcStarAssetManager::selectStar(int difficulty)
{
    ensureLoaded();
    // Deterministic visual-test hook; it is an environment variable, not a
    // user-facing control.  Normal launches always use the random roll.
    const QString forced = qEnvironmentVariable("KIDE_AC_FORCE_STAR")
        .trimmed().toLower();
    if (forced == QStringLiteral("special"))
        return selectStarForRoll(difficulty, 0);
    if (forced == QStringLiteral("plain"))
        return {};
    std::uniform_int_distribution<int> distribution(0, kRollCount - 1);
    return selectStarForRoll(difficulty, distribution(m_rng));
}

QString AcStarAssetManager::selectStarForRoll(int difficulty, int roll)
{
    ensureLoaded();
    if (appearanceForRoll(roll) == Appearance::Plain)
        return {}; // 80% branch: do not touch the shuffle bag.
    return takeSpecialStar(colorForDifficultyValue(difficulty));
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
    for (const QString &color : starColors()) {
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

QString AcStarAssetManager::takeSpecialStar(const QString &color)
{
    const QStringList &files = m_files.value(color);
    if (files.isEmpty())
        return {};

    // The folder scan normally rejects corrupt images.  A file can still be
    // removed or truncated between the scan and the reward; try a bounded
    // number of bag entries, then let the caller use the permanent plain star.
    constexpr int kMaxAttempts = 4;
    for (int attempt = 0; attempt < kMaxAttempts; ++attempt) {
        if (!m_bags.contains(color) || m_bags.value(color).isEmpty())
            refillBag(color);
        QVector<int> &current = m_bags[color];
        if (current.isEmpty())
            return {};
        const int index = current.takeLast();
        const QString path = files.value(index);
        if (!isUsablePng(path))
            continue;
        m_lastPick.insert(color, index);
        return QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded);
    }
    return {};
}

int AcStarAssetManager::countForDifficulty(int difficulty)
{
    ensureLoaded();
    const QString color = colorForDifficultyValue(difficulty);
    return m_files.value(color).size();
}
