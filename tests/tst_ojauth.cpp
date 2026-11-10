#include "oj/OJAuthStore.h"

#include <QtTest>

class OJAuthTest : public QObject
{
    Q_OBJECT

private slots:
    void statesAreIsolatedByPlatform()
    {
        OJAuthStore store;
        store.setState("luogu", OJProvider::AuthState::LoggedIn, "alice");
        store.setState("mockoj", OJProvider::AuthState::Guest);

        QCOMPARE(store.stateFor("luogu"), OJProvider::AuthState::LoggedIn);
        QCOMPARE(store.userFor("luogu"), QStringLiteral("alice"));
        QCOMPARE(store.stateFor("mockoj"), OJProvider::AuthState::Guest);
        QCOMPARE(store.stateFor("atcoder"), OJProvider::AuthState::Unknown);

        store.setState("luogu", OJProvider::AuthState::LoggedOut);
        store.clearUser("luogu");
        QCOMPARE(store.stateFor("luogu"), OJProvider::AuthState::LoggedOut);
        QCOMPARE(store.stateFor("mockoj"), OJProvider::AuthState::Guest);

        store.setExternalUid("luogu", "1591127");
        QCOMPARE(store.externalUidFor("luogu"), QStringLiteral("1591127"));
        store.clearUser("luogu");
        QVERIFY(store.externalUidFor("luogu").isEmpty());
    }

    void staleAsyncResultCannotReplaceNewerRequest()
    {
        OJAuthStore store;
        const quint64 first = store.beginRequest("luogu");
        const quint64 second = store.beginRequest("luogu");

        QVERIFY(!store.isRequestCurrent("luogu", first));
        QVERIFY(store.isRequestCurrent("luogu", second));

        store.setState("luogu", OJProvider::AuthState::LoggedIn, "alice");
        QCOMPARE(store.stateFor("luogu"), OJProvider::AuthState::LoggedIn);
        QCOMPARE(store.stateFor("mockoj"), OJProvider::AuthState::Unknown);
    }
};

QTEST_MAIN(OJAuthTest)
#include "tst_ojauth.moc"
