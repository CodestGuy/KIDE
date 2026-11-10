#include "kstars/KStarSyncController.h"

#include "account/KideAccountController.h"
#include "account/KideRemoteApiConfig.h"
#include "solved/SolvedProblemsRepository.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTimer>
#include <QUrl>

namespace {
constexpr int kBatchSize = 300;
constexpr int kMaxBatchRetries = 2;
constexpr int kReloginTimeoutMs = 180000;
constexpr int kRefreshTimeoutMs = 15000;
constexpr int kApiTimeoutMs = 25000;
}

KStarSyncController::KStarSyncController(KideAccountController *account,
                                         KideRemoteApiConfig *config,
                                         QObject *parent)
    : QObject(parent)
    , m_account(account)
    , m_config(config)
    , m_reader(new LuoguPracticeReader(this))
    , m_network(new QNetworkAccessManager(this))
    , m_apiTimeout(new QTimer(this))
    , m_reloginTimeout(new QTimer(this))
    , m_refreshTimeout(new QTimer(this))
    , m_retryTimer(new QTimer(this))
{
    m_repository = qobject_cast<SolvedProblemsRepository *>(
        m_account ? m_account->solvedProblems() : nullptr);

    m_apiTimeout->setSingleShot(true);
    m_apiTimeout->setInterval(kApiTimeoutMs);
    connect(m_apiTimeout, &QTimer::timeout, this, [this] {
        if (!m_apiReply)
            return;
        m_apiTimedOut = true;
        m_apiReply->abort();
    });

    m_reloginTimeout->setSingleShot(true);
    m_reloginTimeout->setInterval(kReloginTimeoutMs);
    connect(m_reloginTimeout, &QTimer::timeout, this, [this] {
        if (m_state == State::WaitingForLogout
            || m_state == State::WaitingForLogin) {
            fail(QStringLiteral("等待洛谷重新登录超时，已停止同步。"));
        }
    });

    m_refreshTimeout->setSingleShot(true);
    m_refreshTimeout->setInterval(kRefreshTimeoutMs);
    connect(m_refreshTimeout, &QTimer::timeout, this, [this] {
        if (m_state == State::Refreshing)
            finishAfterRefresh(true);
    });

    m_retryTimer->setSingleShot(true);
    connect(m_retryTimer, &QTimer::timeout, this, [this] {
        if (m_state == State::Uploading)
            sendNextBatch();
    });

    connect(m_reader, &LuoguPracticeReader::progressText, this,
            [this](const QString &text) {
        if (m_state == State::LoadingPractice)
            setStatus(text);
    });
    connect(m_reader, &LuoguPracticeReader::finished, this,
            [this](const LuoguPracticeData &data) {
        if (m_state != State::LoadingPractice)
            return;
        if (data.uid != m_luoguUid) {
            fail(QStringLiteral("读取到的洛谷 UID 与当前登录 UID 不一致，"
                                "为避免错误归属已停止同步。"));
            return;
        }
        m_items = data.items;
        m_total = data.total;
        m_cookieHeader.clear();
        m_added = 0;
        m_existing = 0;
        m_processed = 0;
        m_batchIndex = 0;
        m_batchRetry = 0;
        setProgress(0, m_total);
        m_apiRetry = 0;
        beginUpload();
    });
    connect(m_reader, &LuoguPracticeReader::privacyBlocked, this,
            [this](const QString &message) {
        if (m_state != State::LoadingPractice)
            return;
        if (!m_privacyReloginDone) {
            // A privacy response from an authenticated request means the
            // session used for the read was not recognized.  Do not show a
            // privacy error: refresh the Luogu login and read again.
            m_privacyReloginDone = true;
            setProgress(0, 0);
            setStatus(QStringLiteral("洛谷登录会话需要重新确认，正在重新登录…"));
            startRelogin();
            return;
        }
        finishWithNeutralMessage(message);
    });
    connect(m_reader, &LuoguPracticeReader::failed, this,
            [this](const QString &message) {
        if (m_state == State::LoadingPractice)
            fail(message);
    });

    if (m_account) {
        connect(m_account, &KideAccountController::sessionChanged, this, [this] {
            if (!m_busy)
                return;
            if (!m_account->loggedIn()
                || m_account->currentUserId() != m_expectedUserId) {
                cancelInternal(QStringLiteral("KIDE 账号已切换或会话已失效，"
                                              "同步已停止。"), true);
            }
        });
    }
    if (m_repository) {
        connect(m_repository, &SolvedProblemsRepository::readyChanged, this,
                [this] {
            if (m_state == State::Refreshing && m_repository->ready())
                finishAfterRefresh(false);
        });
    }
}

