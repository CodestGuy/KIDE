#pragma once

#include "luogu/LuoguProblemProvider.h"
#include "luogu/LuoguProvider.h"

#include <QObject>
#include <QVariantList>

// Platform-neutral face used by QML.  Luogu is the only provider in this
// build; future providers can be registered without changing ProblemSheet.
class OJManager : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QString platformId READ platformId NOTIFY platformChanged)
    Q_PROPERTY(QString platformName READ platformName NOTIFY platformChanged)
    Q_PROPERTY(QString authStateText READ authStateText NOTIFY authChanged)
    Q_PROPERTY(bool guest READ isGuest NOTIFY authChanged)
    Q_PROPERTY(bool loggedIn READ isLoggedIn NOTIFY authChanged)
    Q_PROPERTY(bool remoteSubmitAvailable READ remoteSubmitAvailable CONSTANT)
    Q_PROPERTY(QString remoteSubmitReason READ remoteSubmitReason CONSTANT)
    Q_PROPERTY(bool needsAccessChoice READ needsAccessChoice NOTIFY authChanged)
    Q_PROPERTY(QString loggedInUser READ loggedInUser NOTIFY authChanged)

    Q_PROPERTY(QString problemId READ problemId NOTIFY problemChanged)
    Q_PROPERTY(QString problemTitle READ problemTitle NOTIFY problemChanged)
    Q_PROPERTY(QString sourceUrl READ sourceUrl NOTIFY problemChanged)
    Q_PROPERTY(QString statementMarkdown READ statementMarkdown NOTIFY problemChanged)
    Q_PROPERTY(QString problemHtml READ problemHtml NOTIFY problemChanged)
    Q_PROPERTY(QString webAssetsDirectory READ webAssetsDirectory CONSTANT)
    Q_PROPERTY(QVariantList samples READ samples NOTIFY problemChanged)
    Q_PROPERTY(int timeLimitMs READ timeLimitMs NOTIFY problemChanged)
    Q_PROPERTY(int memoryLimitMB READ memoryLimitMB NOTIFY problemChanged)
    Q_PROPERTY(bool hasProblem READ hasProblem NOTIFY problemChanged)
    Q_PROPERTY(bool loading READ isLoading NOTIFY loadingChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY errorChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)

public:
    explicit OJManager(QObject *parent = nullptr);

    Q_INVOKABLE void selectPlatform(const QString &platformId);
    Q_INVOKABLE bool ensureAccessChoice();
    Q_INVOKABLE void setGuestMode();
    Q_INVOKABLE void beginLogin();
    Q_INVOKABLE void requestLogin();
    Q_INVOKABLE void requestRemoteSubmit();
    // Called only after a real official page has exposed a logged-in user.
    Q_INVOKABLE void confirmLogin(const QString &user);
    Q_INVOKABLE void markLoginUnconfirmed(const QString &reason = {});
    Q_INVOKABLE void logout();
    Q_INVOKABLE void copyToClipboard(const QString &text);
    Q_INVOKABLE void requestSubmissionDialog(const QString &problemId);
    Q_INVOKABLE void requestAutoPreview(const QString &problemId);
    Q_INVOKABLE void requestResultPreview(const QString &recordId);
    Q_INVOKABLE void requestRecordInspect(const QString &recordId);
    Q_INVOKABLE void requestAutoSubmit();
    Q_INVOKABLE void requestCaptchaDemo(const QString &dataUrl);
    Q_INVOKABLE bool loadProblem(const QString &input);
    Q_INVOKABLE void clearProblem();

    QString platformId() const { return m_provider.id(); }
    QString platformName() const { return m_provider.displayName(); }
    QString authStateText() const;
    bool isGuest() const { return m_provider.authState() == OJProvider::AuthState::Guest; }
    bool isLoggedIn() const { return m_provider.authState() == OJProvider::AuthState::LoggedIn; }
    bool remoteSubmitAvailable() const { return m_provider.supportsRemoteSubmit(); }
    QString remoteSubmitReason() const { return m_provider.remoteSubmitUnavailableReason(); }
    bool needsAccessChoice() const { return m_provider.authState() == OJProvider::AuthState::Unknown; }
    QString loggedInUser() const { return m_loggedInUser; }

    QString problemId() const { return m_problem.problemId; }
    QString problemTitle() const { return m_problem.title; }
    QString sourceUrl() const { return m_problem.sourceUrl; }
    QString statementMarkdown() const { return m_problem.statementMarkdown; }
    QString problemHtml() const { return m_problemHtml; }
    QString webAssetsDirectory() const;
    QVariantList samples() const;
    int timeLimitMs() const { return m_problem.timeLimitMs; }
    int memoryLimitMB() const { return m_problem.memoryLimitMB; }
    bool hasProblem() const { return m_problem.valid; }
    bool isLoading() const { return m_loading; }
    QString errorText() const { return m_error; }
    QString statusText() const { return m_status; }

signals:
    void platformChanged();
    void authChanged();
    void problemChanged();
    void loadingChanged();
    void errorChanged();
    void statusChanged();
    void accessDialogRequested();
    void loginDialogRequested();
    void submissionDialogRequested(const QString &problemId);
    void autoPreviewRequested(const QString &problemId);
    void resultPreviewRequested(const QString &recordId);
    void recordInspectRequested(const QString &recordId);
    void autoSubmitRequested();
    void captchaDemoRequested(const QString &dataUrl);
    void notificationRequested(const QString &message, bool isError);

private:
    void setLoading(bool loading);
    void setError(const QString &error);
    void setStatus(const QString &status);
    void handleProblemLoaded(const ProblemData &problem);
    void handleLoadFailed(const QString &message);

    LuoguProvider m_provider;
    LuoguProblemProvider m_problemProvider;
    ProblemData m_problem;
    QString m_problemHtml;
    QString m_loggedInUser;
    QString m_error;
    QString m_status;
    bool m_loading = false;
};
