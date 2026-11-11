#pragma once

#include <QObject>
#include <QString>

class KideRemoteApiConfig;

// Remembered KIDE login form values.  The username and checkbox state live in
// QSettings; the password lives only in Windows Credential Manager under a
// namespace separate from KIDE/session/token.  This object never authenticates
// automatically.
class KideLoginPreferences : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool rememberAccount READ rememberAccount WRITE setRememberAccount
                   NOTIFY rememberAccountChanged)
    Q_PROPERTY(bool rememberPassword READ rememberPassword WRITE setRememberPassword
                   NOTIFY rememberPasswordChanged)
    Q_PROPERTY(QString rememberedUsername READ rememberedUsername
                   NOTIFY rememberedUsernameChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit KideLoginPreferences(KideRemoteApiConfig *config,
                                  QObject *parent = nullptr);

    bool rememberAccount() const { return m_rememberAccount; }
    bool rememberPassword() const { return m_rememberPassword; }
    QString rememberedUsername() const { return m_rememberedUsername; }
    QString lastError() const { return m_lastError; }

    void setRememberAccount(bool remember);
    void setRememberPassword(bool remember);

    // Returns the saved password only when the username exactly matches the
    // remembered account.  An unavailable Credential Manager yields empty.
    Q_INVOKABLE QString passwordFor(const QString &username) const;
    // Called only after the server has confirmed the login.
    Q_INVOKABLE bool commitLogin(const QString &username, const QString &password,
                                 bool rememberAccount, bool rememberPassword);
    Q_INVOKABLE void forgetPassword(const QString &username);
    Q_INVOKABLE void forgetAccount();

signals:
    void rememberAccountChanged();
    void rememberPasswordChanged();
    void rememberedUsernameChanged();
    void lastErrorChanged();

private:
    void load();
    void save();
    QString credentialTarget(const QString &username) const;
    void setLastError(const QString &error);

    KideRemoteApiConfig *m_config = nullptr;
    bool m_rememberAccount = false;
    bool m_rememberPassword = false;
    QString m_rememberedUsername;
    QString m_lastError;
};
