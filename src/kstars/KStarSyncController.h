#pragma once

#include "luogu/LuoguPracticeReader.h"

#include <QByteArray>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QObject>
#include <QString>
#include <QVector>

class KideAccountController;
class KideRemoteApiConfig;
class QNetworkAccessManager;
class QNetworkReply;
class QTimer;
class SolvedProblemsRepository;

class KStarSyncController : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)
    Q_PROPERTY(int progressCurrent READ progressCurrent NOTIFY progressChanged)
    Q_PROPERTY(int progressTotal READ progressTotal NOTIFY progressChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    explicit KStarSyncController(KideAccountController *account,
                                 KideRemoteApiConfig *config,
                                 QObject *parent = nullptr);
    ~KStarSyncController() override;

    bool busy() const { return m_busy; }
    QString state() const;
    QString statusText() const { return m_statusText; }
    int progressCurrent() const { return m_progressCurrent; }
    int progressTotal() const { return m_progressTotal; }
    QString lastError() const { return m_lastError; }

    Q_INVOKABLE void startSync(const QString &luoguUid,
                               const QString &cookieHeader = {});
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void luoguLogoutCompleted();
    Q_INVOKABLE void luoguLoginConfirmed(const QString &luoguUid,
                                         const QString &cookieHeader = {});
    Q_INVOKABLE void luoguLoginCancelled();
    Q_INVOKABLE void reloginFailed(const QString &message);
    Q_INVOKABLE void luoguSessionChanged(const QString &luoguUid);

signals:
    void stateChanged();
    void statusTextChanged();
    void progressChanged();
    void lastErrorChanged();
    void logoutRequested();
    void loginRequested();
    void finished(const QString &message, bool error);

private:
    enum class State {
        Idle,
        LoadingPractice,
        CheckingBinding,
        WaitingForLogout,
        WaitingForLogin,
        BindingAccount,
        Uploading,
        Refreshing,
        Completed,
        Failed,
        Cancelled,
    };
    enum class ApiCall {
        None,
        CheckBinding,
        ClaimBinding,
        UploadBatch,
    };

    void setState(State state);
    void setStatus(const QString &status);
    void setProgress(int current, int total);
    void setError(const QString &message);
    void fail(const QString &message);
    void finishSuccess(const QString &message);
    void cancelInternal(const QString &message, bool emitFailure);
    void beginPracticeRead();
    void beginUpload();
    void finishWithNeutralMessage(const QString &message);
    void startRelogin();
    void startRefresh();
    void finishAfterRefresh(bool timedOut);

    void sendCheckBinding();
    void sendClaimBinding();
    void sendNextBatch();
    void sendApi(ApiCall call, const QByteArray &method, const QString &path,
                 const QJsonObject &body);
    void handleApiReply(int status, const QJsonObject &root, bool timedOut);
    void handleCheckBindingReply(int status, const QJsonObject &root);
    void handleClaimBindingReply(int status, const QJsonObject &root);
    void handleUploadReply(int status, const QJsonObject &root);
    void failBindingResponse(int status, const QJsonObject &root);
    QString errorCode(const QJsonObject &root) const;
    QString serverMessage(const QJsonObject &root) const;
    QNetworkRequest makeApiRequest(const QString &path) const;
    void clearApiReply();
    void scheduleBatchRetry(const QString &message);
    void stopTimers();

    static bool validUid(const QString &uid);
    static bool validProblemId(const QString &problemId);

    KideAccountController *m_account = nullptr;
    KideRemoteApiConfig *m_config = nullptr;
    LuoguPracticeReader *m_reader = nullptr;
    QNetworkAccessManager *m_network = nullptr;
    SolvedProblemsRepository *m_repository = nullptr;
    QNetworkReply *m_apiReply = nullptr;
    QTimer *m_apiTimeout = nullptr;
    QTimer *m_reloginTimeout = nullptr;
    QTimer *m_refreshTimeout = nullptr;
    QTimer *m_retryTimer = nullptr;

    State m_state = State::Idle;
    ApiCall m_apiCall = ApiCall::None;
    bool m_busy = false;
    bool m_apiTimedOut = false;
    bool m_privacyReloginDone = false;
    quint64 m_apiGeneration = 0;

    QString m_luoguUid;
    QString m_cookieHeader;
    QString m_expectedUserId;
    QString m_statusText;
    QString m_lastError;

    QVector<LuoguPracticeItem> m_items;
    int m_total = 0;
    int m_batchIndex = 0;
    int m_batchRetry = 0;
    int m_apiRetry = 0;
    int m_added = 0;
    int m_existing = 0;
    int m_processed = 0;
    int m_progressCurrent = 0;
    int m_progressTotal = 0;
};
