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
                      QStringLiteral("luogu"), true, 42);
        QCOMPARE(model.label(), QStringLiteral("42"));
        QCOMPARE(model.backgroundColor(), QStringLiteral("#E74B3C"));
        QCOMPARE(model.foregroundColor(), QStringLiteral("#FFFFFF"));
        QVERIFY(model.clickEnabled());
        QTest::qWait(150);
        QCOMPARE(model.label(), QStringLiteral("42"));
        QCOMPARE(model.state(), QStringLiteral("verdict"));
    }

    void newSubmissionCancelsOldVerdictTimer()
    {
        SubmissionVerdictModel model;
        model.setResetDelayMs(500);
        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        model.observe(QStringLiteral("Finished"), QStringLiteral("Wrong Answer"), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1001"),
                      QStringLiteral("luogu"), true, 0);
        QCOMPARE(model.label(), QStringLiteral("0"));

        QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
        model.observe(QStringLiteral("Finished"), QStringLiteral("Accepted"), QString(),
                      QStringLiteral("P1001"), QStringLiteral("P1001"),
                      QStringLiteral("luogu"), true, 100);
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

    void mapsScoresForNonAcceptedVerdicts()
    {
        struct Case {
            QString status;
            int score;
            QString label;
            QString background;
            QString foreground;
        };
        const QList<Case> cases = {
            {QStringLiteral("Wrong Answer"), 0, QStringLiteral("0"), QStringLiteral("#E74B3C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Unaccepted"), 20, QStringLiteral("20"), QStringLiteral("#E74B3C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Partially Accepted"), 60, QStringLiteral("60"), QStringLiteral("#E74B3C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Partially Correct"), 60, QStringLiteral("60"), QStringLiteral("#E74B3C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Runtime Error"), 0, QStringLiteral("0"), QStringLiteral("#E74B3C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Compile Error"), 0, QStringLiteral("0"), QStringLiteral("#E74B3C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Time Limit Exceeded"), 40, QStringLiteral("40"), QStringLiteral("#E74B3C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Memory Limit Exceeded"), 0, QStringLiteral("0"), QStringLiteral("#E74B3C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Output Limit Exceeded"), 0, QStringLiteral("0"), QStringLiteral("#E74B3C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("System Error"), 0, QStringLiteral("0"), QStringLiteral("#E74B3C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Skipped"), 0, QStringLiteral("0"), QStringLiteral("#E74B3C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Unknown"), 0, QStringLiteral("0"), QStringLiteral("#E74B3C"), QStringLiteral("#FFFFFF")},
            {QStringLiteral("Unknown Error"), -1, QStringLiteral("--"), QStringLiteral("#E74B3C"), QStringLiteral("#FFFFFF")},
            {QString(), -1, QStringLiteral("Judging"), QStringLiteral("#14558F"), QStringLiteral("#F2F6FF")}
        };
        for (const auto &entry : cases) {
            SubmissionVerdictModel model;
            QVERIFY(model.begin(QStringLiteral("P1001"), QStringLiteral("luogu")));
            model.observe(QStringLiteral("Finished"), entry.status, QString(),
                          QStringLiteral("P1001"), QStringLiteral("P1001"),
                          QStringLiteral("luogu"), true, entry.score);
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
