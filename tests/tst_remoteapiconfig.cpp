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

    config.setBaseUrl(QStringLiteral("https://localhost:9443/v1/"));
    QCOMPARE(config.baseUrl(), QStringLiteral("https://localhost:9443/v1"));
    QVERIFY(config.valid());
}

void TestRemoteApiConfig::environmentOverridesSettings()
{
    QSettings().clear();
    QSettings().setValue(QStringLiteral("kideAccount/apiBaseUrl"),
                         QStringLiteral("https://localhost:9443"));
    qputenv("KIDE_ACCOUNT_API_BASE_URL", "https://localhost:8443");
    KideRemoteApiConfig config;
    QCOMPARE(config.baseUrl(), QStringLiteral("https://localhost:8443"));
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

void TestRemoteApiConfig::arbitraryHostRequiresExplicitOverride()
{
    qunsetenv("KIDE_ACCOUNT_API_BASE_URL");
    qunsetenv("KIDE_ACCOUNT_API_ALLOW_OVERRIDE");
    QSettings().clear();
    KideRemoteApiConfig config;
    config.setBaseUrl(QStringLiteral("https://accounts.example.test"));
    QVERIFY(config.baseUrl().isEmpty());
    QVERIFY(!config.valid());
    QVERIFY(!config.lastError().isEmpty());

    qputenv("KIDE_ACCOUNT_API_ALLOW_OVERRIDE", "1");
    config.setBaseUrl(QStringLiteral("https://accounts.example.test"));
    QCOMPARE(config.baseUrl(), QStringLiteral("https://accounts.example.test"));
    QVERIFY(config.valid());
    qunsetenv("KIDE_ACCOUNT_API_ALLOW_OVERRIDE");
    QSettings().clear();
}

QTEST_GUILESS_MAIN(TestRemoteApiConfig)
#include "tst_remoteapiconfig.moc"
