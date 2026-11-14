#include "topics/TopicSheetService.h"

#include "account/KideAccountController.h"
#include "account/KideRemoteApiConfig.h"

#include <QDir>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QSslCertificate>
#include <QSslConfiguration>
#include <QSslSocket>
#include <QStandardPaths>
#include <QUrl>
#include <QUrlQuery>

namespace {
constexpr int kTransferTimeoutMs = 8000;
const QString kSheetId = QStringLiteral("csp-j");

QString cacheDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
        + QStringLiteral("/topic-sheets");
}
} // namespace

TopicSheetService::TopicSheetService(KideAccountController *account,
                                     KideRemoteApiConfig *config,
                                     QObject *parent)
    : QObject(parent)
    , m_account(account)
    , m_config(config)
    , m_network(new QNetworkAccessManager(this))
{
    m_cacheWatcher = new QFileSystemWatcher(this);
    connect(m_cacheWatcher, &QFileSystemWatcher::fileChanged,
            this, &TopicSheetService::onCacheFileChanged);
    connect(m_cacheWatcher, &QFileSystemWatcher::directoryChanged,
            this, [this] { onCacheFileChanged(cachePath()); });
    watchCachePath();
    if (m_account) {
        connect(m_account, &KideAccountController::sessionChanged,
                this, &TopicSheetService::onSessionChanged);
        connect(m_account, &KideAccountController::loginSucceeded,
                this, &TopicSheetService::onLoginSucceeded);
    }
    connect(&m_model, &TopicGraphModel::graphChanged,
            this, &TopicSheetService::graphChanged);
}

void TopicSheetService::ensureLoaded()
{
    if (m_loadedOnce || m_fixtureMode || m_ensureActive)
        return;
    m_ensureActive = true;
    loadCachedOrDraft(QString());
    m_ensureActive = false;
    if (m_account && m_account->loggedIn()
            && !m_account->authTokenForSync().isEmpty()) {
        sync();
    }
}

void TopicSheetService::loadFixture()
{
    if (m_fixtureMode && m_ready)
        return;
    loadFixtureData();
}

bool TopicSheetService::loadFixtureData()
{
    QFile file(QStringLiteral(":/topics/csp-j-debug.json"));
    if (!file.open(QIODevice::ReadOnly)) {
        setError(QStringLiteral("本地调试题单缺失"));
        return false;
    }
    m_fixtureMode = true;
    const bool applied = applyEnvelope(file.readAll(), QStringLiteral("fixture"), false);
    if (applied)
        m_model.setFixtureMode(true);
    return applied;
}

bool TopicSheetService::loadCachedOrDraft(const QString &reason)
{
    QString error;
    const QByteArray cached = readCache();
    if (!cached.isEmpty()) {
        TopicTree tree;
        if (tree.load(cached, &error)) {
            m_model.applyTree(tree);
            m_model.setFixtureMode(false);
            m_loadedOnce = true;
            setReady(true);
            setSource(QStringLiteral("cache"));
            setError({});
            setWarning(reason);
            setLoading(false);
            return true;
        }
    }

    QFile draft(QStringLiteral(":/topics/csp-j.json"));
    if (draft.open(QIODevice::ReadOnly)) {
        TopicTree tree;
        if (tree.load(draft.readAll(), &error)) {
            m_model.applyTree(tree);
            m_model.setFixtureMode(false);
            m_loadedOnce = true;
            setReady(true);
            setSource(QStringLiteral("draft"));
            setError({});
            setWarning(reason);
            setLoading(false);
            return true;
        }
    }

    setReady(false);
    setError(QStringLiteral("题单拉取失败，请检查网络环境"));
    setLoading(false);
    m_syncInFlight = false;
    return false;
}

void TopicSheetService::sync()
{
    if (m_fixtureMode)
        return;
    if (!m_loadedOnce && !m_ensureActive)
        ensureLoaded();
    if (!m_ready) {
        setLoading(false);
        m_syncInFlight = false;
        if (m_error.isEmpty())
            setError(QStringLiteral("题单拉取失败，请检查网络环境"));
        return;
    }
    if (!m_account || !m_account->loggedIn()
            || m_account->authTokenForSync().isEmpty()
            || !m_config || !m_config->valid()) {
        if (!m_ready)
            loadCachedOrDraft(QStringLiteral("题单拉取失败，请检查网络环境"));
        return;
    }
    if (m_syncInFlight)
        return;
    const quint64 generation = ++m_generation;
    m_syncInFlight = true;
    setLoading(true);
    setError({});
    requestManifest(generation);
}

