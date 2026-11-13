#include "ac/AcStarAssetManager.h"

#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QPainter>
#include <QSet>
#include <QTemporaryDir>
#include <QUrl>
#include <QtTest>

namespace {
void writeStar(const QString &path, const QColor &color)
{
    QImage image(96, 96, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(color);
    p.setPen(Qt::NoPen);
    p.drawEllipse(QRectF(8, 8, 80, 80));
    p.end();
    QVERIFY(image.save(path, "PNG"));
}

QString fileNameOf(const QString &url)
{
    return QFileInfo(QUrl(url).toLocalFile()).fileName();
}

void writeRedFolder(const QDir &root, int count)
{
    QVERIFY(root.mkpath(QStringLiteral("red")));
    for (int i = 1; i <= count; ++i)
        writeStar(root.filePath(QStringLiteral("red/red_star_%1.png").arg(i)),
                  Qt::red);
}
}

class AcStarAssetManagerTest : public QObject
{
    Q_OBJECT

private slots:
    void mapsDifficultyToOfficialColors()
    {
        const QStringList expectedColors = {
            QStringLiteral("gray"), QStringLiteral("red"),
            QStringLiteral("orange"), QStringLiteral("yellow"),
            QStringLiteral("green"), QStringLiteral("cyan"),
            QStringLiteral("blue"), QStringLiteral("purple"),
            QStringLiteral("black")
        };
        const QStringList expectedHex = {
            QStringLiteral("#BFBFBF"), QStringLiteral("#FE4C61"),
            QStringLiteral("#F39C11"), QStringLiteral("#FFC116"),
            QStringLiteral("#52C41A"), QStringLiteral("#13C2C2"),
            QStringLiteral("#3498DB"), QStringLiteral("#9D3DCF"),
            QStringLiteral("#0E1D69")
        };
        QCOMPARE(expectedColors.size(), 9);
        for (int difficulty = 0; difficulty <= 8; ++difficulty) {
            QCOMPARE(AcStarAssetManager::colorForDifficultyValue(difficulty),
                     expectedColors.at(difficulty));
            QCOMPARE(AcStarAssetManager::baseColorForDifficultyValue(difficulty),
                     expectedHex.at(difficulty));
        }
        QCOMPARE(AcStarAssetManager::colorForDifficultyValue(99),
                 QStringLiteral("gray"));
    }

    void permanentPlainStarsAreAddressable()
    {
        const QStringList expectedNames = {
            QStringLiteral("plain_gray.png"), QStringLiteral("plain_red.png"),
            QStringLiteral("plain_orange.png"), QStringLiteral("plain_yellow.png"),
            QStringLiteral("plain_green.png"), QStringLiteral("plain_cyan.png"),
            QStringLiteral("plain_blue.png"), QStringLiteral("plain_purple.png"),
            QStringLiteral("plain_black.png")
        };
        for (int difficulty = 0; difficulty <= 8; ++difficulty) {
            const QString plain = AcStarAssetManager().plainStar(difficulty);
            QVERIFY2(plain.endsWith(QStringLiteral("assets/") + expectedNames.at(difficulty)),
                     qPrintable(plain));
            QVERIFY(plain.startsWith(QStringLiteral("qrc:/")));
        }
    }

    void specialRollBoundariesAreExact()
    {
        for (int roll = 0; roll <= 19; ++roll)
            QVERIFY(AcStarAssetManager::isSpecialRoll(roll));
        for (int roll = 20; roll <= 99; ++roll)
            QVERIFY(!AcStarAssetManager::isSpecialRoll(roll));
        QVERIFY(!AcStarAssetManager::isSpecialRoll(-1));
        QVERIFY(AcStarAssetManager::appearanceForRoll(0)
                == AcStarAssetManager::Appearance::Special);
        QVERIFY(AcStarAssetManager::appearanceForRoll(20)
                == AcStarAssetManager::Appearance::Plain);
    }

    void integerRollMappingIsTwentyEighty()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        writeRedFolder(QDir(tmp.path()), 4);
        AcStarAssetManager manager;
        manager.setRootPathForTesting(tmp.path());

        int special = 0;
        int plain = 0;
        for (int roll = 0; roll <= 99; ++roll) {
            const QString selected = manager.selectStarForRoll(1, roll);
            if (selected.isEmpty())
                ++plain;
            else {
                ++special;
                QVERIFY(QUrl(selected).isLocalFile());
            }
        }
        QCOMPARE(special, 20);
        QCOMPARE(plain, 80);
    }

    void statisticalSpecialRateIsNearTwentyPercent()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        writeRedFolder(QDir(tmp.path()), 6);
        AcStarAssetManager manager;
        manager.setRootPathForTesting(tmp.path());
        manager.setRandomSeed(20261113);