KStarSyncController::~KStarSyncController()
{
    stopTimers();
    clearApiReply();
    if (m_reader)
        m_reader->cancel();
}

QString KStarSyncController::state() const
{
    switch (m_state) {
    case State::Idle: return QStringLiteral("idle");
    case State::CheckingBinding: return QStringLiteral("checkingBinding");
    case State::WaitingForLogout: return QStringLiteral("waitingForLogout");
    case State::WaitingForLogin: return QStringLiteral("waitingForLogin");
    case State::BindingAccount: return QStringLiteral("bindingAccount");
    case State::LoadingPractice: return QStringLiteral("loadingPractice");
    case State::Uploading: return QStringLiteral("uploading");
    case State::Refreshing: return QStringLiteral("refreshing");
    case State::Completed: return QStringLiteral("completed");
    case State::Failed: return QStringLiteral("failed");
    case State::Cancelled: return QStringLiteral("cancelled");
    }
    return QStringLiteral("idle");
}

void KStarSyncController::setState(State state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged();
}

void KStarSyncController::setStatus(const QString &status)
{
    if (m_statusText == status)
        return;
    m_statusText = status;
    emit statusTextChanged();
}

void KStarSyncController::setProgress(int current, int total)
{
    current = qMax(0, current);
    total = qMax(0, total);
    if (m_progressCurrent == current && m_progressTotal == total)
        return;
    m_progressCurrent = current;
    m_progressTotal = total;
    emit progressChanged();
}

void KStarSyncController::setError(const QString &message)
{
    if (m_lastError == message)
        return;
    m_lastError = message;
    emit lastErrorChanged();
}

void KStarSyncController::stopTimers()
{
    m_apiTimeout->stop();
    m_reloginTimeout->stop();
    m_refreshTimeout->stop();
    m_retryTimer->stop();
}

void KStarSyncController::clearApiReply()
{
    ++m_apiGeneration;
    m_apiTimeout->stop();
    m_apiCall = ApiCall::None;
    if (!m_apiReply)
        return;
    disconnect(m_apiReply, nullptr, this, nullptr);
    m_apiReply->abort();
    m_apiReply->deleteLater();
    m_apiReply = nullptr;
}

bool KStarSyncController::validUid(const QString &uid)
{
    const QString value = uid.trimmed();
    if (value.isEmpty() || value.size() > 20 || value.at(0) == QLatin1Char('0'))
        return false;
    for (const QChar ch : value) {
        if (!ch.isDigit())
            return false;
    }
    return true;
}

bool KStarSyncController::validProblemId(const QString &raw)
{
    const QString value = raw.trimmed().toUpper();
    if (value.size() < 2 || value.size() > 64)
        return false;
    if (value.at(0) < QLatin1Char('A') || value.at(0) > QLatin1Char('Z'))
        return false;
    bool hasDigit = false;
    for (const QChar ch : value) {
        if (ch.isDigit()) {
            hasDigit = true;
            continue;
        }
        if (ch < QLatin1Char('A') || ch > QLatin1Char('Z'))
            return false;
    }
    return hasDigit;
}

