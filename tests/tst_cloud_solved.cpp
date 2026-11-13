#include "luogu/LuoguProblemProvider.h"
#include "solved/SolvedProblemsRepository.h"

#include <QtTest>

class CloudSolvedTest : public QObject
{
    Q_OBJECT

private slots:
    void repositoryQueries()
    {
        SolvedProblemsRepository repository;
        QVERIFY(!repository.isSolved(QStringLiteral("luogu"), QStringLiteral("P1001")));
        QCOMPARE(repository.difficulty(QStringLiteral("luogu"), QStringLiteral("P1001")), -1);

        SolvedProblemRecord first;
        first.ojCode = QStringLiteral("luogu");
        first.problemId = QStringLiteral("p1001");
        first.difficulty = 1;
        first.acceptedAt = QDateTime::fromString(QStringLiteral("2026-11-10T10:00:00Z"),
                                                 Qt::ISODate);
        repository.upsert(first);
        QVERIFY(repository.isSolved(QStringLiteral("luogu"), QStringLiteral("P1001")));
        QCOMPARE(repository.difficulty(QStringLiteral("luogu"), QStringLiteral("P1001")), 1);
        QCOMPARE(repository.count(), 1);

        SolvedProblemRecord duplicate;
        duplicate.ojCode = QStringLiteral("luogu");
        duplicate.problemId = QStringLiteral("P1001");
        duplicate.difficulty = 2; // first non-null wins
        duplicate.acceptedAt = QDateTime::fromString(QStringLiteral("2026-11-11T10:00:00Z"),
                                                     Qt::ISODate);
        repository.upsert(duplicate);
        QCOMPARE(repository.count(), 1);
        QCOMPARE(repository.difficulty(QStringLiteral("luogu"), QStringLiteral("P1001")), 1);

        SolvedProblemRecord otherOJ;
        otherOJ.ojCode = QStringLiteral("codeforces");
        otherOJ.problemId = QStringLiteral("1800A");
        otherOJ.difficulty = 1800;
        repository.upsert(otherOJ);
        QCOMPARE(repository.count(), 2);
        QCOMPARE(repository.difficulty(QStringLiteral("codeforces"), QStringLiteral("1800A")), 1800);
        QCOMPARE(repository.countForOJ(QStringLiteral("luogu")), 1);
        QCOMPARE(repository.problemIdsForOJ(QStringLiteral("codeforces")),
                 QStringList{QStringLiteral("1800A")});
    }

    void difficultyPresentation()
    {
        SolvedProblemsRepository repository;
        const QStringList expected = {
            QStringLiteral("暂无评定"),
            QStringLiteral("入门"),
            QStringLiteral("普及-"),
            QStringLiteral("普及"),
            QStringLiteral("普及+/提高-"),
            QStringLiteral("提高"),
            QStringLiteral("提高+/省选-"),
            QStringLiteral("省选/NOI-"),
            QStringLiteral("NOI/NOI+/CTS")
        };
        for (int value = 0; value <= 8; ++value)
            QCOMPARE(repository.difficultyLabel(QStringLiteral("luogu"), value),
                     expected.at(value));
        QCOMPARE(repository.difficultyColor(QStringLiteral("luogu"), 5),
                 QStringLiteral("#13C2C2"));
        QCOMPARE(repository.difficultyLabel(QStringLiteral("luogu"), -1),
                 QStringLiteral("未知"));
        QCOMPARE(repository.difficultyLabel(QStringLiteral("codeforces"), 1800),
                 QStringLiteral("难度 1800"));
    }

    void luoguProblemDifficultyParsing()
    {
        const QByteArray page = R"HTML(
<script id="lentille-context" type="application/json">
{"status":200,"data":{"problem":{"pid":"P1001","name":"A+B Problem","difficulty":5,
"samples":[],"limits":{"time":[1000],"memory":[131072]},"content":{}}}}
</script>
)HTML";
        ProblemData problem;
        QString error;
        QVERIFY(LuoguProblemProvider::parseProblemPage(
            page, QStringLiteral("P1001"), &problem, &error));
        QCOMPARE(problem.difficulty, 5);

        const QByteArray unknownPage = R"HTML(
<script id="lentille-context" type="application/json">
{"status":200,"data":{"problem":{"pid":"B2001","name":"Test","samples":[],
"limits":{"time":[1000],"memory":[131072]},"content":{}}}}
</script>
)HTML";
        ProblemData unknown;
        QVERIFY(LuoguProblemProvider::parseProblemPage(
            unknownPage, QStringLiteral("B2001"), &unknown, &error));
        QCOMPARE(unknown.difficulty, -1);

        const QByteArray unratedPage = R"HTML(
<script id="lentille-context" type="application/json">
{"status":200,"data":{"problem":{"pid":"P1002","name":"Test","difficulty":0,
"samples":[],"limits":{"time":[1000],"memory":[131072]},"content":{}}}}
</script>
)HTML";
        ProblemData unrated;
        QVERIFY(LuoguProblemProvider::parseProblemPage(
            unratedPage, QStringLiteral("P1002"), &unrated, &error));
        QCOMPARE(unrated.difficulty, 0);
    }
};

QTEST_GUILESS_MAIN(CloudSolvedTest)
#include "tst_cloud_solved.moc"
