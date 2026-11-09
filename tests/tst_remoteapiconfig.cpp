#include "account/KideRemoteApiConfig.h"

#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

class TestRemoteApiConfig : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void defaultsAndRejectsPlainHttp();
    void acceptsOnlyHttpsAndNormalizes();
    void environmentOverridesSettings();
    void malformedEnvironmentFailsClosed();
};

void TestRemoteApiConfig::initTestCase()
{
    QCoreApplication::setOrganizationName(QStringLiteral("KIDE-Test"));
    QCoreApplication::setApplicationName(QStringLiteral("KIDE-Test"));
    QSettings::setDefaultFormat(QSettings::IniFormat);
    static QTemporaryDir settingsDir;
    QVERIFY(settingsDir.isValid());
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope,
                       settingsDir.path());
}

void TestRemoteApiConfig::defaultsAndRejectsPlainHttp()
{
    qunsetenv("KIDE_ACCOUNT_API_BASE_URL");
    qunsetenv("KIDE_ACCOUNT_API_CA_FILE");
    QSettings().clear();
    KideRemoteApiConfig config;
    QVERIFY(config.baseUrl().isEmpty());
    QVERIFY(!config.valid());
    config.setBaseUrl(QStringLiteral("http://kide.internal:8443"));
    QVERIFY(config.baseUrl().isEmpty());
    QVERIFY(!config.lastError().isEmpty());
}

void TestRemoteApiConfig::acceptsOnlyHttpsAndNormalizes()
{
    qunsetenv("KIDE_ACCOUNT_API_BASE_URL");
    QSettings().clear();
    KideRemoteApiConfig config;
    config.setBaseUrl(QStringLiteral("https://kide.internal:8443/"));
    QCOMPARE(config.baseUrl(), QStringLiteral("https://kide.internal:8443"));
    QVERIFY(config.valid());
    QCOMPARE(config.source(), QStringLiteral("settings"));

    config.setBaseUrl(QStringLiteral("https://api.example.test/v1/"));
    QCOMPARE(config.baseUrl(), QStringLiteral("https://api.example.test/v1"));
    QVERIFY(config.valid());
}

void TestRemoteApiConfig::environmentOverridesSettings()
{
    QSettings().clear();
    QSettings().setValue(QStringLiteral("kideAccount/apiBaseUrl"),
                         QStringLiteral("https://settings.example.test"));
    qputenv("KIDE_ACCOUNT_API_BASE_URL", "https://env.example.test");
    KideRemoteApiConfig config;
    QCOMPARE(config.baseUrl(), QStringLiteral("https://env.example.test"));
    QCOMPARE(config.source(), QStringLiteral("environment"));
    QVERIFY(config.valid());
    qunsetenv("KIDE_ACCOUNT_API_BASE_URL");
}

void TestRemoteApiConfig::malformedEnvironmentFailsClosed()
{
    qputenv("KIDE_ACCOUNT_API_BASE_URL", "http://insecure.example.test");
    KideRemoteApiConfig config;
    QVERIFY(config.baseUrl().isEmpty());
    QVERIFY(!config.valid());
    QVERIFY(!config.lastError().isEmpty());
    qunsetenv("KIDE_ACCOUNT_API_BASE_URL");
}

QTEST_GUILESS_MAIN(TestRemoteApiConfig)
#include "tst_remoteapiconfig.moc"