void TopicSheetService::requestManifest(quint64 generation)
{
    const QNetworkRequest request = makeRequest(
        QStringLiteral("/v1/topic-sheets/%1/manifest").arg(kSheetId));
    if (m_reply)
        m_reply->abort();
    QNetworkReply *reply = m_network->get(request);
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, generation] {
        if (generation != m_generation || reply != m_reply) {
            reply->deleteLater();
            return;
        }
        m_reply = nullptr;
        handleManifest(reply, generation);
        reply->deleteLater();
    });
}

void TopicSheetService::handleManifest(QNetworkReply *reply, quint64 generation)
{
    if (generation != m_generation)
        return;
    const int status = reply->attribute(
        QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 304) {
        if (loadCachedOrDraft(QString()))
            return;
        finishWithFallback(QStringLiteral("题单拉取失败，请检查网络环境"));
        return;
    }
    const QByteArray body = reply->readAll();
    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
    if (status != 200 || parseError.error != QJsonParseError::NoError
            || !document.isObject()) {
        finishWithFallback(QStringLiteral("题单拉取失败，请检查网络环境"));
        return;
    }
    const QJsonObject manifest = document.object();
    const qint64 remoteVersion = manifest.value(
        QStringLiteral("treeVersion")).toVariant().toLongLong();
    const QString remoteHash = manifest.value(
        QStringLiteral("contentHash")).toString();
    const QByteArray cache = readCache();
    bool cacheValid = false;
    const QJsonObject localManifest = readManifestFromEnvelope(cache, &cacheValid);
    if (cacheValid && remoteVersion > 0
            && localManifest.value(QStringLiteral("treeVersion")).toVariant()
                   .toLongLong() == remoteVersion
            && !remoteHash.isEmpty()
            && localManifest.value(QStringLiteral("contentHash")).toString()
                   == remoteHash) {
        TopicTree tree;
        QString error;
        if (tree.load(cache, &error)) {
            m_model.applyTree(tree);
            m_model.setFixtureMode(false);
            m_loadedOnce = true;
            setReady(true);
            setSource(QStringLiteral("cache"));
            setError({});
            setWarning({});
            setLoading(false);
            m_syncInFlight = false;
            return;
        }
    }
    requestTree(manifest, generation);
}

void TopicSheetService::requestTree(const QJsonObject &manifest, quint64 generation)
{
    Q_UNUSED(manifest)
    const QNetworkRequest request = makeRequest(
        QStringLiteral("/v1/topic-sheets/%1").arg(kSheetId));
    if (m_reply)
        m_reply->abort();
    QNetworkReply *reply = m_network->get(request);
    m_reply = reply;
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, generation] {
        if (generation != m_generation || reply != m_reply) {
            reply->deleteLater();
            return;
        }
        m_reply = nullptr;
        handleTree(reply, generation);
        reply->deleteLater();
    });
}

