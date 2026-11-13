#include "ac/AcSettlement.h"

#include <QtTest>

class AcSettlementTest : public QObject
{
    Q_OBJECT

private:
    static void begin(AcSettlement &settlement, const QString &problem = QStringLiteral("P1001"),
                      const QString &kideUser = QStringLiteral("alice"),
                      const QString &ojUser = QStringLiteral("10001"))
    {
        settlement.beginPractice(QStringLiteral("luogu"), problem, kideUser, ojUser);
    }

    static void note(AcSettlement &settlement, const QString &record,
                     const QString &status,
                     const QString &problem = QStringLiteral("P1001"))
    {
        settlement.noteTerminalSubmission(
            QStringLiteral("luogu"), problem, record, status,
            true, QStringLiteral("alice"), QStringLiteral("10001"));
    }

    static void ac(AcSettlement &settlement, const QString &record,
                   const QString &problem = QStringLiteral("P1001"))
    {
        note(settlement, record, QStringLiteral("Accepted"), problem);
        QVERIFY(settlement.beginReward(QStringLiteral("luogu"), problem, record,
                                       QStringLiteral("40ms"),
                                       QStringLiteral("856KB"),
                                       QStringLiteral("113B")));
    }

private slots:
    void directAcHasZeroRetries()
    {
        AcSettlement s;
        begin(s);
        ac(s, QStringLiteral("R1"));
        QCOMPARE(s.retryCount(), 0);
    }

    void oneFailureIsOneRetry()
    {
        AcSettlement s;
        begin(s);
        note(s, QStringLiteral("R1"), QStringLiteral("Wrong Answer"));
        ac(s, QStringLiteral("R2"));
        QCOMPARE(s.retryCount(), 1);
    }

    void multipleFailuresCountOnceEach()
    {
        AcSettlement s;
        begin(s);
        note(s, QStringLiteral("R1"), QStringLiteral("Wrong Answer"));
        note(s, QStringLiteral("R2"), QStringLiteral("Time Limit Exceeded"));
        note(s, QStringLiteral("R3"), QStringLiteral("Runtime Error"));
        ac(s, QStringLiteral("R4"));
        QCOMPARE(s.retryCount(), 3);
    }

    void repeatedTerminalCallbacksDeduplicateByRecord()
    {
        AcSettlement s;
        begin(s);
        for (int i = 0; i < 5; ++i)
            note(s, QStringLiteral("R1"), QStringLiteral("Wrong Answer"));
        ac(s, QStringLiteral("R2"));
        QCOMPARE(s.retryCount(), 1);
    }

    void switchingProblemStartsAtZero()
    {
        AcSettlement s;
        begin(s, QStringLiteral("P1001"));
        note(s, QStringLiteral("R1"), QStringLiteral("Wrong Answer"));
        begin(s, QStringLiteral("P1002"));
        ac(s, QStringLiteral("R2"), QStringLiteral("P1002"));
        QCOMPARE(s.retryCount(), 0);
    }

    void reloadingSameProblemStartsAtZero()
    {
        AcSettlement s;
        begin(s);
        note(s, QStringLiteral("R1"), QStringLiteral("Wrong Answer"));
        begin(s);
        ac(s, QStringLiteral("R2"));
        QCOMPARE(s.retryCount(), 0);
    }

    void failedCallbackWithoutRecordDoesNotCount()
    {
        AcSettlement s;
        begin(s);
        s.noteTerminalSubmission(QStringLiteral("luogu"), QStringLiteral("P1001"),
                                 QString(), QStringLiteral("Wrong Answer"), true,
                                 QStringLiteral("alice"), QStringLiteral("10001"));
        ac(s, QStringLiteral("R2"));
        QCOMPARE(s.retryCount(), 0);
    }

    void pendingRecordIsNotGuessedAsFailure()
    {
        AcSettlement s;
        begin(s);
        note(s, QStringLiteral("R1"), QStringLiteral("Judging"));
        ac(s, QStringLiteral("R2"));
        QCOMPARE(s.retryCount(), 0);
    }

    void otherAccountCannotPolluteSession()
    {
        AcSettlement s;
        begin(s);
        s.noteTerminalSubmission(QStringLiteral("luogu"), QStringLiteral("P1001"),
                                 QStringLiteral("R1"), QStringLiteral("Wrong Answer"),
                                 true, QStringLiteral("bob"), QStringLiteral("20002"));
        ac(s, QStringLiteral("R2"));
        QCOMPARE(s.retryCount(), 0);
    }

    void terminalStatusSetIsConservative()
    {
        QVERIFY(AcSettlement::isTerminalStatus(QStringLiteral("Accepted")));
        QVERIFY(AcSettlement::isTerminalStatus(QStringLiteral("Wrong Answer")));
        QVERIFY(!AcSettlement::isTerminalStatus(QStringLiteral("Judging")));
        QVERIFY(!AcSettlement::isTerminalStatus(QStringLiteral("Waiting")));
        QVERIFY(AcSettlement::isFailureStatus(QStringLiteral("Compile Error")));
        QVERIFY(AcSettlement::isFailureStatus(QStringLiteral("Partially Accepted")));
        QVERIFY(!AcSettlement::isFailureStatus(QStringLiteral("System Error")));
        QVERIFY(!AcSettlement::isFailureStatus(QStringLiteral("Accepted")));
    }

