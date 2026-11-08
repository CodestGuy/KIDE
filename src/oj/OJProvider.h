#pragma once

#include <QObject>
#include <QString>

// Small provider boundary so future Codeforces/AtCoder integrations do not
// leak platform-specific parsing into OJManager or the QML editor.
class OJProvider : public QObject
{
    Q_OBJECT

public:
    enum class AuthState {
        Unknown,
        Checking,
        Guest,
        LoggedOut,
        LoggingIn,
        LoggedIn,
        LoggingOut,
        SessionExpired,
        LoginFailed,
        LogoutFailed,
    };
    Q_ENUM(AuthState)

    explicit OJProvider(QObject *parent = nullptr) : QObject(parent) {}
    ~OJProvider() override = default;

    virtual QString id() const = 0;
    virtual QString displayName() const = 0;
    virtual bool supportsProblemId(const QString &problemId) const = 0;
    virtual QString normalizeProblemId(const QString &input, QString *errorMessage = nullptr) const = 0;
    virtual QString problemUrl(const QString &problemId) const = 0;

    virtual bool supportsRemoteSubmit() const { return false; }
    virtual QString remoteSubmitUnavailableReason() const { return {}; }

    AuthState authState() const { return m_authState; }

    void setGuestMode() { setAuthState(AuthState::Guest); }

signals:
    void authStateChanged();

protected:
    void setAuthState(AuthState state)
    {
        if (m_authState == state)
            return;
        m_authState = state;
        emit authStateChanged();
    }

private:
    AuthState m_authState = AuthState::Unknown;
};
