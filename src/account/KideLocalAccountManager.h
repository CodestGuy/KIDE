#pragma once

#include <QObject>
#include <QString>

// Local-only KIDE account front end.  This is intentionally not an online
// identity provider: non-empty, ASCII-only fields are accepted for the current
// UI/demo login.  The OJ account/session system is completely separate.
class KideLocalAccountManager : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString username READ username NOTIFY credentialsChanged)
    Q_PROPERTY(QString password READ password NOTIFY credentialsChanged)
    Q_PROPERTY(bool credentialsLoaded READ credentialsLoaded NOTIFY credentialsLoadedChanged)
    Q_PROPERTY(bool loggedIn READ loggedIn NOTIFY loginStateChanged)
    Q_PROPERTY(QString currentUser READ currentUser NOTIFY loginStateChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)
    Q_PROPERTY(bool passwordStored READ passwordStored NOTIFY credentialsChanged)

public:
    explicit KideLocalAccountManager(QObject *parent = nullptr);

    QString username() const { return m_username; }
    QString password() const { return m_password; }
    bool credentialsLoaded() const { return m_credentialsLoaded; }
    bool loggedIn() const { return m_loggedIn; }
    QString currentUser() const { return m_currentUser; }
    QString lastError() const { return m_lastError; }
    bool passwordStored() const { return m_passwordStored; }

    // Called after the startup animation has begun; the operation is local,
    // bounded and does not access the network.
    Q_INVOKABLE void load();
    Q_INVOKABLE bool login(const QString &username, const QString &password);
    Q_INVOKABLE bool validate(const QString &value) const;

signals:
    void credentialsChanged();
    void credentialsLoadedChanged();
    void loginStateChanged();
    void lastErrorChanged();

private:
    void setLastError(const QString &error);
    bool readSavedCredential(QString *username, QString *password) const;
    bool savePassword(const QString &password) const;
    void deleteSavedPassword() const;

    QString m_username;
    QString m_password;
    QString m_currentUser;
    QString m_lastError;
    bool m_credentialsLoaded = false;
    bool m_loggedIn = false;
    bool m_passwordStored = false;
};
