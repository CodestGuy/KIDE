#include "account/KideAccountController.h"
#include "account/KideRemoteApiConfig.h"
#include "solved/SolvedProblemsRepository.h"
#include "topics/TopicGraphModel.h"
#include "topics/TopicSheetService.h"

#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTest>

// Optional end-to-end integration test.  It is skipped unless a local/test
// KIDE API and a real test account are supplied through environment variables:
//
//   KIDE_TOPIC_TEST_BASE=https://127.0.0.1:18443
//   KIDE_TOPIC_TEST_CA=D:/path/to/cert.pem
//   KIDE_TOPIC_TEST_USER=...
//   KIDE_TOPIC_TEST_PASSWORD=...
//
// The test never bundles credentials and never runs against production by
// default.
class TestTopicService : public QObject
{
    Q_OBJECT

private slots:
    void loginSyncAndCache()
    {
        const QString base = qEnvironmentVariable("KIDE_TOPIC_TEST_BASE").trimmed();
        const QString ca = qEnvironmentVariable("KIDE_TOPIC_TEST_CA").trimmed();
        const QString user = qEnvironmentVariable("KIDE_TOPIC_TEST_USER").trimmed();
        const QString password = qEnvironmentVariable("KIDE_TOPIC_TEST_PASSWORD");
        if (base.isEmpty() || user.isEmpty() || password.isEmpty())
            QSKIP("No test KIDE API/account configured");

        qputenv("KIDE_ACCOUNT_API_ALLOW_OVERRIDE", "1");
        qputenv("KIDE_ACCOUNT_API_BASE_URL", base.toUtf8());
        if (!ca.isEmpty())
            qputenv("KIDE_ACCOUNT_API_CA_FILE", ca.toUtf8());
        else
            qunsetenv("KIDE_ACCOUNT_API_CA_FILE");

        KideRemoteApiConfig config;
        QCOMPARE(config.baseUrl(), base);

        KideAccountController account(&config);
        account.load();
        QSignalSpy loggedIn(&account, &KideAccountController::loginSucceeded);
        QSignalSpy failed(&account, &KideAccountController::loginFailed);
        account.login(user, password);
        QVERIFY2(loggedIn.wait(10000) || !failed.isEmpty(),
                 qPrintable(account.lastError()));
        QVERIFY(account.loggedIn());
        QVERIFY(!account.currentUserId().isEmpty());
        QVERIFY(!account.authTokenForSync().isEmpty());

        TopicSheetService service(&account, &config);
        QSignalSpy ready(&service, &TopicSheetService::readyChanged);
        service.sync();
        QTRY_VERIFY_WITH_TIMEOUT(service.ready(), 15000);
        QTRY_VERIFY_WITH_TIMEOUT(service.source() == QStringLiteral("server")
                                 || service.source() == QStringLiteral("cache"),
                                 15000);
        // The service first publishes its cached fallback.  Wait for the
        // versioned server tree, which is the purpose of this integration test.
        QTRY_COMPARE_WITH_TIMEOUT(service.graph()->rowCount(), 98, 15000);
        QCOMPARE(service.graph()->sheetName(), QStringLiteral("CSP-J"));
        QCOMPARE(service.error(), QString());

        auto *solved = qobject_cast<SolvedProblemsRepository *>(
            account.solvedProblems());
        QVERIFY(solved != nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(solved->ready(), 15000);
        QVERIFY(solved->isSolved(QStringLiteral("luogu"), QStringLiteral("P1002")));

        const QString cachePath =
            QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
            + QStringLiteral("/topic-sheets/system-csp-j.json");
        QVERIFY2(QFile::exists(cachePath), qPrintable(cachePath));
    }
};

QTEST_MAIN(TestTopicService)
#include "tst_topicservice.moc"
