#include "account/KideLocalAccountManager.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>

#ifdef Q_OS_WIN
#include <windows.h>
#include <wincred.h>
#endif

namespace {
const QString kUsernameKey = QStringLiteral("kideAccount/username");
const QString kCredentialTarget = QStringLiteral("KIDE/local-account/password");

bool isAllowedAscii(const QString &value)
{
    if (value.isEmpty())
        return false;
    for (const QChar ch : value) {
        const ushort code = ch.unicode();
        if (code < 0x21 || code > 0x7E)
            return false;
    }
    return true;
}

QStringList accountSettingsFilePaths()
{
    QStringList paths;
    const auto append = [&paths](const QString &path) {
        if (path.isEmpty())
            return;
        const QString normalized = QDir::cleanPath(path);
        if (!paths.contains(normalized, Qt::CaseInsensitive))
            paths.append(normalized);
    };

    // Use the same settings.ini mirrors as the rest of KIDE.  Only the
    // non-secret username is written here; the password is never in this file.
    append(QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
               .filePath(QStringLiteral("settings.ini")));
    append(QDir(qEnvironmentVariable("LOCALAPPDATA"))
               .filePath(QStringLiteral("KIDE/KIDE/settings.ini")));
    append(QDir(qEnvironmentVariable("APPDATA"))
               .filePath(QStringLiteral("KIDE/KIDE/settings.ini")));
    append(QDir(qEnvironmentVariable("USERPROFILE"))
               .filePath(QStringLiteral("AppData/LocalLow/KIDE/KIDE/settings.ini")));
    return paths;
}

QString loadSavedUsername()
{
    QString username;
    QDateTime newest;
    for (const QString &path : accountSettingsFilePaths()) {
        const QFileInfo info(path);
        if (!info.exists())
            continue;
        QSettings settings(path, QSettings::IniFormat);
        if (!settings.contains(kUsernameKey))
            continue;
        const QDateTime modified = info.lastModified();
        if (!newest.isValid() || modified > newest) {
            newest = modified;
            username = settings.value(kUsernameKey).toString();
        }
    }
    return username;
}

void saveUsername(const QString &username)
{
    for (const QString &path : accountSettingsFilePaths()) {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QSettings settings(path, QSettings::IniFormat);
        settings.setValue(kUsernameKey, username);
        settings.sync();
    }
}
}

KideLocalAccountManager::KideLocalAccountManager(QObject *parent)
    : QObject(parent)
{
}

void KideLocalAccountManager::load()
{
    if (m_credentialsLoaded)
        return;

    m_username = loadSavedUsername();

    QString credentialUser;
    QString credentialPassword;
    if (readSavedCredential(&credentialUser, &credentialPassword)) {
        // Credential Manager also records the account name.  It is a safe
        // fallback for the non-secret username if the QSettings file was not
        // writable (for example under a restricted deployment).
        if (m_username.isEmpty() && isAllowedAscii(credentialUser))
            m_username = credentialUser;
        if ((m_username.isEmpty() || m_username == credentialUser)
            && isAllowedAscii(m_username)) {
            m_password = credentialPassword;
            m_passwordStored = true;
        }
    }
    m_credentialsLoaded = true;
    emit credentialsLoadedChanged();
    emit credentialsChanged();
}

bool KideLocalAccountManager::login(const QString &username, const QString &password)
{
    setLastError({});
    if (username.isEmpty()) {
        setLastError(QStringLiteral("请输入用户名"));
        return false;
    }
    if (password.isEmpty()) {
        setLastError(QStringLiteral("请输入密码"));
        return false;
    }
    if (!validate(username) || !validate(password)) {
        setLastError(QStringLiteral("用户名或密码包含不支持的字符"));
        return false;
    }

    saveUsername(username);
    m_username = username;
    m_password = password;
    m_passwordStored = savePassword(password);
    if (!m_passwordStored)
        deleteSavedPassword();
    m_currentUser = username;
    m_loggedIn = true;
    m_credentialsLoaded = true;
    emit credentialsChanged();
    emit loginStateChanged();
    return true;
}

bool KideLocalAccountManager::validate(const QString &value) const
{
    return isAllowedAscii(value);
}

void KideLocalAccountManager::setLastError(const QString &error)
{
    if (m_lastError == error)
        return;
    m_lastError = error;
    emit lastErrorChanged();
}

bool KideLocalAccountManager::readSavedCredential(QString *username,
                                                  QString *password) const
{
#ifdef Q_OS_WIN
    PCREDENTIALW credential = nullptr;
    if (!CredReadW(reinterpret_cast<LPCWSTR>(kCredentialTarget.utf16()),
                   CRED_TYPE_GENERIC, 0, &credential)
        || !credential)
        return false;

    bool ok = false;
    if (credential->UserName)
        *username = QString::fromWCharArray(credential->UserName);
    if (credential->CredentialBlob && credential->CredentialBlobSize > 0) {
        const QByteArray blob(reinterpret_cast<const char *>(credential->CredentialBlob),
                              int(credential->CredentialBlobSize));
        const QString value = QString::fromUtf8(blob);
        if (!value.isEmpty()) {
            *password = value;
            ok = true;
        }
    }
    CredFree(credential);
    return ok;
#else
    Q_UNUSED(username);
    Q_UNUSED(password);
    return false;
#endif
}

bool KideLocalAccountManager::savePassword(const QString &password) const
{
#ifdef Q_OS_WIN
    const QByteArray blob = password.toUtf8();
    std::wstring target = kCredentialTarget.toStdWString();
    std::wstring user = m_username.toStdWString();

    CREDENTIALW credential{};
    credential.Type = CRED_TYPE_GENERIC;
    credential.TargetName = target.data();
    credential.UserName = user.data();
    credential.CredentialBlobSize = static_cast<DWORD>(blob.size());
    credential.CredentialBlob = reinterpret_cast<LPBYTE>(const_cast<char *>(blob.constData()));
    credential.Persist = CRED_PERSIST_LOCAL_MACHINE;

    const BOOL ok = CredWriteW(&credential, 0);
    SecureZeroMemory(const_cast<char *>(blob.constData()), size_t(blob.size()));
    return ok == TRUE;
#else
    Q_UNUSED(password);
    return false;
#endif
}

void KideLocalAccountManager::deleteSavedPassword() const
{
#ifdef Q_OS_WIN
    CredDeleteW(reinterpret_cast<LPCWSTR>(kCredentialTarget.utf16()),
                CRED_TYPE_GENERIC, 0);
#endif
}
