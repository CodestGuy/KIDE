#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QObject>
#include <QPointer>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;
class KideRemoteApiConfig;

// Asynchronous, server-authoritative KIDE account state.  It never treats a
// local username/password check or a cached token as proof of authentication:
// the server's /v1/auth/login, /v1/auth/me, or /v1/auth/logout response decides.
class KideAccountController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString username READ username NOTIFY usernameChanged)
    Q_PROPERTY(QString currentUser READ currentUser NOTIFY sessionChanged)
    Q_PROPERTY(QString email READ email NOTIFY sessionChanged)
    Q_PROPERTY(bool emailVerified READ emailVerified NOTIFY sessionChanged)
    Q_PROPERTY(bool loggedIn READ loggedIn NOTIFY sessionChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool credentialsLoaded READ credentialsLoaded NOTIFY credentialsLoadedChanged)
    Q_PROPERTY(bool sessionAvailable READ sessionAvailable NOTIFY sessionAvailableChanged)
    Q_PROPERTY(QString sessionUsername READ sessionUsername NOTIFY sessionAvailableChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit KideAccountController(KideRemoteApiConfig *config, QObject *parent = nullptr);
    ~KideAccountController() override;

    QString username() const { return m_username; }
    QString currentUser() const { return m_currentUser; }
    QString email() const { return m_email; }
    bool emailVerified() const { return m_emailVerified; }
    bool loggedIn() const { return m_loggedIn; }
    bool busy() const { return m_busy; }
    bool credentialsLoaded() const { return m_credentialsLoaded; }
    bool sessionAvailable() const { return m_sessionAvailable; }
    QString sessionUsername() const { return m_sessionUsername; }
    QString lastError() const { return m_lastError; }

    Q_INVOKABLE void load();
    Q_INVOKABLE void login(const QString &username, const QString &password);
    Q_INVOKABLE void registerAccount(const QString &username, const QString &email,
                                     const QString &password);
    Q_INVOKABLE void continueSession();
    Q_INVOKABLE void logout();

    Q_INVOKABLE bool validateUsername(const QString &value) const;
    Q_INVOKABLE bool validateEmail(const QString &value) const;
    Q_INVOKABLE bool validatePassword(const QString &value) const;

signals:
    void usernameChanged();
    void sessionChanged();
    void busyChanged();
    void credentialsLoadedChanged();
    void sessionAvailableChanged();
    void lastErrorChanged();

    void loginSucceeded();
    void loginFailed(const QString &message);
    void registrationSucceeded(const QString &username);
    void registrationFailed(const QString &message);
    void logoutFinished(bool serverRevoked, const QString &message);

private:
    enum class Operation {
        None,
        Login,
        Register,
        RestoreSession,
        ContinueSession,
        Logout,
    };

    void setBusy(bool busy);
    void setLastError(const QString &error);
    void setSession(const QString &username, const QString &email, bool emailVerified);
    void clearSession(bool clearToken);
    void setSessionAvailable(bool available, const QString &username = {});
    void saveLastUsername(const QString &username);

    bool beginRequest(Operation operation, QString *error);
    void requestMe(Operation operation);
    void handleReply(QNetworkReply *reply, Operation operation, quint64 requestId);
    void finishRestore(QNetworkReply *reply, int status, const QJsonObject &root);
    void handleFailure(QNetworkReply *reply, int status, const QJsonObject &root,
                       Operation operation);
    QString serverErrorMessage(int status, const QJsonObject &root) const;
    QString transportError(QNetworkReply *reply) const;

    QNetworkRequest makeRequest(const QString &path, bool json, QString *error) const;
    bool configureSsl(QNetworkRequest &request, QString *error) const;
    void parseAndSetUser(const QJsonObject &user);

    void loadSavedToken();
    void saveToken(const QByteArray &token, const QDateTime &expiresAt);
    void deleteToken();
    QJsonObject readTokenRecord() const;

    KideRemoteApiConfig *m_config = nullptr;
    QNetworkAccessManager *m_network = nullptr;
    QPointer<QNetworkReply> m_reply;
    Operation m_operation = Operation::None;
    quint64 m_requestId = 0;

    QString m_username;
    QString m_currentUser;
    QString m_email;
    bool m_emailVerified = false;
    QString m_sessionUsername;
    QString m_lastError;
    bool m_loggedIn = false;
    bool m_busy = false;
    bool m_credentialsLoaded = false;
    bool m_sessionAvailable = false;
    bool m_loaded = false;

    QByteArray m_token;
    QString m_tokenBaseUrl;
    QString m_tokenUsername;
    QDateTime m_tokenExpiresAt;
};