        int special = 0;
        const int samples = 10000;
        for (int i = 0; i < samples; ++i) {
            if (!manager.selectStar(1).isEmpty())
                ++special;
        }
        QVERIFY2(special > samples * 18 / 100 && special < samples * 22 / 100,
                 qPrintable(QStringLiteral("special=%1/%2").arg(special).arg(samples)));
    }

    void scansOnlyValidStarPngs()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QDir root(tmp.path());
        QVERIFY(root.mkpath(QStringLiteral("red")));
        QVERIFY(root.mkpath(QStringLiteral("blue")));
        for (int i = 1; i <= 3; ++i)
            writeStar(root.filePath(QStringLiteral("red/red_star_%1.png").arg(i)),
                      Qt::red);
        for (int i = 1; i <= 2; ++i)
            writeStar(root.filePath(QStringLiteral("blue/blue_star_%1.png").arg(i)),
                      Qt::blue);
        // These must be ignored: preview, malformed name, corrupt PNG.
        writeStar(root.filePath(QStringLiteral("red/preview.png")), Qt::red);
        writeStar(root.filePath(QStringLiteral("red/red_star_bad.png")), Qt::red);
        QFile corrupt(root.filePath(QStringLiteral("red/red_star_9.png")));
        QVERIFY(corrupt.open(QIODevice::WriteOnly));
        corrupt.write("not a png");
        corrupt.close();

        AcStarAssetManager manager;
        manager.setRootPathForTesting(tmp.path());
        QCOMPARE(manager.countForDifficulty(1), 3);
        QCOMPARE(manager.countForDifficulty(6), 2);
        QCOMPARE(manager.totalStars(), 5);
        QVERIFY(!manager.lastError().isEmpty());
        const QString red = manager.selectStarForRoll(1, 0);
        QVERIFY(!red.isEmpty());
        QVERIFY(QUrl(red).isLocalFile());
        QVERIFY(fileNameOf(red).startsWith(QStringLiteral("red_star_")));
    }

    void neverRepeatsConsecutiveWhenMultipleExist()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        writeRedFolder(QDir(tmp.path()), 3);
        AcStarAssetManager manager;
        manager.setRootPathForTesting(tmp.path());
        manager.setRandomSeed(0xC0FFEE);
        QString previous;
        QSet<QString> seen;
        for (int i = 0; i < 15; ++i) {
            const QString next = manager.selectStarForRoll(1, 0);
            QVERIFY(!next.isEmpty());
            QVERIFY2(next != previous, "two consecutive special rewards repeated");
            previous = next;
            seen.insert(fileNameOf(next));
        }
        QCOMPARE(seen.size(), 3);
    }

    void plainRollsDoNotConsumeSpecialBag()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        writeRedFolder(QDir(tmp.path()), 3);
        AcStarAssetManager manager;
        manager.setRootPathForTesting(tmp.path());
        const QString first = manager.selectStarForRoll(1, 0);
        QVERIFY(!first.isEmpty());
        for (int i = 0; i < 10; ++i)
            QVERIFY(manager.selectStarForRoll(1, 50).isEmpty());
        const QString second = manager.selectStarForRoll(1, 0);
        QVERIFY(!second.isEmpty());
        QVERIFY(second != first);
    }

    void damagedFileAfterScanFallsBackWithoutRetryLoop()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        writeRedFolder(QDir(tmp.path()), 1);
        AcStarAssetManager manager;
        manager.setRootPathForTesting(tmp.path());
        QFile file(tmp.filePath(QStringLiteral("red/red_star_1.png")));
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("truncated");
        file.close();
        QVERIFY(manager.selectStarForRoll(1, 0).isEmpty());
    }

    void emptyOrMissingFolderReturnsEmpty()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QDir root(tmp.path());
        QVERIFY(root.mkpath(QStringLiteral("red")));
        AcStarAssetManager manager;
        manager.setRootPathForTesting(tmp.path());
        QVERIFY(manager.selectStarForRoll(1, 0).isEmpty());
        QCOMPARE(manager.countForDifficulty(6), 0);

        AcStarAssetManager missing;
        missing.setRootPathForTesting(
            root.filePath(QStringLiteral("does-not-exist")));
        QVERIFY(missing.selectStarForRoll(1, 0).isEmpty());
        QVERIFY(!missing.lastError().isEmpty());
    }

    void reloadSeesNewFiles()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QDir root(tmp.path());
        QVERIFY(root.mkpath(QStringLiteral("red")));
        writeStar(root.filePath(QStringLiteral("red/red_star_1.png")), Qt::red);
        AcStarAssetManager manager;
        manager.setRootPathForTesting(tmp.path());
        QCOMPARE(manager.countForDifficulty(1), 1);
        writeStar(root.filePath(QStringLiteral("red/red_star_2.png")), Qt::red);
        QCOMPARE(manager.countForDifficulty(1), 1); // cached until reload
        manager.reload();
        QCOMPARE(manager.countForDifficulty(1), 2);
    }

    void scansPackagedLibraryWhenPresent()
    {
        // CTest runs the executable from the build directory; the CMake
        // post-build copy places the real resource pack beside it.  Skip in a
        // source-only test environment rather than inventing a failure.
        const QDir root(QCoreApplication::applicationDirPath()
                        + QStringLiteral("/assets/paperstars"));
        if (!root.exists())
            QSKIP("packaged paper-star library not available");
        AcStarAssetManager manager;
        manager.setRootPathForTesting(root.path());
        QVERIFY2(manager.totalStars() >= 9,
                 qPrintable(QStringLiteral("only %1 assets").arg(
                     manager.totalStars())));
        for (int difficulty = 1; difficulty <= 8; ++difficulty)
            QVERIFY(manager.countForDifficulty(difficulty) > 0);
        QVERIFY(manager.countForDifficulty(0) > 0);
    }
};

QTEST_GUILESS_MAIN(AcStarAssetManagerTest)
#include "tst_acstarassets.moc"
