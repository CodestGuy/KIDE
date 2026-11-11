#include "account/KideCredentialStore.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <wincred.h>
#include <string>
#endif

namespace KideCredentialStore {

bool write(const QString &target, const QString &username, const QByteArray &secret)
{
#ifdef Q_OS_WIN
    if (target.isEmpty() || username.isEmpty())
        return false;
    const std::wstring targetName = target.toStdWString();
    const std::wstring userName = username.toStdWString();
    CREDENTIALW credential{};
    credential.Type = CRED_TYPE_GENERIC;
    credential.TargetName = const_cast<LPWSTR>(targetName.c_str());
    credential.UserName = const_cast<LPWSTR>(userName.c_str());
    credential.CredentialBlobSize = static_cast<DWORD>(secret.size());
    credential.CredentialBlob = reinterpret_cast<LPBYTE>(
        const_cast<char *>(secret.constData()));
    credential.Persist = CRED_PERSIST_LOCAL_MACHINE;
    return CredWriteW(&credential, 0) == TRUE;
#else
    Q_UNUSED(target);
    Q_UNUSED(username);
    Q_UNUSED(secret);
    return false;
#endif
}

QByteArray read(const QString &target, QString *username, bool *ok)
{
    if (ok)
        *ok = false;
#ifdef Q_OS_WIN
    if (target.isEmpty())
        return {};
    const std::wstring targetName = target.toStdWString();
    PCREDENTIALW credential = nullptr;
    if (!CredReadW(targetName.c_str(), CRED_TYPE_GENERIC, 0, &credential)
        || !credential) {
        return {};
    }
    if (ok)
        *ok = true;
    if (username) {
        *username = credential->UserName
            ? QString::fromWCharArray(credential->UserName) : QString();
    }
    QByteArray blob;
    if (credential->CredentialBlob && credential->CredentialBlobSize > 0) {
        blob = QByteArray(reinterpret_cast<const char *>(credential->CredentialBlob),
                          static_cast<int>(credential->CredentialBlobSize));
    }
    CredFree(credential);
    return blob;
#else
    Q_UNUSED(target);
    Q_UNUSED(username);
    return {};
#endif
}

bool remove(const QString &target)
{
#ifdef Q_OS_WIN
    if (target.isEmpty())
        return false;
    const std::wstring targetName = target.toStdWString();
    if (CredDeleteW(targetName.c_str(), CRED_TYPE_GENERIC, 0))
        return true;
    return GetLastError() == ERROR_NOT_FOUND;
#else
    Q_UNUSED(target);
    return false;
#endif
}

} // namespace KideCredentialStore
