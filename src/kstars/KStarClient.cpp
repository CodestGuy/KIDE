#include "kstars/KStarClient.h"

#include "account/KideAccountController.h"
#include "account/KideRemoteApiConfig.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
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
#include <QTimer>
#include <QUrl>

namespace {
constexpr int kTransferTimeoutMs = 8000;
constexpr int kPendingLimit = 32;

QString errorCode(const QJsonObject &root)
{
    return root.value(QStringLiteral("error")).toString();
}

bool retryableStatus(int status)
{
    return status == 0 || status == 408 || status == 429 || status >= 500;
}
}

KStarClient::KStarClient(KideAccountController *account,
                         KideRemoteApiConfig *config, QObject *parent)
    : QObject(parent)
    , m_account(account)
    , m_config(config)
    , m_network(new QNetworkAccessManager(this))
    , m_pendingRetry(new QTimer(this))
{
    m_pendingRetry->setSingleShot(true);
    connect(m_pendingRetry, &QTimer::timeout, this, [this] {
        if (m_pendingRetryCount >= 3) {
            // Keep the small pending file for the next login/session, but stop
            // hammering the network for this session.
            return;
        }
        ++m_pendingRetryCount;
        flushPendingClaims();
    });
    if (m_account) {
        connect(m_account, &KideAccountController::sessionChanged,
                this, &KStarClient::onSessionChanged);
        connect(m_account, &KideAccountController::loginSucceeded,
                this, [this] {
            loadPendingClaims();
            flushPendingClaims();
            refresh();
        });
        connect(m_account, &KideAccountController::logoutFinished,
                this, [this](bool, const QString &) {
            m_collectionGeneration++;
            m_claimGeneration++;
            if (m_collectionReply)
                m_collectionReply->abort();
            if (m_claimReply)
                m_claimReply->abort();
            m_model.clearCounts();
            emit collectionChanged();
        });
    }
    connect(&m_model, &KStarCollectionModel::collectionChanged,
            this, &KStarClient::collectionChanged);
}

KStarClient::~KStarClient()
{
    if (m_collectionReply)
        m_collectionReply->abort();
    if (m_claimReply)
        m_claimReply->abort();
}

void KStarClient::onSessionChanged()
{
    m_pendingRetryCount = 0;
    if (!m_account || !m_account->loggedIn()
            || m_account->authTokenForSync().isEmpty()) {
        m_collectionGeneration++;
        m_claimGeneration++;
        if (m_collectionReply)
            m_collectionReply->abort();
        if (m_claimReply)
            m_claimReply->abort();
        m_model.clearCounts();
        emit collectionChanged();
        return;
    }
    loadPendingClaims();
    flushPendingClaims();
    refresh();
}

void KStarClient::refresh()
{
    if (!m_account || !m_account->loggedIn()
            || m_account->authTokenForSync().isEmpty()) {
        m_model.clearCounts();
        emit collectionChanged();
        return;
    }
    QString error;
    const QNetworkRequest request = makeRequest(
        QStringLiteral("/v1/kstars/collection"), &error);
    if (!error.isEmpty()) {
        setError(error);
        return;
    }
    if (m_collectionReply)
        m_collectionReply->abort();
    const quint64 generation = ++m_collectionGeneration;
    setLoading(true);
    setError({});
    QNetworkReply *reply = m_network->get(request);
    m_collectionReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation] {
        if (generation != m_collectionGeneration || reply != m_collectionReply) {
            reply->deleteLater();
            return;
        }
        m_collectionReply = nullptr;
        handleCollectionReply(reply);
        reply->deleteLater();
    });
}

void KStarClient::claim(const QString &oj, const QString &problemId,
                        const QString &recordId, int difficulty,
                        const QString &externalUid)
{
    const QString normalizedOj = oj.trimmed().toLower();
    if (normalizedOj != QStringLiteral("luogu")) {
        emit claimFinished(oj, problemId, recordId, false, false, {}, {},
                           QStringLiteral("unsupported_oj"));
        return;
    }
    if (!m_account || !m_account->loggedIn()
            || m_account->authTokenForSync().isEmpty()
            || m_account->currentUserId().isEmpty()) {
        emit claimFinished(oj, problemId, recordId, false, false, {}, {},
                           QStringLiteral("not_logged_in"));
        return;
    }
    if (recordId.trimmed().isEmpty()) {
        emit claimFinished(oj, problemId, recordId, false, false, {}, {},
                           QStringLiteral("missing_record_id"));
        return;
    }
    PendingClaim claim;
    claim.userId = m_account->currentUserId();
    claim.oj = normalizedOj;
    claim.problemId = problemId;
    claim.recordId = recordId;
    claim.externalUid = externalUid;
    claim.difficulty = difficulty;
    claim.capturedAt = QDateTime::currentMSecsSinceEpoch();
    sendClaim(claim, true);
}

