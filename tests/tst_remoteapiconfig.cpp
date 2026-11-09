#include "account/KideRemoteApiConfig.h"

#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

class TestRemoteApiConfig : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void officialDefaultIgnoresLegacySettings();
    void productionRejectsOverrides();
    void developmentOverrideNormalizesHttps();
    void environmentOverridesSettings();
    void malformedEnvironmentFailsClosed();
    void arbitraryHostRequiresExplicitOverride();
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

void TestRemoteApiConfig::officialDefaultIgnoresLegacySettings()
{
    qunsetenv("KIDE_ACCOUNT_API_BASE_URL");
    qunsetenv("KIDE_ACCOUNT_API_CA_FILE");
    qunsetenv("KIDE_ACCOUNT_API_ALLOW_OVERRIDE");
    QSettings().clear();
    QSettings().setValue(QStringLiteral("kideAccount/apiBaseUrl"),
                         QStringLiteral("https://localhost:8443"));
    QSettings().setValue(QStringLiteral("kideAccount/apiCaFile"),
                         QStringLiteral("D:/old/kide-local-ca.crt"));
    QSettings().sync();

    KideRemoteApiConfig config;
    QCOMPARE(config.baseUrl(), QStringLiteral("https://api.kide-dev.com.cn"));
    QCOMPARE(config.source(), QStringLiteral("official"));
    QVERIFY(config.valid());
    QVERIFY(config.caFile().isEmpty());
    QVERIFY(config.lastError().isEmpty());
}

void TestRemoteApiConfig::productionRejectsOverrides()
{
    qunsetenv("KIDE_ACCOUNT_API_ALLOW_OVERRIDE");
    qunsetenv("KIDE_ACCOUNT_API_BASE_URL");
    QSettings().clear();
    KideRemoteApiConfig config;
    config.setBaseUrl(QStringLiteral("http://api.kide-dev.com.cn"));
    QCOMPARE(config.baseUrl(), QStringLiteral("https://api.kide-dev.com.cn"));
    QVERIFY(config.valid());
    QVERIFY(!config.lastError().isEmpty());

    config.setBaseUrl(QStringLiteral("https://evil.example.test"));
    QCOMPARE(config.baseUrl(), QStringLiteral("https://api.kide-dev.com.cn"));
    QVERIFY(!config.lastError().isEmpty());
}

void TestRemoteApiConfig::developmentOverrideNormalizesHttps()
{
    qputenv("KIDE_ACCOUNT_API_ALLOW_OVERRIDE", "1");
    qunsetenv("KIDE_ACCOUNT_API_BASE_URL");
    QSettings().clear();
    KideRemoteApiConfig config;
    config.setBaseUrl(QStringLiteral("https://kide.internal:8443/"));
    QCOMPARE(config.baseUrl(), QStringLiteral("https://kide.internal:8443"));
    QVERIFY(config.valid());
    QCOMPARE(config.source(), QStringLiteral("settings"));

    config.setBaseUrl(QStringLiteral("https://localhost:9443/v1/"));
    QCOMPARE(config.baseUrl(), QStringLiteral("https://localhost:9443/v1"));
    QVERIFY(config.valid());

    config.setBaseUrl(QStringLiteral("http://localhost:9443"));
    QCOMPARE(config.baseUrl(), QStringLiteral("https://localhost:9443/v1"));
    QVERIFY(!config.lastError().isEmpty());
    qunsetenv("KIDE_ACCOUNT_API_ALLOW_OVERRIDE");
    QSettings().clear();
}

void TestRemoteApiConfig::environmentOverridesSettings()
{
    qputenv("KIDE_ACCOUNT_API_ALLOW_OVERRIDE", "1");
    QSettings().clear();
    QSettings().setValue(QStringLiteral("kideAccount/apiBaseUrl"),
                         QStringLiteral("https://localhost:9443"));
    qputenv("KIDE_ACCOUNT_API_BASE_URL", "https://localhost:8443");
    KideRemoteApiConfig config;
    QCOMPARE(config.baseUrl(), QStringLiteral("https://localhost:8443"));
    QCOMPARE(config.source(), QStringLiteral("environment"));
    QVERIFY(config.valid());
    qunsetenv("KIDE_ACCOUNT_API_BASE_URL");
    qunsetenv("KIDE_ACCOUNT_API_ALLOW_OVERRIDE");
    QSettings().clear();
}

void TestRemoteApiConfig::malformedEnvironmentFailsClosed()
{
    qputenv("KIDE_ACCOUNT_API_ALLOW_OVERRIDE", "1");
    qputenv("KIDE_ACCOUNT_API_BASE_URL", "http://insecure.example.test");
    KideRemoteApiConfig config;
    QVERIFY(config.baseUrl().isEmpty());
    QVERIFY(!config.valid());
    QVERIFY(!config.lastError().isEmpty());
    qunsetenv("KIDE_ACCOUNT_API_BASE_URL");
    qunsetenv("KIDE_ACCOUNT_API_ALLOW_OVERRIDE");
}

void TestRemoteApiConfig::arbitraryHostRequiresExplicitOverride()
{
    qunsetenv("KIDE_ACCOUNT_API_ALLOW_OVERRIDE");
    qunsetenv("KIDE_ACCOUNT_API_BASE_URL");
    QSettings().clear();
    qputenv("KIDE_ACCOUNT_API_BASE_URL", "https://accounts.example.test");
    KideRemoteApiConfig config;
    QCOMPARE(config.baseUrl(), QStringLiteral("https://api.kide-dev.com.cn"));
    QVERIFY(config.valid());

    qputenv("KIDE_ACCOUNT_API_ALLOW_OVERRIDE", "1");
    KideRemoteApiConfig devConfig;
    QCOMPARE(devConfig.baseUrl(), QStringLiteral("https://accounts.example.test"));
    QVERIFY(devConfig.valid());
    qunsetenv("KIDE_ACCOUNT_API_ALLOW_OVERRIDE");
    qunsetenv("KIDE_ACCOUNT_API_BASE_URL");
    QSettings().clear();
}

QTEST_GUILESS_MAIN(TestRemoteApiConfig)
#include "tst_remoteapiconfig.moc"
