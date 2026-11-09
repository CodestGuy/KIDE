#include "account/KideRemoteApiConfig.h"

#include <QFileInfo>
#include <QSettings>
#include <QUrl>

namespace {
const QString kBaseUrlKey = QStringLiteral("kideAccount/apiBaseUrl");
const QString kCaFileKey = QStringLiteral("kideAccount/apiCaFile");
const char kBaseUrlEnvironment[] = "KIDE_ACCOUNT_API_BASE_URL";
const char kCaFileEnvironment[] = "KIDE_ACCOUNT_API_CA_FILE";
const char kAllowOverrideEnvironment[] = "KIDE_ACCOUNT_API_ALLOW_OVERRIDE";
constexpr auto kOfficialBaseUrl = "https://api.kide-dev.com.cn";
constexpr auto kOfficialHost = "api.kide-dev.com.cn";

bool allowOverride()
{
    return qEnvironmentVariable(kAllowOverrideEnvironment).trimmed() == QStringLiteral("1");
}

bool isOfficialHost(const QString &host)
{
    return host.compare(QString::fromLatin1(kOfficialHost), Qt::CaseInsensitive) == 0;
}

QString normalizeHttpsBaseUrl(const QString &raw, QString *error)
{
    const QString trimmed = raw.trimmed();
    if (trimmed.isEmpty()) {
        if (error)
            error->clear();
        return {};
    }

    const QUrl url(trimmed, QUrl::StrictMode);
    if (!url.isValid() || url.scheme().compare(QStringLiteral("https"), Qt::CaseInsensitive) != 0) {
        if (error)
            *error = QStringLiteral("API 地址必须使用 https://");
        return {};
    }
    if (url.host().isEmpty()) {
        if (error)
            *error = QStringLiteral("API 地址缺少主机名");
        return {};
    }
    if (!url.userInfo().isEmpty() || !url.query().isEmpty() || !url.fragment().isEmpty()) {
        if (error)
            *error = QStringLiteral("API 基础地址不能包含用户信息、查询参数或片段");
        return {};
    }

    if (!allowOverride() && !isOfficialHost(url.host())) {
        if (error)
            *error = QStringLiteral("发布版只允许连接官方 KIDE 账号服务器");
        return {};
    }

    QString normalized = url.toString(QUrl::FullyEncoded);
    while (normalized.endsWith(QLatin1Char('/')))
        normalized.chop(1);
    if (normalized.isEmpty()) {
        if (error)
            *error = QStringLiteral("API 地址为空");
        return {};
    }
    if (error)
        error->clear();
    return normalized;
}
}

KideRemoteApiConfig::KideRemoteApiConfig(QObject *parent)
    : QObject(parent)
{
    reload();
}

void KideRemoteApiConfig::setBaseUrl(const QString &value)
{
    if (!allowOverride()) {
        setLastError(QStringLiteral("当前发布版固定使用官方 KIDE 账号服务，禁止覆盖 API 地址"));
        return;
    }
    if (m_environmentOverride) {
        setLastError(QStringLiteral("API 地址当前由环境变量 KIDE_ACCOUNT_API_BASE_URL 覆盖"));
        return;
    }

    QString error;
    const QString normalized = normalizeHttpsBaseUrl(value, &error);
    if (!error.isEmpty()) {
        setLastError(error);
        return;
    }

    QSettings settings;
    if (normalized.isEmpty())
        settings.remove(kBaseUrlKey);
    else
        settings.setValue(kBaseUrlKey, normalized);
    settings.sync();
    const QString applied = normalized.isEmpty()
        ? QString::fromLatin1(kOfficialBaseUrl)
        : normalized;
    applyBaseUrl(applied, normalized.isEmpty() ? QStringLiteral("official")
                                               : QStringLiteral("settings"));
}

void KideRemoteApiConfig::setCaFile(const QString &value)
{
    if (!allowOverride()) {
        setLastError(QStringLiteral("当前发布版使用系统可信 CA，禁止配置自定义 CA"));
        return;
    }
    const QString trimmed = value.trimmed();
    if (!trimmed.isEmpty() && !QFileInfo::exists(trimmed)) {
        setLastError(QStringLiteral("API CA 文件不存在"));
        return;
    }
    QSettings settings;
    if (trimmed.isEmpty())
        settings.remove(kCaFileKey);
    else
        settings.setValue(kCaFileKey, trimmed);
    settings.sync();
    applyCaFile(trimmed);
}

void KideRemoteApiConfig::reload()
{
    const bool override = allowOverride();
    m_environmentOverride = false;

    if (!override) {
        // Production rule: the compiled official endpoint wins.  Legacy
        // QSettings/environment values (including localhost and the internal
        // CA) are deliberately ignored so an old tunnel test cannot redirect
        // a released client.
        applyBaseUrl(QString::fromLatin1(kOfficialBaseUrl), QStringLiteral("official"));
        setLastError({});
        applyCaFile({});
        updateValidity();
        return;
    }

    const QString envBase = qEnvironmentVariable(kBaseUrlEnvironment).trimmed();
    m_environmentOverride = !envBase.isEmpty();
    if (m_environmentOverride) {
        QString error;
        const QString normalized = normalizeHttpsBaseUrl(envBase, &error);
        if (!error.isEmpty()) {
            setLastError(error);
            applyBaseUrl({}, QStringLiteral("environment"));
        } else {
            applyBaseUrl(normalized, QStringLiteral("environment"));
        }
    } else {
        QSettings settings;
        QString error;
        const QString normalized = normalizeHttpsBaseUrl(
            settings.value(kBaseUrlKey).toString(), &error);
        if (!error.isEmpty()) {
            setLastError(error);
            applyBaseUrl({}, QStringLiteral("settings"));
        } else if (normalized.isEmpty()) {
            applyBaseUrl(QString::fromLatin1(kOfficialBaseUrl), QStringLiteral("official"));
        } else {
            applyBaseUrl(normalized, QStringLiteral("settings"));
        }
    }

    const QString envCa = qEnvironmentVariable(kCaFileEnvironment).trimmed();
    applyCaFile(!envCa.isEmpty() ? envCa : QSettings().value(kCaFileKey).toString());
    updateValidity();
}

void KideRemoteApiConfig::applyBaseUrl(const QString &value, const QString &source)
{
    if (m_baseUrl == value && m_source == source) {
        updateValidity();
        return;
    }
    m_baseUrl = value;
    m_source = source;
    emit baseUrlChanged();
    emit sourceChanged();
    updateValidity();
}

void KideRemoteApiConfig::applyCaFile(const QString &value)
{
    if (m_caFile == value)
        return;
    m_caFile = value;
    emit caFileChanged();
}

void KideRemoteApiConfig::setLastError(const QString &error)
{
    if (m_lastError == error)
        return;
    m_lastError = error;
    emit lastErrorChanged();
}

void KideRemoteApiConfig::updateValidity()
{
    const bool next = !m_baseUrl.isEmpty()
        && QUrl(m_baseUrl).scheme().compare(QStringLiteral("https"), Qt::CaseInsensitive) == 0;
    if (m_valid == next)
        return;
    m_valid = next;
    emit validityChanged();
}