void KStarClient::sendClaim(const PendingClaim &claim, bool queueOnFailure)
{
    if (!m_account || !m_account->loggedIn()
            || m_account->authTokenForSync().isEmpty()) {
        if (queueOnFailure)
            enqueuePendingClaim(claim);
        emit claimFinished(claim.oj, claim.problemId, claim.recordId,
                           false, false, {}, {},
                           QStringLiteral("not_logged_in"));
        return;
    }
    if (m_claimReply) {
        // One authenticated claim is in flight.  The new event can wait for
        // the next retry/login; the server is idempotent when it is replayed.
        enqueuePendingClaim(claim);
        return;
    }
    QString error;
    QNetworkRequest request = makeRequest(QStringLiteral("/v1/kstars/claim"),
                                          &error);
    if (!error.isEmpty()) {
        if (queueOnFailure)
            enqueuePendingClaim(claim);
        emit claimFinished(claim.oj, claim.problemId, claim.recordId,
                           false, false, {}, {}, error);
        schedulePendingRetry();
        return;
    }
    QJsonObject body;
    body.insert(QStringLiteral("oj"), claim.oj);
    body.insert(QStringLiteral("problem_id"), claim.problemId);
    body.insert(QStringLiteral("record_id"), claim.recordId);
    body.insert(QStringLiteral("difficulty"), claim.difficulty);
    body.insert(QStringLiteral("external_uid"), claim.externalUid);
    body.insert(QStringLiteral("catalog_version"), m_model.catalogVersion());
    const quint64 generation = ++m_claimGeneration;
    QNetworkReply *reply = m_network->post(
        request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    m_claimReply = reply;
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, generation, claim, queueOnFailure] {
        if (generation != m_claimGeneration || reply != m_claimReply) {
            reply->deleteLater();
            return;
        }
        m_claimReply = nullptr;
        handleClaimReply(reply, claim, queueOnFailure);
        reply->deleteLater();
    });
}

void KStarClient::handleCollectionReply(QNetworkReply *reply)
{
    setLoading(false);
    const int status = reply->attribute(
        QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QJsonDocument document = QJsonDocument::fromJson(reply->readAll());
    if (status != 200 || !document.isObject()) {
        setError(QStringLiteral("K 星收藏读取失败"));
        return;
    }
    m_model.applyCollection(document.object());
    setError({});
    emit collectionChanged();
}

void KStarClient::handleClaimReply(QNetworkReply *reply,
                                   const PendingClaim &claim,
                                   bool queueOnFailure)
{
    const int status = reply->attribute(
        QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QJsonDocument document = QJsonDocument::fromJson(reply->readAll());
    const QJsonObject root = document.object();
    if (status == 200 && document.isObject()
            && !root.value(QStringLiteral("skinId")).toString().isEmpty()) {
        const QString returnedOj = root.value(QStringLiteral("oj")).toString();
        const QString returnedProblem = root.value(QStringLiteral("problemId")).toString();
        if ((!returnedOj.isEmpty() && returnedOj != claim.oj)
                || (!returnedProblem.isEmpty() && returnedProblem != claim.problemId)) {
            emit claimFinished(claim.oj, claim.problemId, claim.recordId,
                               false, false, {}, {},
                               QStringLiteral("claim_context_mismatch"));
            return;
        }
        removePendingClaim(claim.recordId);
        const QString skinId = root.value(QStringLiteral("skinId")).toString();
        const bool newly = root.value(QStringLiteral("newlyAwarded")).toBool();
        QString asset = m_model.assetForSkin(skinId);
        if (asset.isEmpty()) {
            const QString color = root.value(QStringLiteral("color")).toString();
            asset = m_model.plainAssetForColor(color);
        } else if (asset.startsWith(QStringLiteral("file:"))
                   && !QFileInfo(QUrl(asset).toLocalFile()).exists()) {
            // The server keeps the permanent special skin id.  A missing local
            // resource is only a visual fallback, never a different claim.
            const QString color = root.value(QStringLiteral("color")).toString();
            asset = m_model.plainAssetForColor(color);
        }
        emit claimFinished(claim.oj, claim.problemId, claim.recordId,
                           true, newly, skinId, asset, {});
        refresh();
        return;
    }

    QString message = errorCode(root);
    if (message.isEmpty())
        message = QStringLiteral("K 星领取失败");
    if (queueOnFailure && retryableStatus(status)) {
        enqueuePendingClaim(claim);
    }
    if (retryableStatus(status))
        schedulePendingRetry();
    emit claimFinished(claim.oj, claim.problemId, claim.recordId,
                       false, false, {}, {}, message);
}

void KStarClient::setLoading(bool loading)
{
    if (m_loading == loading)
        return;
    m_loading = loading;
    emit loadingChanged();
}

void KStarClient::setError(const QString &message)
{
    if (m_lastError == message)
        return;
    m_lastError = message;
    emit lastErrorChanged();
}

QNetworkRequest KStarClient::makeRequest(const QString &path,
                                         QString *error) const
{
    if (!m_config || m_config->baseUrl().isEmpty() || !m_config->valid()) {
        if (error)
            *error = QStringLiteral("KIDE 账号服务器不可用");
        return {};
    }
    QString base = m_config->baseUrl();
    while (base.endsWith(QLatin1Char('/')))
        base.chop(1);
    QUrl url(base + path);
    if (!url.isValid() || url.scheme() != QStringLiteral("https")) {
        if (error)
            *error = QStringLiteral("KIDE 账号服务器必须使用 HTTPS");
        return {};
    }
    QNetworkRequest request(url);
    request.setTransferTimeout(kTransferTimeoutMs);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::SameOriginRedirectPolicy);
    request.setHeader(QNetworkRequest::ContentTypeHeader,
                      QStringLiteral("application/json"));
    request.setRawHeader("Authorization",
                         QByteArray("Bearer ") + m_account->authTokenForSync());
    if (!configureSsl(request)) {
        if (error)
            *error = QStringLiteral("无法建立 TLS 连接");
        return {};
    }
    if (error)
        error->clear();
    return request;
}

bool KStarClient::configureSsl(QNetworkRequest &request) const
{
    if (!QSslSocket::supportsSsl())
        return false;
    QSslConfiguration ssl = QSslConfiguration::defaultConfiguration();
    const QString caFile = m_config ? m_config->caFile() : QString();
    if (!caFile.isEmpty()) {
        if (!QFileInfo::exists(caFile))
            return false;
        const QList<QSslCertificate> certificates =
            QSslCertificate::fromPath(caFile, QSsl::Pem);
        if (certificates.isEmpty())
            return false;
        ssl.addCaCertificates(certificates);
    }
    request.setSslConfiguration(ssl);
    return true;
}

QString KStarClient::pendingPath() const
{
    const QString directory = QStandardPaths::writableLocation(
        QStandardPaths::AppDataLocation);
    return directory + QStringLiteral("/kstars-pending.json");
}

void KStarClient::loadPendingClaims()
{
    if (m_pendingLoaded)
        return;
    m_pendingLoaded = true;
    QFile file(pendingPath());
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isArray())
        return;
    const QJsonArray array = document.array();
    for (const QJsonValue &value : array) {
        if (m_pendingClaims.size() >= kPendingLimit)
            break;
        const QJsonObject object = value.toObject();
        PendingClaim claim;
        claim.userId = object.value(QStringLiteral("userId")).toString();
        claim.oj = object.value(QStringLiteral("oj")).toString();
        claim.problemId = object.value(QStringLiteral("problemId")).toString();
        claim.recordId = object.value(QStringLiteral("recordId")).toString();
        claim.externalUid = object.value(QStringLiteral("externalUid")).toString();
        claim.difficulty = object.value(QStringLiteral("difficulty")).toInt(-1);
        claim.capturedAt = static_cast<qint64>(
            object.value(QStringLiteral("capturedAt")).toDouble());
        if (!claim.userId.isEmpty() && !claim.oj.isEmpty()
                && !claim.problemId.isEmpty() && !claim.recordId.isEmpty()) {
            m_pendingClaims.append(claim);
        }
    }
}

