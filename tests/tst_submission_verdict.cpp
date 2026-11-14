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
        QCOMPARE(model.label(), QStringLiteral("ac"));
        QCOMPARE(model.backgroundColor(), QStringLiteral("#5DB95D"));
        QCOMPARE(model.foregroundColor(), QStringLiteral("#FFFFFF"));
        QVERIFY(model.clickEnabled());
        QVERIFY(!model.busy());
    }

    void acceptedAutoResetsAndCanRestart()
    {
        SubmissionVerdictModel model;
        model.setResetDelayMs(60);
        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        model.observe(QStringLiteral("Finished"), QStringLiteral("Accepted"), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1001"),
                      QStringLiteral("luogu"), true);
        QTRY_COMPARE_WITH_TIMEOUT(model.label(), QStringLiteral("递交"), 500);
        QCOMPARE(model.state(), QStringLiteral("idle"));

        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        QCOMPARE(model.label(), QStringLiteral("提交中"));
        QCOMPARE(model.state(), QStringLiteral("submitting"));
    }

    void nonAcceptedVerdictPersists()
    {
        SubmissionVerdictModel model;
        model.setResetDelayMs(60);
        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        model.observe(QStringLiteral("Finished"), QStringLiteral("Wrong Answer"), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1001"),
                      QStringLiteral("luogu"), true);
        QCOMPARE(model.label(), QStringLiteral("wa"));
        QCOMPARE(model.backgroundColor(), QStringLiteral("#E74B3C"));
        QVERIFY(model.clickEnabled());
        QTest::qWait(150);
        QCOMPARE(model.label(), QStringLiteral("wa"));
        QCOMPARE(model.state(), QStringLiteral("verdict"));
    }

    void newSubmissionCancelsOldVerdictTimer()
    {
        SubmissionVerdictModel model;
        model.setResetDelayMs(500);
        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        model.observe(QStringLiteral("Finished"), QStringLiteral("Wrong Answer"), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1001"),
                      QStringLiteral("luogu"), true);
        QCOMPARE(model.label(), QStringLiteral("wa"));

        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        model.observe(QStringLiteral("Finished"), QStringLiteral("Accepted"), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1001"),
                      QStringLiteral("luogu"), true);
        QTest::qWait(150);
        QCOMPARE(model.label(), QStringLiteral("ac"));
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
            QString foreground;
        };
        const QList<Case> cases = {
            {QStringLiteral("Wrong Answer"), QStringLiteral("wa"), QStringLiteral("#E74B3C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Unaccepted"), QStringLiteral("ua"), QStringLiteral("#E74B3C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Partially Accepted"), QStringLiteral("pc"), QStringLiteral("#E67D22"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Partially Correct"), QStringLiteral("pc"), QStringLiteral("#E67D22"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Runtime Error"), QStringLiteral("re"), QStringLiteral("#8D43AD"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Compile Error"), QStringLiteral("ce"), QStringLiteral("#F0C40F"), QStringLiteral("#15181E")},
            {QStringLiteral("Time Limit Exceeded"), QStringLiteral("tle"), QStringLiteral("#2E468C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Memory Limit Exceeded"), QStringLiteral("mle"), QStringLiteral("#2E468C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Output Limit Exceeded"), QStringLiteral("ole"), QStringLiteral("#2E468C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("System Error"), QStringLiteral("se"), QStringLiteral("#6B4C9A"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Skipped"), QStringLiteral("skipped"), QStringLiteral("#5A6473"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Unknown"), QStringLiteral("uke"), QStringLiteral("#34495D"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Unknown Error"), QStringLiteral("uke"), QStringLiteral("#34495D"), QStringLiteral("#FFFFFF")},
            {QString(), QStringLiteral("Judging"), QStringLiteral("#14558F"), QStringLiteral("#F2F6FF")}
        };
        for (const auto &entry : cases) {
            SubmissionVerdictModel model;
            QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
            model.observe(QStringLiteral("Finished"), entry.status, QString(),
                          QStringLiteral("P1001"), QStringLiteral("P1001"),
                          QStringLiteral("luogu"), true);
            QCOMPARE(model.label(), entry.label);
            QCOMPARE(model.backgroundColor(), entry.background);
            QCOMPARE(model.foregroundColor(), entry.foreground);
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