void KStarSyncController::startSync(const QString &luoguUid,
                                    const QString &cookieHeader)
{
    if (m_busy) {
        setStatus(QStringLiteral("K 星同步正在进行中，请稍候。"));
        return;
    }
    if (!m_account || !m_config) {
        fail(QStringLiteral("同步组件未正确初始化。"));
        return;
    }
    if (!m_account->loggedIn() || m_account->currentUserId().isEmpty()
        || m_account->authTokenForSync().isEmpty()) {
        fail(QStringLiteral("请先登录 KIDE 账号，再同步 K 星。"));
        return;
    }
    const QString uid = luoguUid.trimmed();
    if (!validUid(uid)) {
        fail(QStringLiteral("未能确认当前洛谷 UID，请重新登录洛谷后再试。"));
        return;
    }

    m_luoguUid = uid;
    m_cookieHeader = cookieHeader.trimmed();
    m_expectedUserId = m_account->currentUserId();
    m_lastError.clear();
    m_busy = true;
    m_apiRetry = 0;
    m_privacyReloginDone = false;
    m_items.clear();
    m_total = 0;
    m_batchIndex = 0;
    m_batchRetry = 0;
    m_added = 0;
    m_existing = 0;
    m_processed = 0;
    setProgress(0, 0);
    setState(State::CheckingBinding);
    setStatus(QStringLiteral("正在检查洛谷账号绑定…"));
    sendCheckBinding();
}

void KStarSyncController::cancel()
{
    if (!m_busy)
        return;
    cancelInternal(QStringLiteral("已取消 K 星同步。"), false);
}

void KStarSyncController::cancelInternal(const QString &message, bool emitFailure)
{
    if (!m_busy)
        return;
    clearApiReply();
    if (m_reader)
        m_reader->cancel();
    stopTimers();
    m_busy = false;
    setState(emitFailure ? State::Failed : State::Cancelled);
    setStatus(message);
    setError(message);
    emit finished(message, emitFailure);
}

void KStarSyncController::fail(const QString &message)
{
    if (!m_busy) {
        setState(State::Failed);
        setStatus(message);
        setError(message);
        emit finished(message, true);
        return;
    }
    clearApiReply();
    if (m_reader)
        m_reader->cancel();
    stopTimers();
    m_busy = false;
    setState(State::Failed);
    setStatus(message);
    setError(message);
    emit finished(message, true);
}

void KStarSyncController::finishSuccess(const QString &message)
{
    clearApiReply();
    stopTimers();
    m_busy = false;
    setState(State::Completed);
    setStatus(message);
    setError(QString());
    emit finished(message, false);
}

void KStarSyncController::startRelogin()
{
    setState(State::WaitingForLogout);
    setStatus(QStringLiteral("此洛谷账号尚未绑定，请重新登录洛谷以确认账号…"));
    m_reloginTimeout->start();
    emit logoutRequested();
}

void KStarSyncController::luoguLogoutCompleted()
{
    if (m_state != State::WaitingForLogout)
        return;
    setState(State::WaitingForLogin);
    setStatus(QStringLiteral("请使用原洛谷账号重新登录以确认 UID…"));
    m_reloginTimeout->start();
    emit loginRequested();
}

void KStarSyncController::luoguLoginConfirmed(const QString &luoguUid,
                                              const QString &cookieHeader)
{
    if (m_state != State::WaitingForLogin)
        return;
    const QString uid = luoguUid.trimmed();
    if (!validUid(uid)) {
        reloginFailed(QStringLiteral("重新登录后未能确认洛谷 UID。"));
        return;
    }
    if (!m_luoguUid.isEmpty() && uid != m_luoguUid) {
        reloginFailed(QStringLiteral("重新登录的洛谷 UID 与发起同步时不一致，"
                                     "为避免错误绑定已停止同步。"));
        return;
    }
    m_luoguUid = uid;
    m_cookieHeader = cookieHeader.trimmed();
    // This is already the fresh login requested by this sync.  If the page
    // still looks private, do not force yet another logout/login loop; report
    // it once and let the user retry deliberately.
    m_privacyReloginDone = true;
    m_reloginTimeout->stop();
    setState(State::BindingAccount);
    setStatus(QStringLiteral("正在建立洛谷账号唯一绑定…"));
    sendClaimBinding();
}