    void parsesUnitsAndDistinguishesZeroFromMissing()
    {
        QCOMPARE(AcSettlement::parseTimeMs(QStringLiteral("40")), std::optional<qint64>(40));
        QCOMPARE(AcSettlement::parseTimeMs(QStringLiteral("1.25s")), std::optional<qint64>(1250));
        QCOMPARE(AcSettlement::parseTimeMs(QStringLiteral("0ms")), std::optional<qint64>(0));
        QCOMPARE(AcSettlement::parseMemoryKb(QStringLiteral("856KB")), std::optional<qint64>(856));
        QCOMPARE(AcSettlement::parseMemoryKb(QStringLiteral("1.25MB")), std::optional<qint64>(1280));
        QCOMPARE(AcSettlement::parseCodeBytes(QStringLiteral("113B")), std::optional<qint64>(113));
        QCOMPARE(AcSettlement::parseCodeBytes(QStringLiteral("1.5KB")), std::optional<qint64>(1536));
        QVERIFY(!AcSettlement::parseTimeMs(QStringLiteral("—")));
        QVERIFY(!AcSettlement::parseMemoryKb(QString()));
        QVERIFY(!AcSettlement::parseCodeBytes(QStringLiteral("n/a")));
    }

    void parsesLabelAnchoredRecordSummary()
    {
        AcSettlement s;
        const QVariantMap metrics = s.parseRecordMetrics(QStringLiteral(
            "用时 40ms\n内存 856KB\n代码长度 113B\n测试点 #1 20ms 512KB"));
        QCOMPARE(metrics.value(QStringLiteral("time")).toString(),
                 QStringLiteral("40ms"));
        QCOMPARE(metrics.value(QStringLiteral("memory")).toString(),
                 QStringLiteral("856KB"));
        QCOMPARE(metrics.value(QStringLiteral("codeLength")).toString(),
                 QStringLiteral("113B"));
        const QVariantMap missing = s.parseRecordMetrics(QStringLiteral(
            "评测状态：Judging\n没有可读取的汇总字段"));
        QVERIFY(!missing.contains(QStringLiteral("time")));
        QVERIFY(!missing.contains(QStringLiteral("memory")));
        QVERIFY(!missing.contains(QStringLiteral("codeLength")));
    }

    void settlementDataCanArriveLateAndIsContextChecked()
    {
        AcSettlement s;
        begin(s);
        note(s, QStringLiteral("R1"), QStringLiteral("Accepted"));
        QVERIFY(s.beginReward(QStringLiteral("luogu"), QStringLiteral("P1001"),
                              QStringLiteral("R1"), {}, {}, {}));
        QVERIFY(!s.timeAvailable());
        QVERIFY(!s.memoryAvailable());
        QVERIFY(!s.codeAvailable());
        s.updateRecordDetails(QStringLiteral("R9"), QStringLiteral("40ms"),
                              QStringLiteral("856KB"), QStringLiteral("113B"));
        QVERIFY(!s.timeAvailable());
        s.updateRecordDetails(QStringLiteral("R1"), QStringLiteral("40ms"),
                              QStringLiteral("856KB"), QStringLiteral("113B"));
        QVERIFY(s.timeAvailable());
        QCOMPARE(s.timeMs(), qint64(40));
        QCOMPARE(s.memoryKb(), qint64(856));
        QCOMPARE(s.codeBytes(), qint64(113));
        s.clearReward();
        QVERIFY(!s.rewardActive());
        s.updateRecordDetails(QStringLiteral("R1"), QStringLiteral("50ms"),
                              QStringLiteral("900KB"), QStringLiteral("120B"));
        QVERIFY(!s.timeAvailable());
    }

    void wrongRecordCannotOpenSettlement()
    {
        AcSettlement s;
        begin(s);
        note(s, QStringLiteral("R1"), QStringLiteral("Accepted"));
        QVERIFY(!s.beginReward(QStringLiteral("luogu"), QStringLiteral("P1001"),
                               QStringLiteral("R9"), QStringLiteral("40ms"),
                               QStringLiteral("856KB"), QStringLiteral("113B")));
        QVERIFY(!s.rewardActive());
    }

    void activeRewardCannotBeOverwritten()
    {
        AcSettlement s;
        begin(s);
        note(s, QStringLiteral("R1"), QStringLiteral("Accepted"));
        QVERIFY(s.beginReward(QStringLiteral("luogu"), QStringLiteral("P1001"),
                              QStringLiteral("R1"), {}, {}, {}));
        QVERIFY(!s.beginReward(QStringLiteral("luogu"), QStringLiteral("P1001"),
                               QStringLiteral("R2"), QStringLiteral("1ms"),
                               QStringLiteral("1KB"), QStringLiteral("1B")));
        QCOMPARE(s.recordId(), QStringLiteral("R1"));
        s.clearReward();
        QVERIFY(!s.rewardActive());
    }
};

QTEST_GUILESS_MAIN(AcSettlementTest)
#include "tst_acsettlement.moc"
