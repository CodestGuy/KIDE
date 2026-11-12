#include "oj/SubmissionVerdictModel.h"

#include <QSignalSpy>
#include <QtTest>

class SubmissionVerdictTest : public QObject
{
    Q_OBJECT

private slots:
    void defaultsToSubmit()
    {
        SubmissionVerdictModel model;
        QCOMPARE(model.label(), QStringLiteral("递交"));
        QCOMPARE(model.state(), QStringLiteral("idle"));
        QVERIFY(model.clickEnabled());
        QVERIFY(!model.busy());
    }

    void startsInSubmittingState()
    {
        SubmissionVerdictModel model;
        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        QCOMPARE(model.label(), QStringLiteral("提交中"));
        QCOMPARE(model.state(), QStringLiteral("submitting"));
        QVERIFY(!model.clickEnabled());
        QVERIFY(model.busy());
        QVERIFY(!model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
    }

    void mapsJudgingAndAccepted()
    {
        SubmissionVerdictModel model;
        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        model.observe(QStringLiteral("WaitingForJudge"), QString(), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1001"),
                      QStringLiteral("luogu"), true);
        QCOMPARE(model.label(), QStringLiteral("Judging"));
        QCOMPARE(model.backgroundColor(), QStringLiteral("#14558F"));
        QVERIFY(!model.clickEnabled());

        model.observe(QStringLiteral("Finished"), QStringLiteral("Accepted"), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1001"),
                      QStringLiteral("luogu"), true);
        QCOMPARE(model.label(), QStringLiteral("AC"));
        QCOMPARE(model.backgroundColor(), QStringLiteral("#52C41A"));
        QVERIFY(model.clickEnabled());
        QVERIFY(!model.busy());
    }

    void acceptedPersistsAndCanRestart()
    {
        SubmissionVerdictModel model;
        model.setResetDelayMs(60);
        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        model.observe(QStringLiteral("Finished"), QStringLiteral("Accepted"), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1001"),
                      QStringLiteral("luogu"), true);
        QTest::qWait(150);
        QCOMPARE(model.label(), QStringLiteral("AC"));

        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        QCOMPARE(model.label(), QStringLiteral("提交中"));
        QCOMPARE(model.state(), QStringLiteral("submitting"));
    }

    void nonAcceptedVerdictResets()
    {
        SubmissionVerdictModel model;
        model.setResetDelayMs(60);
        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        model.observe(QStringLiteral("Finished"), QStringLiteral("Wrong Answer"), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1001"),
                      QStringLiteral("luogu"), true);
        QCOMPARE(model.label(), QStringLiteral("WA"));
        QCOMPARE(model.backgroundColor(), QStringLiteral("#E74C3C"));
        QVERIFY(model.clickEnabled());
        QTRY_COMPARE_WITH_TIMEOUT(model.label(), QStringLiteral("递交"), 500);
        QCOMPARE(model.state(), QStringLiteral("idle"));
    }

    void newSubmissionCancelsOldVerdictTimer()
    {
        SubmissionVerdictModel model;
        model.setResetDelayMs(80);
        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        model.observe(QStringLiteral("Finished"), QStringLiteral("Wrong Answer"), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1001"),
                      QStringLiteral("luogu"), true);
        QCOMPARE(model.label(), QStringLiteral("WA"));

        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        model.observe(QStringLiteral("Finished"), QStringLiteral("Accepted"), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1001"),
                      QStringLiteral("luogu"), true);
        QTest::qWait(150);
        QCOMPARE(model.label(), QStringLiteral("AC"));
    }

    void problemSwitchResetsAndIgnoresLateResult()
    {
        SubmissionVerdictModel model;
        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        model.observe(QStringLiteral("Judging"), QString(), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1001"),
                      QStringLiteral("luogu"), true);
        QCOMPARE(model.label(), QStringLiteral("Judging"));

        model.reset();
        QCOMPARE(model.label(), QStringLiteral("递交"));

        // A late P1001 result after switching to P1002 must not change the
        // button for the currently selected problem.
        model.observe(QStringLiteral("Finished"), QStringLiteral("Accepted"), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1002"),
                      QStringLiteral("luogu"), true);
        QCOMPARE(model.label(), QStringLiteral("递交"));
        QCOMPARE(model.state(), QStringLiteral("idle"));
    }

    void currentProblemChangeResetsActiveTask()
    {
        SubmissionVerdictModel model;
        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        model.observe(QStringLiteral("Judging"), QString(), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1002"),
                      QStringLiteral("luogu"), true);
        QCOMPARE(model.label(), QStringLiteral("递交"));
        QCOMPARE(model.state(), QStringLiteral("idle"));
    }

    void mapsAllRequiredVerdicts()
    {
        struct Case {
            QString status;
            QString label;
            QString background;
        };
        const QList<Case> cases = {
            {QStringLiteral("Wrong Answer"), QStringLiteral("WA"), QStringLiteral("#E74C3C")},
            {QStringLiteral("Unaccepted"), QStringLiteral("未通过"), QStringLiteral("#E74C3C")},
            {QStringLiteral("Partially Accepted"), QStringLiteral("部分"), QStringLiteral("#F39C12")},
            {QStringLiteral("Runtime Error"), QStringLiteral("RE"), QStringLiteral("#9D3DCF")},
            {QStringLiteral("Compile Error"), QStringLiteral("CE"), QStringLiteral("#FADB14")},
            {QStringLiteral("Time Limit Exceeded"), QStringLiteral("TLE"), QStringLiteral("#052242")},
            {QStringLiteral("Memory Limit Exceeded"), QStringLiteral("MLE"), QStringLiteral("#052242")},
            {QStringLiteral("Output Limit Exceeded"), QStringLiteral("OLE"), QStringLiteral("#052242")},
            {QStringLiteral("System Error"), QStringLiteral("SE"), QStringLiteral("#6B4C9A")},
            {QStringLiteral("Unknown"), QStringLiteral("未知"), QStringLiteral("#5A6473")},
            {QString(), QStringLiteral("Judging"), QStringLiteral("#14558F")}
        };
        for (const auto &entry : cases) {
            SubmissionVerdictModel model;
            QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
            model.observe(QStringLiteral("Finished"), entry.status, QString(),
                          QStringLiteral("P1001"), QStringLiteral("P1001"),
                          QStringLiteral("luogu"), true);
            QCOMPARE(model.label(), entry.label);
            QCOMPARE(model.backgroundColor(), entry.background);
        }
    }

    void ongoingStatusDoesNotBecomeAccepted()
    {
        SubmissionVerdictModel model;
        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        model.observe(QStringLiteral("Finished"), QStringLiteral("Pending"), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1001"),
                      QStringLiteral("luogu"), true);
        QCOMPARE(model.label(), QStringLiteral("Judging"));
        QVERIFY(!model.clickEnabled());
    }

    void errorsRestoreSubmitAndReport()
    {
        SubmissionVerdictModel model;
        QSignalSpy errors(&model, &SubmissionVerdictModel::errorReported);
        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        model.observe(QStringLiteral("Failed"), QString(), QStringLiteral("网络连接失败"),
                      QStringLiteral("P1001"), QStringLiteral("P1001"),
                      QStringLiteral("luogu"), false);
        QCOMPARE(model.label(), QStringLiteral("失败"));
        QCOMPARE(model.state(), QStringLiteral("verdict"));
        QVERIFY(model.clickEnabled());
        QVERIFY(!model.busy());
        QCOMPARE(errors.count(), 1);
        QCOMPARE(errors.constFirst().constFirst().toString(),
                 QStringLiteral("网络连接失败"));
    }

    void dismissalResetsUnfinishedTask()
    {
        SubmissionVerdictModel model;
        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        model.observe(QStringLiteral("Judging"), QString(), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1001"),
                      QStringLiteral("luogu"), false);
        QCOMPARE(model.label(), QStringLiteral("递交"));
    }
};

QTEST_GUILESS_MAIN(SubmissionVerdictTest)
#include "tst_submission_verdict.moc"
