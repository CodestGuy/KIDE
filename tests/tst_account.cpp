#include "account/KideAccountController.h"
#include "account/KideRemoteApiConfig.h"

#include <QtTest>

class KideAccountTest : public QObject
{
    Q_OBJECT

private slots:
    void usernameMatchesServerRules()
    {
        KideRemoteApiConfig config;
        KideAccountController account(&config);
        QVERIFY(!account.validateUsername(QString()));
        QVERIFY(!account.validateUsername(QStringLiteral("ab")));
        QVERIFY(!account.validateUsername(QStringLiteral("_invalid")));
        QVERIFY(!account.validateUsername(QStringLiteral("has space")));
        QVERIFY(!account.validateUsername(QStringLiteral("中文名字")));
        QVERIFY(account.validateUsername(QStringLiteral("abc")));
        QVERIFY(account.validateUsername(QStringLiteral("User_123")));
        QVERIFY(account.validateUsername(QStringLiteral("a.b-c_1")));
        QVERIFY(account.validateUsername(QString(32, QLatin1Char('a'))));
        QVERIFY(!account.validateUsername(QString(33, QLatin1Char('a'))));
    }

    void emailRules()
    {
        KideRemoteApiConfig config;
        KideAccountController account(&config);
        QVERIFY(!account.validateEmail(QString()));
        QVERIFY(!account.validateEmail(QStringLiteral("not-an-email")));
        QVERIFY(!account.validateEmail(QStringLiteral("a@b")));
        QVERIFY(!account.validateEmail(QStringLiteral("a..b@example.com")));
        QVERIFY(account.validateEmail(QStringLiteral("name+tag@example.com")));
        QVERIFY(account.validateEmail(QStringLiteral("first.last-name@example.co.uk")));
    }

    void passwordUsesUtf8Bytes()
    {
        KideRemoteApiConfig config;
        KideAccountController account(&config);
        QVERIFY(!account.validatePassword(QStringLiteral("short")));
        QVERIFY(account.validatePassword(QStringLiteral("long-enough")));
        QVERIFY(!account.validatePassword(QString(129, QLatin1Char('x'))));
        // Eight Chinese characters are 24 UTF-8 bytes and are valid.
        QVERIFY(account.validatePassword(QStringLiteral("密码密码密码密码")));
    }
};

QTEST_GUILESS_MAIN(KideAccountTest)
#include "tst_account.moc"