void TopicSheetService::handleTree(QNetworkReply *reply, quint64 generation)
{
    if (generation != m_generation)
        return;
    const int status = reply->attribute(
        QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    if (status != 200 || body.isEmpty()) {
        finishWithFallback(QStringLiteral("题单拉取失败，请检查网络环境"));
        return;
    }
    if (!applyEnvelope(body, QStringLiteral("server"), true)) {
        finishWithFallback(QStringLiteral("题单拉取失败，请检查网络环境"));
    }
}

bool TopicSheetService::applyEnvelope(const QByteArray &data,
                                      const QString &sourceName,
                                      bool writeCache)
{
    TopicTree tree;
    QString parseError;
    if (!tree.load(data, &parseError)) {
        setError(parseError.isEmpty()
                     ? QStringLiteral("题单数据校验失败") : parseError);
        return false;
    }
    m_model.applyTree(tree);
    m_model.setFixtureMode(false);
    m_appliedDataHash = QCryptographicHash::hash(data, QCryptographicHash::Sha256);
    m_loadedOnce = true;
    setSource(sourceName);
    setReady(true);
    setError({});
    setWarning({});
    setLoading(false);
    m_syncInFlight = false;

    if (writeCache) {
        QDir dir(cacheDirectory());
        if (dir.mkpath(QStringLiteral("."))) {
            QSaveFile file(cachePath());
            if (file.open(QIODevice::WriteOnly)
                    && file.write(data) == data.size() && file.commit()) {
                // Cache written atomically; watch it for local edits.
                watchCachePath();
            } else {
                setWarning(QStringLiteral("题单缓存写入失败"));
            }
        }
    }
    return true;
}

void TopicSheetService::finishWithFallback(const QString &reason)
{
    m_syncInFlight = false;
    setLoading(false);
    if (loadCachedOrDraft(reason))
        return;
    setReady(false);
    setError(QStringLiteral("题单拉取失败，请检查网络环境"));
}

QNetworkRequest TopicSheetService::makeRequest(const QString &path) const
{
    QString base = m_config ? m_config->baseUrl() : QString();
    while (base.endsWith(QLatin1Char('/')))
        base.chop(1);
    QNetworkRequest request(QUrl(base + path));
    request.setRawHeader("Accept", "application/json");
    request.setTransferTimeout(kTransferTimeoutMs);
    if (m_config && !m_config->caFile().isEmpty()) {
        const QList<QSslCertificate> certificates = QSslCertificate::fromPath(
            m_config->caFile(), QSsl::Pem);
        if (!certificates.isEmpty()) {
            QSslConfiguration ssl = QSslConfiguration::defaultConfiguration();
            ssl.addCaCertificates(certificates);
            request.setSslConfiguration(ssl);
        }
    }
    if (m_account)
        request.setRawHeader("Authorization",
                             QByteArray("Bearer ") + m_account->authTokenForSync());
    return request;
}

QString TopicSheetService::cachePath() const
{
    return cacheDirectory() + QStringLiteral("/system-csp-j.json");
}

void TopicSheetService::watchCachePath()
{
    if (!m_cacheWatcher)
        return;
    const QString directory = cacheDirectory();
    if (QFileInfo::exists(directory)
            && !m_cacheWatcher->directories().contains(directory))
        m_cacheWatcher->addPath(directory);
    const QString path = QFileInfo(cachePath()).absoluteFilePath();
    if (QFileInfo::exists(path) && !m_cacheWatcher->files().contains(path))
        m_cacheWatcher->addPath(path);
}

void TopicSheetService::onCacheFileChanged(const QString &path)
{
    if (m_fixtureMode || m_syncInFlight)
        return;
    if (path != QFileInfo(cachePath()).absoluteFilePath())
        return;
    const QByteArray data = readCache();
    if (data.isEmpty())
        return;
    const QByteArray hash = QCryptographicHash::hash(
        data, QCryptographicHash::Sha256);
    if (hash == m_appliedDataHash)
        return;
    TopicTree tree;
    if (!tree.load(data))
        return;
    m_model.applyTree(tree);
    m_model.setFixtureMode(false);
    m_appliedDataHash = hash;
    m_loadedOnce = true;
    setSource(QStringLiteral("cache-local"));
    setReady(true);
    setError({});
    setWarning(QStringLiteral("本地题单已刷新"));
    setLoading(false);
    watchCachePath();
}

QByteArray TopicSheetService::readCache() const
{
    QFile file(cachePath());
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

QJsonObject TopicSheetService::readManifestFromEnvelope(const QByteArray &data,
                                                        bool *valid) const
{
    if (valid)
        *valid = false;
    if (data.isEmpty())
        return {};
    const QJsonDocument document = QJsonDocument::fromJson(data);
    if (!document.isObject())
        return {};
    const QJsonObject root = document.object();
    if (!root.value(QStringLiteral("tree")).isObject())
        return {};
    if (valid)
        *valid = true;
    return root;
}

void TopicSheetService::setSolvedProblems(const QVariantList &problems)
{
    m_model.setSolvedProblems(problems);
}

void TopicSheetService::onLoginSucceeded()
{
    if (!m_fixtureMode)
        sync();
}

void TopicSheetService::onSessionChanged()
{
    if (!m_account || !m_account->loggedIn()) {
        ++m_generation;
        m_syncInFlight = false;
        abortReply();
        setLoading(false);
        // Tree content is public; progress is cleared by the QML binding when
        // KideAccount's solved repository changes.
    }
}

void TopicSheetService::abortReply()
{
    if (m_reply) {
        m_reply->abort();
        m_reply = nullptr;
    }
}

void TopicSheetService::setLoading(bool loading)
{
    if (m_loading == loading)
        return;
    m_loading = loading;
    emit loadingChanged();
}

void TopicSheetService::setReady(bool ready)
{
    if (m_ready == ready)
        return;
    m_ready = ready;
    emit readyChanged();
}

void TopicSheetService::setSource(const QString &source)
{
    if (m_source == source)
        return;
    m_source = source;
    emit sourceChanged();
}

void TopicSheetService::setError(const QString &error)
{
    if (m_error == error)
        return;
    m_error = error;
    emit errorChanged();
}

void TopicSheetService::setWarning(const QString &warning)
{
    if (m_warning == warning)
        return;
    m_warning = warning;
    emit warningChanged();
}