void KStarSyncController::luoguLoginCancelled()
{
    if (m_state == State::WaitingForLogin)
        reloginFailed(QStringLiteral("已取消洛谷重新登录，同步未完成。"));
}

void KStarSyncController::reloginFailed(const QString &message)
{
    if (m_state != State::WaitingForLogout && m_state != State::WaitingForLogin)
        return;
    fail(message);
}

void KStarSyncController::luoguSessionChanged(const QString &luoguUid)
{
    if (!m_busy)
        return;
    if (m_state == State::WaitingForLogout
        || m_state == State::WaitingForLogin)
        return;
    const QString uid = luoguUid.trimmed();
    if (!uid.isEmpty() && uid != m_luoguUid) {
        fail(QStringLiteral("同步期间洛谷账号发生了切换，已停止，"
                            "不会把旧账号数据写入当前 KIDE 账号。"));
    }
}

void KStarSyncController::beginPracticeRead()
{
    setState(State::LoadingPractice);
    setStatus(QStringLiteral("正在读取当前洛谷账号的已通过题目…"));
    setProgress(0, 0);
    m_reader->fetch(m_luoguUid, m_cookieHeader);
}

void KStarSyncController::finishWithNeutralMessage(const QString &message)
{
    if (m_reader)
        m_reader->cancel();
    clearApiReply();
    stopTimers();
    m_busy = false;
    setState(State::Failed);
    setStatus(message);
    setError(message);
    // False keeps this as a normal notification rather than a red error toast.
    emit finished(message, false);
}

void KStarSyncController::beginUpload()
{
    setState(State::Uploading);
    setProgress(0, m_total);
    if (m_total == 0) {
        setStatus(QStringLiteral("该洛谷账号暂无已通过题目，正在刷新 K 星…"));
        startRefresh();
        return;
    }
    setStatus(QStringLiteral("正在同步 0 / %1 道题…").arg(m_total));
    sendNextBatch();
}

QNetworkRequest KStarSyncController::makeApiRequest(const QString &path) const
{
    QString base = m_config->baseUrl().trimmed();
    while (base.endsWith(QLatin1Char('/')))
        base.chop(1);
    QNetworkRequest request(QUrl(base + path));
    request.setHeader(QNetworkRequest::ContentTypeHeader,
                      QStringLiteral("application/json"));
    request.setRawHeader("Accept", "application/json");
    request.setRawHeader("Authorization",
                         "Bearer " + m_account->authTokenForSync());
    request.setTransferTimeout(kApiTimeoutMs);
    return request;
}

void KStarSyncController::sendApi(ApiCall call, const QByteArray &method,
                                  const QString &path, const QJsonObject &body)
{
    if (!m_busy || !m_account || !m_config)
        return;
    clearApiReply();
    m_apiCall = call;
    m_apiTimedOut = false;
    const quint64 generation = ++m_apiGeneration;
    const QNetworkRequest request = makeApiRequest(path);
    QNetworkReply *reply = nullptr;
    if (method == QByteArrayLiteral("GET")) {
        reply = m_network->get(request);
    } else {
        reply = m_network->post(request,
                                QJsonDocument(body).toJson(QJsonDocument::Compact));
    }
    m_apiReply = reply;
    m_apiTimeout->start();
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, generation] {
        if (reply != m_apiReply || generation != m_apiGeneration) {
            reply->deleteLater();
            return;
        }
        m_apiReply = nullptr;
        m_apiTimeout->stop();
        const bool timedOut = m_apiTimedOut;
        const int status = reply->attribute(
            QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray payload = reply->readAll();
        reply->deleteLater();
        QJsonObject root;
        const QJsonDocument document = QJsonDocument::fromJson(payload);
        if (document.isObject())
            root = document.object();
        handleApiReply(status, root, timedOut);
    });
}

