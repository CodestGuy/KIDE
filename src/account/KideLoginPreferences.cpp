#include "account/KideLoginPreferences.h"

#include "account/KideCredentialStore.h"
#include "account/KideRemoteApiConfig.h"

#include <QDir>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

namespace {
constexpr auto kRememberAccountKey = "Login/RememberAccount";
constexpr auto kRememberPasswordKey = "Login/RememberPassword";
constexpr auto kRememberedUsernameKey = "Login/RememberedUsername";

QString settingsPath()
{
    const QString directory =
        QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (!directory.isEmpty())
        QDir().mkpath(directory);
    return QDir(directory).filePath(QStringLiteral("settings.ini"));
}
}

KideLoginPreferences::KideLoginPreferences(KideRemoteApiConfig *config,
                                           QObject *parent)
    : QObject(parent)
    , m_config(config)
{
    load();
}

void KideLoginPreferences::load()
{
    QSettings settings(settingsPath(), QSettings::IniFormat);
    m_rememberAccount = settings.value(QString::fromLatin1(kRememberAccountKey),
                                       false).toBool();
    m_rememberPassword = settings.value(QString::fromLatin1(kRememberPasswordKey),
                                        false).toBool();
    m_rememberedUsername =
        settings.value(QString::fromLatin1(kRememberedUsernameKey)).toString().trimmed();
    if (!m_rememberAccount || m_rememberedUsername.isEmpty()) {
        m_rememberPassword = false;
        if (m_rememberedUsername.isEmpty())
            m_rememberAccount = false;
    }
}

void KideLoginPreferences::save()
{
    QSettings settings(settingsPath(), QSettings::IniFormat);
    settings.setValue(QString::fromLatin1(kRememberAccountKey), m_rememberAccount);
    settings.setValue(QString::fromLatin1(kRememberPasswordKey), m_rememberPassword);
    if (m_rememberAccount && !m_rememberedUsername.isEmpty())
        settings.setValue(QString::fromLatin1(kRememberedUsernameKey),
                          m_rememberedUsername);
    else
        settings.remove(QString::fromLatin1(kRememberedUsernameKey));
    settings.sync();
}

void KideLoginPreferences::setRememberAccount(bool remember)
{
    if (m_rememberAccount == remember)
        return;
    m_rememberAccount = remember;
    if (!remember) {
        if (!m_rememberedUsername.isEmpty())
            KideCredentialStore::remove(credentialTarget(m_rememberedUsername));
        m_rememberedUsername.clear();
        m_rememberPassword = false;
        emit rememberedUsernameChanged();
        emit rememberPasswordChanged();
    }
    save();
    emit rememberAccountChanged();
}

void KideLoginPreferences::setRememberPassword(bool remember)
{
    if (remember && !m_rememberAccount) {
        m_rememberAccount = true;
        emit rememberAccountChanged();
    }
    if (m_rememberPassword == remember) {
        save();
        return;
    }
    m_rememberPassword = remember;
    if (!remember && !m_rememberedUsername.isEmpty())
        KideCredentialStore::remove(credentialTarget(m_rememberedUsername));
    save();
    emit rememberPasswordChanged();
}

QString KideLoginPreferences::credentialTarget(const QString &username) const
{
    const QString authority = QUrl(m_config ? m_config->baseUrl() : QString())
                                  .authority();
    const QString server = authority.isEmpty() ? QStringLiteral("default")
                                               : authority;
    return QStringLiteral("KIDE/login/password/%1/%2").arg(server, username.trimmed());
}

QString KideLoginPreferences::passwordFor(const QString &username) const
{
    const QString normalized = username.trimmed();
    if (!m_rememberPassword || normalized.isEmpty()
        || normalized != m_rememberedUsername) {
        return {};
    }
    QByteArray secret = KideCredentialStore::read(credentialTarget(normalized));
    if (secret.isEmpty())
        return {};
    const QString password = QString::fromUtf8(secret);
    secret.fill('\0');
    return password;
}

bool KideLoginPreferences::commitLogin(const QString &username,
                                       const QString &password,
                                       bool rememberAccount,
                                       bool rememberPassword)
{
    const QString normalized = username.trimmed();
    if (normalized.isEmpty())
        return false;
    rememberPassword = rememberPassword && rememberAccount;

    if (m_rememberedUsername != normalized && !m_rememberedUsername.isEmpty())
        KideCredentialStore::remove(credentialTarget(m_rememberedUsername));

    m_rememberAccount = rememberAccount;
    m_rememberPassword = rememberPassword;
    m_rememberedUsername = rememberAccount ? normalized : QString();

    bool ok = true;
    if (rememberPassword) {
        QByteArray secret = password.toUtf8();
        ok = KideCredentialStore::write(credentialTarget(normalized), normalized, secret);
        secret.fill('\0');
        if (!ok) {
            m_rememberPassword = false;
            setLastError(QStringLiteral("无法保存密码：系统凭据存储不可用。"));
        } else {
            setLastError({});
        }
    } else {
        KideCredentialStore::remove(credentialTarget(normalized));
        setLastError({});
    }

    save();
    emit rememberAccountChanged();
    emit rememberPasswordChanged();
    emit rememberedUsernameChanged();
    return ok;
}

void KideLoginPreferences::forgetPassword(const QString &username)
{
    const QString normalized = username.trimmed();
    if (!normalized.isEmpty())
        KideCredentialStore::remove(credentialTarget(normalized));
    if (!m_rememberedUsername.isEmpty()
        && normalized == m_rememberedUsername) {
        m_rememberPassword = false;
        save();
        emit rememberPasswordChanged();
    }
}

void KideLoginPreferences::forgetAccount()
{
    setRememberAccount(false);
    setLastError({});
}

void KideLoginPreferences::setLastError(const QString &error)
{
    if (m_lastError == error)
        return;
    m_lastError = error;
    emit lastErrorChanged();
}
