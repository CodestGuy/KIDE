#include "luogu/LuoguPracticeReader.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QTimer>
#include <QtTest>

// Optional online check.  Normal CTest runs skip it; run explicitly with:
//   $env:KIDE_LUOGU_ONLINE_UID="1591127"
//   ctest -R tst_luogu_practice_online --output-on-failure
class TestLuoguPracticeOnline : public QObject
{
    Q_OBJECT

private slots:
    void readsCurrentPublicPracticePage()
    {
        const QString uid = qEnvironmentVariable("KIDE_LUOGU_ONLINE_UID").trimmed();
        if (uid.isEmpty())
            QSKIP("Set KIDE_LUOGU_ONLINE_UID to run the real Luogu read.");
        LuoguPracticeReader reader;
        LuoguPracticeData result;
        QString failure;
        bool done = false;
        QEventLoop loop;
        connect(&reader, &LuoguPracticeReader::finished, this,
                [&](const LuoguPracticeData &data) {
            result = data;
            done = true;
            loop.quit();
        });
        connect(&reader, &LuoguPracticeReader::failed, this,
                [&](const QString &message) {
            failure = message;
            done = true;
            loop.quit();
        });
        QTimer timeout;
        timeout.setSingleShot(true);
        timeout.setInterval(60000);
        connect(&timeout, &QTimer::timeout, &loop, &QEventLoop::quit);
        timeout.start();
        reader.fetch(uid);
        loop.exec();
        QVERIFY2(done, "online read timed out");
        QVERIFY2(failure.isEmpty(), qPrintable(failure));
        QCOMPARE(result.uid, uid);
        QVERIFY(result.total >= 0);
        qInfo("Online Luogu practice read: uid=%s total=%d reported=%d",
              qPrintable(result.uid), result.total, result.reportedCount);
        QVERIFY(result.reportedCount == result.total);
        int counted = 0;
        for (auto it = result.countsByDifficulty.cbegin();
             it != result.countsByDifficulty.cend(); ++it) {
            counted += it.value();
        }
        QCOMPARE(counted, result.total);
    }
};

QTEST_GUILESS_MAIN(TestLuoguPracticeOnline)
#include "tst_luogu_practice_online.moc"