void KStarSyncController::handleApiReply(int status, const QJsonObject &root,
                                         bool timedOut)
{
    if (!m_busy)
        return;
    const ApiCall call = m_apiCall;
    if (timedOut || status == 0) {
        const QString message = timedOut
            ? QStringLiteral("连接 KIDE 云端超时。")
            : QStringLiteral("无法连接 KIDE 云端。");
        if (call == ApiCall::UploadBatch && m_batchRetry < kMaxBatchRetries) {
            scheduleBatchRetry(message);
            return;
        }
        if ((call == ApiCall::CheckBinding || call == ApiCall::ClaimBinding)
            && m_apiRetry < 1) {
            ++m_apiRetry;
            setStatus(QStringLiteral("%1 正在重试…").arg(message));
            QTimer::singleShot(800, this, [this, call] {
                if (!m_busy)
                    return;
                if (call == ApiCall::CheckBinding)
                    sendCheckBinding();
                else if (call == ApiCall::ClaimBinding)
                    sendClaimBinding();
            });
            return;
        }
        fail(message);
        return;
    }
    if (status == 401) {
        fail(QStringLiteral("KIDE 登录已失效，请重新登录 KIDE 账号后再同步。"));
        return;
    }

    switch (call) {
    case ApiCall::CheckBinding:
        handleCheckBindingReply(status, root);
        break;
    case ApiCall::ClaimBinding:
        handleClaimBindingReply(status, root);
        break;
    case ApiCall::UploadBatch:
        handleUploadReply(status, root);
        break;
    case ApiCall::None:
        fail(QStringLiteral("K 星同步收到未知的云端响应。"));
        break;
    }
}

QString KStarSyncController::errorCode(const QJsonObject &root) const
{
    return root.value(QStringLiteral("error")).toObject()
        .value(QStringLiteral("code")).toString();
}

QString KStarSyncController::serverMessage(const QJsonObject &root) const
{
    return root.value(QStringLiteral("error")).toObject()
        .value(QStringLiteral("message")).toString();
}

void KStarSyncController::failBindingResponse(int status, const QJsonObject &root)
{
    const QString code = errorCode(root);
    if (code == QStringLiteral("binding_conflict")) {
        fail(QStringLiteral("此洛谷账号已绑定其他 KIDE 账号，无法重复同步 K 星。"));
        return;
    }
    if (code == QStringLiteral("binding_required")) {
        fail(QStringLiteral("该洛谷账号尚未绑定当前 KIDE 账号，请重新登录洛谷后同步。"));
        return;
    }
    if (code == QStringLiteral("rate_limited")) {
        fail(QStringLiteral("KIDE 云端请求过于频繁，请稍后再试。"));
        return;
    }
    if (status >= 500) {
        fail(QStringLiteral("KIDE 云端暂时不可用（HTTP %1）。").arg(status));
        return;
    }
    const QString detail = serverMessage(root);
    fail(detail.isEmpty()
        ? QStringLiteral("KIDE 云端拒绝了同步请求（HTTP %1）。").arg(status)
        : QStringLiteral("KIDE 云端拒绝了同步请求：%1").arg(detail));
}

void KStarSyncController::sendCheckBinding()
{
    setState(State::CheckingBinding);
    setStatus(QStringLiteral("正在检查洛谷账号绑定…"));
    sendApi(ApiCall::CheckBinding, QByteArrayLiteral("GET"),
            QStringLiteral("/v1/oj/bindings/luogu/%1").arg(m_luoguUid),
            {});
}

void KStarSyncController::handleCheckBindingReply(int status,
                                                  const QJsonObject &root)
{
    if (status != 200) {
        failBindingResponse(status, root);
        return;
    }
    const bool bound = root.value(QStringLiteral("bound")).toBool(false);
    const bool owned = root.value(QStringLiteral("owned_by_current")).toBool(false);
    if (bound && owned) {
        m_apiRetry = 0;
        beginPracticeRead();
        return;
    }
    if (bound) {
        fail(QStringLiteral("此洛谷账号已绑定其他 KIDE 账号，无法重复同步 K 星。"));
        return;
    }
    m_apiRetry = 0;
    startRelogin();
}

