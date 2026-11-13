#pragma once

#include "kstars/KStarCollectionModel.h"

#include <QObject>
#include <QNetworkRequest>
#include <QPointer>
#include <QString>
#include <QVector>

class KideAccountController;
class KideRemoteApiConfig;
class QNetworkAccessManager;
class QNetworkReply;
class QTimer;

// Authenticated KIDE account API client for permanent K-star awards.
// It uses the existing account token only in memory, never persists or logs it.
class KStarClient : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QObject *model READ model CONSTANT)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QString lastError READ lastError NOTIFY lastErrorChanged)

public:
    KStarClient(KideAccountController *account, KideRemoteApiConfig *config,
                QObject *parent = nullptr);
    ~KStarClient() override;

    QObject *model() { return &m_model; }
    bool loading() const { return m_loading; }
    QString lastError() const { return m_lastError; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void claim(const QString &oj, const QString &problemId,
                           const QString &recordId, int difficulty,
                           const QString &externalUid);
    Q_INVOKABLE QString skinKind(const QString &skinId) const
    {
        return m_model.kindForSkin(skinId);
    }

signals:
    void loadingChanged();
    void lastErrorChanged();
    void collectionChanged();
    void claimFinished(const QString &oj, const QString &problemId,
                       const QString &recordId, bool ok, bool newlyAwarded,
                       const QString &skinId, const QString &asset,
                       const QString &error);

private:
    struct PendingClaim {
        QString userId;
        QString oj;
        QString problemId;
        QString recordId;
        QString externalUid;
        int difficulty = -1;
        qint64 capturedAt = 0;
    };

    void onSessionChanged();
    void setLoading(bool loading);
    void setError(const QString &message);
    QNetworkRequest makeRequest(const QString &path, QString *error) const;
    bool configureSsl(QNetworkRequest &request) const;
    void handleCollectionReply(QNetworkReply *reply);
    void sendClaim(const PendingClaim &claim, bool queueOnFailure);
    void handleClaimReply(QNetworkReply *reply, const PendingClaim &claim,
                          bool queueOnFailure);
    void loadPendingClaims();
    void savePendingClaims();
    void enqueuePendingClaim(const PendingClaim &claim);
    void removePendingClaim(const QString &recordId);
    void schedulePendingRetry();
    void flushPendingClaims();
    QString pendingPath() const;

    KideAccountController *m_account = nullptr;
    KideRemoteApiConfig *m_config = nullptr;
    KStarCollectionModel m_model;
    QNetworkAccessManager *m_network = nullptr;
    QPointer<QNetworkReply> m_collectionReply;
    QPointer<QNetworkReply> m_claimReply;
    QTimer *m_pendingRetry = nullptr;
    QVector<PendingClaim> m_pendingClaims;
    bool m_pendingLoaded = false;
    bool m_loading = false;
    QString m_lastError;
    quint64 m_collectionGeneration = 0;
    quint64 m_claimGeneration = 0;
    int m_pendingRetryCount = 0;
};
