#include "account/KideLocalAccountManager.h"

#include <QtTest>

class KideAccountTest : public QObject
{
    Q_OBJECT

private slots:
    void asciiValidation()
    {
        KideLocalAccountManager account;
        QVERIFY(!account.validate(QString()));
        QVERIFY(!account.validate(QStringLiteral("A B")));
        QVERIFY(!account.validate(QStringLiteral("中文")));
        QVERIFY(!account.validate(QStringLiteral("line\nbreak")));
        QVERIFY(account.validate(QStringLiteral("User_123")));
        QVERIFY(account.validate(QStringLiteral("abc!123")));
        QVERIFY(account.validate(QStringLiteral("!@#$%^&*()-+=.?")));
    }

    void emptyAndInvalidLoginAreRejected()
    {
        KideLocalAccountManager account;
        QVERIFY(!account.login(QString(), QStringLiteral("abc!123")));
        QCOMPARE(account.lastError(), QStringLiteral("请输入用户名"));
        QVERIFY(!account.login(QStringLiteral("User_123"), QString()));
        QCOMPARE(account.lastError(), QStringLiteral("请输入密码"));
        QVERIFY(!account.login(QStringLiteral("中文"), QStringLiteral("abc!123")));
        QCOMPARE(account.lastError(), QStringLiteral("用户名或密码包含不支持的字符"));
        QVERIFY(!account.loggedIn());
    }
};

QTEST_MAIN(KideAccountTest)
#include "tst_account.moc"
