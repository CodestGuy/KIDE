#include "TestSupport.h"

#include "judge/SampleJudge.h"

#include <QSignalSpy>
#include <QtTest>

class SampleJudgeTest : public QObject
{
    Q_OBJECT

private slots:
    void normalizesLineEndings();
    void judgesPassAndWrongAnswer();
};

void SampleJudgeTest::normalizesLineEndings()
{
    QCOMPARE(SampleJudge::normalizeOutput(QStringLiteral("50\r\n")), QStringLiteral("50"));
    QCOMPARE(SampleJudge::normalizeOutput(QStringLiteral("50\n\n")), QStringLiteral("50"));
    QCOMPARE(SampleJudge::normalizeOutput(QStringLiteral("a\r\nb")), QStringLiteral("a\nb"));
    QCOMPARE(SampleJudge::normalizeOutput(QString()), QString());
}

void SampleJudgeTest::judgesPassAndWrongAnswer()
{
    const QString compiler = findCompilerExecutable();
    if (compiler.isEmpty())
        QSKIP("No g++ available for SampleJudge integration test");

    const QString source = QStringLiteral(
        "#include <iostream>\n"
        "int main() { int a = 0, b = 0; if (!(std::cin >> a >> b)) return 0; "
        "std::cout << (a + b) << '\\n'; return 0; }\n");
    QVariantList samples;
    samples.append(QVariantMap{{QStringLiteral("input"), QStringLiteral("20 30\n")},
                               {QStringLiteral("expectedOutput"), QStringLiteral("50\n")}});
    samples.append(QVariantMap{{QStringLiteral("input"), QStringLiteral("1 2\n")},
                               {QStringLiteral("expectedOutput"), QStringLiteral("4\n")}});
    samples.append(QVariantMap{{QStringLiteral("input"), QStringLiteral("3 4\n")},
                               {QStringLiteral("expectedOutput"), QString()},
                               {QStringLiteral("custom"), true}});

    SampleJudge judge;
    QSignalSpy finished(&judge, &SampleJudge::finished);
    QVERIFY(judge.runAll(source, samples, QString(), compiler, 5000));
    QVERIFY2(finished.wait(30000), "sample judge did not finish");
    QCOMPARE(judge.results().size(), 3);
    QCOMPARE(judge.resultAt(0).value(QStringLiteral("status")).toString(),
             QStringLiteral("Passed"));
    QCOMPARE(judge.resultAt(1).value(QStringLiteral("status")).toString(),
             QStringLiteral("WrongAnswer"));
    QCOMPARE(judge.resultAt(2).value(QStringLiteral("status")).toString(),
             QStringLiteral("Ran"));
    QCOMPARE(judge.resultAt(2).value(QStringLiteral("actualOutput")).toString().trimmed(),
             QStringLiteral("7"));
    QCOMPARE(judge.passedCount(), 1);
}

QTEST_MAIN(SampleJudgeTest)
#include "tst_samplejudge.moc"
