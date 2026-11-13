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
}

class AcStarAssetManagerTest : public QObject
{
    Q_OBJECT

private slots:
    void mapsDifficultyToColor()
    {
        QCOMPARE(AcStarAssetManager::colorForDifficultyValue(0),
                 QStringLiteral("gray"));
        QCOMPARE(AcStarAssetManager::colorForDifficultyValue(1),
                 QStringLiteral("red"));
        QCOMPARE(AcStarAssetManager::colorForDifficultyValue(5),
                 QStringLiteral("cyan"));
        QCOMPARE(AcStarAssetManager::colorForDifficultyValue(8),
                 QStringLiteral("black"));
        QCOMPARE(AcStarAssetManager::colorForDifficultyValue(99),
                 QStringLiteral("gray"));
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
        const QString red = manager.nextStar(1);
        QVERIFY(!red.isEmpty());
        QVERIFY(QUrl(red).isLocalFile());
        QVERIFY(fileNameOf(red).startsWith(QStringLiteral("red_star_")));
    }

    void neverRepeatsConsecutiveWhenMultipleExist()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QDir root(tmp.path());
        QVERIFY(root.mkpath(QStringLiteral("red")));
        for (int i = 1; i <= 3; ++i)
            writeStar(root.filePath(QStringLiteral("red/red_star_%1.png").arg(i)),
                      Qt::red);
        AcStarAssetManager manager;
        manager.setRootPathForTesting(tmp.path());
        manager.setRandomSeed(0xC0FFEE);
        QString previous;
        QSet<QString> seen;
        for (int i = 0; i < 15; ++i) {
            const QString next = manager.nextStar(1);
            QVERIFY(!next.isEmpty());
            QVERIFY2(next != previous, "two consecutive rewards repeated");
            previous = next;
            seen.insert(fileNameOf(next));
        }
        QCOMPARE(seen.size(), 3);
    }

    void emptyOrMissingFolderReturnsEmpty()
    {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        const QDir root(tmp.path());
        QVERIFY(root.mkpath(QStringLiteral("red")));
        AcStarAssetManager manager;
        manager.setRootPathForTesting(tmp.path());
        QVERIFY(manager.nextStar(1).isEmpty());
        QCOMPARE(manager.countForDifficulty(6), 0);

        AcStarAssetManager missing;
        missing.setRootPathForTesting(
            root.filePath(QStringLiteral("does-not-exist")));
        QVERIFY(missing.nextStar(1).isEmpty());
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
