#pragma once

#include "topics/TopicGraphModel.h"

#include <QJsonObject>
#include <QNetworkRequest>
#include <QObject>
#include <QPointer>
#include <QString>

class KideAccountController;
class KideRemoteApiConfig;
class QFileSystemWatcher;
class QNetworkAccessManager;
class QNetworkReply;

// Account-aware topic sheet synchronization.  The tree is public system
// content and cached by content version; user progress is supplied separately
// from KideAccount's server-confirmed solved-problem relation.
class TopicSheetService : public QObject
{
    Q_OBJECT

    Q_PROPERTY(QObject *graph READ graphObject CONSTANT)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(QString source READ source NOTIFY sourceChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString warning READ warning NOTIFY warningChanged)
    Q_PROPERTY(QString sheetName READ sheetName NOTIFY readyChanged)

public:
    TopicSheetService(KideAccountController *account,
                      KideRemoteApiConfig *config,
                      QObject *parent = nullptr);

    QObject *graphObject() { return &m_model; }
    TopicGraphModel *graph() { return &m_model; }
    bool loading() const { return m_loading; }
    bool ready() const { return m_ready; }
    QString source() const { return m_source; }
    QString error() const { return m_error; }
    QString warning() const { return m_warning; }
    QString sheetName() const { return m_model.sheetName(); }

    Q_INVOKABLE void ensureLoaded();
    Q_INVOKABLE void sync();
    Q_INVOKABLE void loadFixture();
    Q_INVOKABLE void setSolvedProblems(const QVariantList &problems);

signals:
    void loadingChanged();
    void readyChanged();
    void sourceChanged();
    void errorChanged();
    void warningChanged();
    void graphChanged();

private:
    bool loadCachedOrDraft(const QString &reason);
    bool loadFixtureData();
    bool applyEnvelope(const QByteArray &data, const QString &sourceName,
                       bool writeCache);
    void requestManifest(quint64 generation);
    void requestTree(const QJsonObject &manifest, quint64 generation);
    void handleManifest(QNetworkReply *reply, quint64 generation);
    void handleTree(QNetworkReply *reply, quint64 generation);
    void finishWithFallback(const QString &reason);
    void setLoading(bool loading);
    void setReady(bool ready);
    void setSource(const QString &source);
    void setError(const QString &error);
    void setWarning(const QString &warning);
    QString cachePath() const;
    void watchCachePath();
    void onCacheFileChanged(const QString &path);
    QByteArray readCache() const;
    QJsonObject readManifestFromEnvelope(const QByteArray &data,
                                         bool *valid = nullptr) const;
    QNetworkRequest makeRequest(const QString &path) const;
    void abortReply();
    void onSessionChanged();
    void onLoginSucceeded();

    KideAccountController *m_account = nullptr;
    KideRemoteApiConfig *m_config = nullptr;
    QNetworkAccessManager *m_network = nullptr;
    QFileSystemWatcher *m_cacheWatcher = nullptr;
    QByteArray m_appliedDataHash;
    TopicGraphModel m_model;
    QPointer<QNetworkReply> m_reply;
    quint64 m_generation = 0;
    bool m_loading = false;
    bool m_ready = false;
    bool m_loadedOnce = false;
    bool m_syncInFlight = false;
    bool m_ensureActive = false;
    bool m_fixtureMode = false;
    QString m_source;
    QString m_error;
    QString m_warning;
};
