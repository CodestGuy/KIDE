#pragma once

#include <QByteArray>
#include <QString>

// Small shared wrapper around Windows Credential Manager generic credentials.
// Used for the KIDE session token and for the separately namespaced remembered
// login password.  Plaintext never goes to QSettings or ordinary files.
namespace KideCredentialStore {

bool write(const QString &target, const QString &username, const QByteArray &secret);
QByteArray read(const QString &target, QString *username = nullptr, bool *ok = nullptr);
bool remove(const QString &target);

} // namespace KideCredentialStore
