#pragma once

#include "luogu/LuoguProblemProvider.h"
#include "luogu/LuoguProvider.h"
#include "oj/OJAuthStore.h"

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
    Q_PROPERTY(QString authStateName READ authStateName NOTIFY authChanged)
    Q_PROPERTY(bool guest READ isGuest NOTIFY authChanged)
    Q_PROPERTY(bool loggedIn READ isLoggedIn NOTIFY authChanged)
    Q_PROPERTY(bool authBusy READ isAuthBusy NOTIFY authChanged)
    Q_PROPERTY(bool canLogin READ canLogin NOTIFY authChanged)
    Q_PROPERTY(bool canLogout READ canLogout NOTIFY authChanged)
    Q_PROPERTY(bool remoteSubmitAvailable READ remoteSubmitAvailable CONSTANT)
    Q_PROPERTY(QString remoteSubmitReason READ remoteSubmitReason CONSTANT)
    Q_PROPERTY(bool needsAccessChoice READ needsAccessChoice NOTIFY authChanged)
    Q_PROPERTY(QString loggedInUser READ loggedInUser NOTIFY authChanged)
    Q_PROPERTY(QString loggedInUid READ loggedInUid NOTIFY authChanged)

    Q_PROPERTY(QString problemId READ problemId NOTIFY problemChanged)
    Q_PROPERTY(QString problemTitle READ problemTitle NOTIFY problemChanged)
    Q_PROPERTY(QString sourceUrl READ sourceUrl NOTIFY problemChanged)
    Q_PROPERTY(QString statementMarkdown READ statementMarkdown NOTIFY problemChanged)
    Q_PROPERTY(QString problemHtml READ problemHtml NOTIFY problemChanged)
    Q_PROPERTY(QString webAssetsDirectory READ webAssetsDirectory CONSTANT)
    Q_PROPERTY(QVariantList samples READ samples NOTIFY problemChanged)
    Q_PROPERTY(int timeLimitMs READ timeLimitMs NOTIFY problemChanged)
    Q_PROPERTY(int memoryLimitMB READ memoryLimitMB NOTIFY problemChanged)
    Q_PROPERTY(int problemDifficulty READ problemDifficulty NOTIFY problemChanged)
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
    Q_INVOKABLE void confirmLoginWithUid(const QString &user,
                                          const QString &uid);
    Q_INVOKABLE void confirmLoginForPlatform(const QString &platformId,
                                              const QString &user);
    Q_INVOKABLE void confirmLoginForPlatformWithUid(const QString &platformId,
                                                     const QString &user,
                                                     const QString &uid);
    Q_INVOKABLE void markLoginUnconfirmed(const QString &reason = {});
    Q_INVOKABLE void markLoginUnconfirmedForPlatform(const QString &platformId,
                                                      const QString &reason = {});
    Q_INVOKABLE void markSessionExpired(const QString &reason = {});
    // Starts the real platform logout flow; the platform is captured now.
    Q_INVOKABLE void requestLogout();
    Q_INVOKABLE void beginLogout();
    Q_INVOKABLE void confirmLogout();
    Q_INVOKABLE void confirmLogoutForPlatform(const QString &platformId);
    Q_INVOKABLE void failLogout(const QString &reason = {});
    Q_INVOKABLE void failLogoutForPlatform(const QString &platformId,
                                            const QString &reason = {});
    Q_INVOKABLE void cancelLogout();
    Q_INVOKABLE void logout();
    Q_INVOKABLE void copyToClipboard(const QString &text);
    Q_INVOKABLE void requestSubmissionDialog(const QString &problemId);
    Q_INVOKABLE void requestAutoPreview(const QString &problemId);
    Q_INVOKABLE void requestResultPreview(const QString &recordId);
    Q_INVOKABLE void requestRecordInspect(const QString &recordId);
    Q_INVOKABLE void requestAutoSubmit();
    Q_INVOKABLE void requestCaptchaDemo(const QString &dataUrl);
    Q_INVOKABLE bool loadProblem(const QString &input);
    // Platform-neutral problem entry.  Topic sheets and future pages use this
    // instead of hard-coding Luogu's normalize/fetch path.
    Q_INVOKABLE bool openProblem(const QString &oj, const QString &problemId);
    Q_INVOKABLE void clearProblem();

    QString platformId() const { return m_provider.id(); }
    QString platformName() const { return m_provider.displayName(); }
    QString authStateText() const;
    QString authStateName() const;
    bool isGuest() const;
    bool isLoggedIn() const;
    bool isAuthBusy() const;
    bool canLogin() const;
    bool canLogout() const;
    bool remoteSubmitAvailable() const { return m_provider.supportsRemoteSubmit(); }
    QString remoteSubmitReason() const { return m_provider.remoteSubmitUnavailableReason(); }
    bool needsAccessChoice() const;
    QString loggedInUser() const { return m_loggedInUser; }
    QString loggedInUid() const { return m_loggedInUid; }

    QString problemId() const { return m_problem.problemId; }
    QString problemTitle() const { return m_problem.title; }
    QString sourceUrl() const { return m_problem.sourceUrl; }
    QString statementMarkdown() const { return m_problem.statementMarkdown; }
    QString problemHtml() const { return m_problemHtml; }
    QString webAssetsDirectory() const;
    QVariantList samples() const;
    int timeLimitMs() const { return m_problem.timeLimitMs; }
    int memoryLimitMB() const { return m_problem.memoryLimitMB; }
    int problemDifficulty() const { return m_problem.difficulty; }
    bool hasProblem() const { return m_problem.valid; }
    bool isLoading() const { return m_loading; }
    QString errorText() const { return m_error; }
    QString statusText() const { return m_status; }

signals:
    void platformChanged();
    void authChanged();
    void problemChanged();
    void problemLoadFinished(bool success);
    void loadingChanged();
    void errorChanged();
    void statusChanged();
    void accessDialogRequested();
    void loginDialogRequested();
    void logoutDialogRequested();
    void submissionDialogRequested(const QString &problemId);
    void autoPreviewRequested(const QString &problemId);
    void resultPreviewRequested(const QString &recordId);
    void recordInspectRequested(const QString &recordId);
    void autoSubmitRequested();
    void captchaDemoRequested(const QString &dataUrl);
    void notificationRequested(const QString &message, bool isError);

private:
    OJProvider::AuthState currentAuthState() const;
    void setStateForPlatform(const QString &platformId, OJProvider::AuthState state,
                             const QString &user = {});
    void setAuthStateHint(const QString &state);
    void setLoading(bool loading);
    void setError(const QString &error);
    void setStatus(const QString &status);
    void handleProblemLoaded(const ProblemData &problem);
    void handleLoadFailed(const QString &message);

    OJAuthStore m_authStore;
    QString m_loginPlatformId;
    QString m_logoutPlatformId;
    quint64 m_loginRequestToken = 0;
    quint64 m_logoutRequestToken = 0;
    LuoguProvider m_provider;
    LuoguProblemProvider m_problemProvider;
    ProblemData m_problem;
    QString m_problemHtml;
    QString m_loggedInUser;
    QString m_loggedInUid;
    QString m_error;
    QString m_status;
    bool m_loading = false;
};