void KStarSyncController::sendClaimBinding()
{
    QJsonObject body;
    body.insert(QStringLiteral("oj"), QStringLiteral("luogu"));
    body.insert(QStringLiteral("external_uid"), m_luoguUid);
    sendApi(ApiCall::ClaimBinding, QByteArrayLiteral("POST"),
            QStringLiteral("/v1/oj/bindings"), body);
}

void KStarSyncController::handleClaimBindingReply(int status,
                                                  const QJsonObject &root)
{
    if (status == 200 || status == 201) {
        m_apiRetry = 0;
        beginPracticeRead();
        return;
    }
    failBindingResponse(status, root);
}

void KStarSyncController::sendNextBatch()
{
    if (m_batchIndex >= m_total) {
        startRefresh();
        return;
    }
    const int count = qMin(kBatchSize, m_total - m_batchIndex);
    QJsonArray items;
    for (int i = 0; i < count; ++i) {
        const LuoguPracticeItem &item = m_items.at(m_batchIndex + i);
        QJsonObject entry;
        entry.insert(QStringLiteral("problem_id"), item.problemId);
        entry.insert(QStringLiteral("difficulty"), item.difficulty);
        items.append(entry);
    }
    QJsonObject body;
    body.insert(QStringLiteral("oj"), QStringLiteral("luogu"));
    body.insert(QStringLiteral("external_uid"), m_luoguUid);
    body.insert(QStringLiteral("items"), items);
    setStatus(QStringLiteral("正在同步 %1 / %2 道题…")
                  .arg(m_processed).arg(m_total));
    sendApi(ApiCall::UploadBatch, QByteArrayLiteral("POST"),
            QStringLiteral("/v1/oj/solved-batches"), body);
}

void KStarSyncController::scheduleBatchRetry(const QString &message)
{
    if (m_batchRetry >= kMaxBatchRetries) {
        fail(QStringLiteral("批量上传失败：%1").arg(message));
        return;
    }
    ++m_batchRetry;
    setStatus(QStringLiteral("%1 正在重试（%2/%3）…")
                  .arg(message).arg(m_batchRetry).arg(kMaxBatchRetries));
    m_retryTimer->start(900 * m_batchRetry);
}

void KStarSyncController::handleUploadReply(int status, const QJsonObject &root)
{
    if (status == 409) {
        failBindingResponse(status, root);
        return;
    }
    if (status == 429 || status >= 500) {
        scheduleBatchRetry(QStringLiteral("KIDE 云端暂时不可用（HTTP %1）")
                               .arg(status));
        return;
    }
    if (status != 200) {
        failBindingResponse(status, root);
        return;
    }
    const int batchCount = qMin(kBatchSize, m_total - m_batchIndex);
    const int received = root.value(QStringLiteral("received"))
                             .toInt(batchCount);
    m_added += root.value(QStringLiteral("added")).toInt(0);
    m_existing += root.value(QStringLiteral("existing")).toInt(0);
    m_batchIndex += batchCount;
    m_processed += qMax(0, qMin(received, batchCount));
    m_batchRetry = 0;
    setProgress(m_processed, m_total);
    if (m_batchIndex >= m_total) {
        startRefresh();
        return;
    }
    setStatus(QStringLiteral("正在同步 %1 / %2 道题…")
                  .arg(m_processed).arg(m_total));
    sendNextBatch();
}

void KStarSyncController::startRefresh()
{
    setState(State::Refreshing);
    setProgress(m_total, m_total);
    setStatus(QStringLiteral("K 星已上传，正在刷新当前账号的 K 星数据…"));
    m_refreshTimeout->start();
    m_account->retrySolvedSync();
}

void KStarSyncController::finishAfterRefresh(bool timedOut)
{
    m_refreshTimeout->stop();
    if (!m_busy)
        return;
    const QString base = QStringLiteral(
        "K 星同步完成：已通过 %1 道，新增 %2 颗，已有 %3 颗。")
        .arg(m_total).arg(m_added).arg(m_existing);
    finishSuccess(timedOut
        ? base + QStringLiteral("本地刷新稍后会在下次登录时完成。")
        : base);
}
