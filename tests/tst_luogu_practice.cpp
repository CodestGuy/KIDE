#include "luogu/LuoguPracticeReader.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

namespace {
QByteArray makePracticeHtml(int reportedCount, const QVector<int> &counts,
                            const QString &uid = QStringLiteral("1591127"))
{
    QJsonArray passed;
    int sequence = 1000;
    for (int difficulty = 0; difficulty < counts.size(); ++difficulty) {
        for (int i = 0; i < counts.at(difficulty); ++i) {
            QJsonObject item;
            item.insert(QStringLiteral("type"), QStringLiteral("P"));
            item.insert(QStringLiteral("pid"),
                        QStringLiteral("P%1").arg(sequence++));
            item.insert(QStringLiteral("difficulty"), difficulty);
            passed.append(item);
        }
    }
    QJsonObject user;
    user.insert(QStringLiteral("uid"), uid);
    user.insert(QStringLiteral("passedProblemCount"), reportedCount);
    QJsonObject data;
    data.insert(QStringLiteral("user"), user);
    data.insert(QStringLiteral("passed"), passed);
    QJsonObject root;
    root.insert(QStringLiteral("data"), data);
    const QByteArray json = QJsonDocument(root).toJson(QJsonDocument::Compact);
    return QByteArray("<html><head></head><body><script id=\"lentille-context\" "
                      "type=\"application/json\">") + json
        + QByteArray("</script></body></html>");
}
}

class TestLuoguPractice : public QObject
{
    Q_OBJECT

private slots:
    void parsesScreenshotDistribution()
    {
        // The supplied screenshot sample: 1 + 40 + 106 + 63 + 49 + 16 + 4 = 279.
        const QVector<int> counts = {1, 40, 106, 63, 49, 16, 4, 0, 0};
        LuoguPracticeData data;
        QString error;
        QVERIFY2(LuoguPracticeReader::parsePracticeHtml(
                     makePracticeHtml(279, counts), QStringLiteral("1591127"),
                     &data, &error), qPrintable(error));
        QCOMPARE(data.uid, QStringLiteral("1591127"));
        QCOMPARE(data.total, 279);
        QCOMPARE(data.reportedCount, 279);
        QCOMPARE(data.countsByDifficulty.value(0), 1);
        QCOMPARE(data.countsByDifficulty.value(1), 40);
        QCOMPARE(data.countsByDifficulty.value(2), 106);
        QCOMPARE(data.countsByDifficulty.value(3), 63);
        QCOMPARE(data.countsByDifficulty.value(4), 49);
        QCOMPARE(data.countsByDifficulty.value(5), 16);
        QCOMPARE(data.countsByDifficulty.value(6), 4);
        QCOMPARE(data.countsByDifficulty.value(7), 0);
        QCOMPARE(data.countsByDifficulty.value(8), 0);
    }

    void acceptsBAndRemoteJudgeStyleIds()
    {
        const QByteArray json =
            "<html><script id=\"lentille-context\" type=\"application/json\">"
            "{\"data\":{\"user\":{\"uid\":\"42\",\"passedProblemCount\":3},"
            "\"passed\":[{\"pid\":\"B2093\",\"difficulty\":1},"
            "{\"pid\":\"CF1800A\",\"difficulty\":4},"
            "{\"pid\":\"AT_abc123_a\",\"difficulty\":2}]}}</script></html>";
        LuoguPracticeData data;
        QString error;
        QVERIFY2(LuoguPracticeReader::parsePracticeHtml(
                     json, QStringLiteral("42"), &data, &error),
                 qPrintable(error));
        QCOMPARE(data.total, 3);
        QCOMPARE(data.items.at(0).problemId, QStringLiteral("B2093"));
        QCOMPARE(data.items.at(1).problemId, QStringLiteral("CF1800A"));
        QCOMPARE(data.items.at(2).problemId, QStringLiteral("AT_ABC123_A"));
    }

    void rejectsUidMismatch()
    {
        const QVector<int> counts = {1, 0, 0, 0, 0, 0, 0, 0, 0};
        LuoguPracticeData data;
        QString error;
        QVERIFY(!LuoguPracticeReader::parsePracticeHtml(
            makePracticeHtml(1, counts, QStringLiteral("999")),
            QStringLiteral("1591127"), &data, &error));
        QVERIFY(error.contains(QStringLiteral("UID")));
    }

    void rejectsIncompletePage()
    {
        const QVector<int> counts = {1, 0, 0, 0, 0, 0, 0, 0, 0};
        LuoguPracticeData data;
        QString error;
        QVERIFY(!LuoguPracticeReader::parsePracticeHtml(
            makePracticeHtml(279, counts), QStringLiteral("1591127"),
            &data, &error));
        QVERIFY(error.contains(QStringLiteral("不完整")));
    }

    void rejectsMissingStructuredData()
    {
        LuoguPracticeData data;
        QString error;
        QVERIFY(!LuoguPracticeReader::parsePracticeHtml(
            QByteArray("<html><body>P1001</body></html>"),
            QStringLiteral("1591127"), &data, &error));
        QVERIFY(!error.isEmpty());
    }

    void rejectsPrivatePracticePage()
    {
        const QByteArray json =
            "<html><script id=\"lentille-context\" type=\"application/json\">"
            "{\"data\":{\"privacy\":true,\"user\":{\"uid\":21272,"
            "\"passedProblemCount\":null},\"passed\":[]}}"
            "</script></html>";
        LuoguPracticeData data;
        QString error;
        bool privacy = false;
        QVERIFY(!LuoguPracticeReader::parsePracticeHtml(
            json, QStringLiteral("21272"), &data, &error, &privacy));
        QVERIFY(privacy);
        QVERIFY(error.contains(QStringLiteral("未公开")));
    }
};

QTEST_GUILESS_MAIN(TestLuoguPractice)
#include "tst_luogu_practice.moc"