void KStarClient::savePendingClaims()
{
    QJsonArray array;
    for (const PendingClaim &claim : m_pendingClaims) {
        array.append(QJsonObject{
            {QStringLiteral("userId"), claim.userId},
            {QStringLiteral("oj"), claim.oj},
            {QStringLiteral("problemId"), claim.problemId},
            {QStringLiteral("recordId"), claim.recordId},
            {QStringLiteral("externalUid"), claim.externalUid},
            {QStringLiteral("difficulty"), claim.difficulty},
            {QStringLiteral("capturedAt"), static_cast<double>(claim.capturedAt)},
        });
    }
    QDir().mkpath(QFileInfo(pendingPath()).absolutePath());
    QSaveFile file(pendingPath());
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(QJsonDocument(array).toJson(QJsonDocument::Compact));
    file.commit();
}

void KStarClient::enqueuePendingClaim(const PendingClaim &claim)
{
    loadPendingClaims();
    for (const PendingClaim &existing : m_pendingClaims) {
        if (existing.userId == claim.userId && existing.oj == claim.oj
                && existing.problemId == claim.problemId
                && existing.recordId == claim.recordId) {
            return;
        }
    }
    while (m_pendingClaims.size() >= kPendingLimit)
        m_pendingClaims.removeFirst();
    m_pendingClaims.append(claim);
    savePendingClaims();
}

void KStarClient::removePendingClaim(const QString &recordId)
{
    loadPendingClaims();
    for (int i = 0; i < m_pendingClaims.size(); ++i) {
        if (m_pendingClaims.at(i).recordId == recordId) {
            m_pendingClaims.removeAt(i);
            savePendingClaims();
            return;
        }
    }
}

void KStarClient::schedulePendingRetry()
{
    if (m_pendingClaims.isEmpty())
        return;
    m_pendingRetry->start(6000);
}

void KStarClient::flushPendingClaims()
{
    if (!m_account || !m_account->loggedIn()
            || m_account->authTokenForSync().isEmpty()
            || m_account->currentUserId().isEmpty()) {
        return;
    }
    loadPendingClaims();
    for (const PendingClaim &claim : m_pendingClaims) {
        if (claim.userId == m_account->currentUserId()) {
            sendClaim(claim, false);
            return;
        }
    }
}
