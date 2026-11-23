#include "account/KideAccountController.h"

#include "account/KideRemoteApiConfig.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>

namespace {
constexpr int kSolvedPageSize = 500;
constexpr int kPendingLimit = 500;

bool parseSolvedRecord(const QJsonObject &object, SolvedProblemRecord *record)
{
    if (!record)
        return false;
    const QString oj = object.value(QStringLiteral("oj")).toString().trimmed().toLower();
    const QString problem = object.value(QStringLiteral("problem_id")).toString().trimmed().toUpper();
    if (oj.isEmpty() || problem.isEmpty())
        return false;
    int difficulty = -1;
    const QJsonValue difficultyValue = object.value(QStringLiteral("difficulty"));
    if (difficultyValue.isDouble()) {
        const int value = difficultyValue.toInt(-1);
        if (value >= 0)
            difficulty = value;
    }
    QDateTime acceptedAt = QDateTime::fromString(
        object.value(QStringLiteral("accepted_at")).toString(), Qt::ISODateWithMs);
    if (!acceptedAt.isValid()) {
        acceptedAt = QDateTime::fromString(
            object.value(QStringLiteral("accepted_at")).toString(), Qt::ISODate);
    }
    record->ojCode = oj;
    record->problemId = problem;
    record->difficulty = difficulty;
    record->acceptedAt = acceptedAt;
    return true;
}
}

QString KideAccountController::pendingSolvedPath() const
{
    QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (directory.isEmpty())
        directory = QDir::homePath() + QStringLiteral("/.kide");
    QDir().mkpath(directory);
    return directory + QStringLiteral("/solved-pending.json");
}

void KideAccountController::loadPendingSolved()
{
    if (m_pendingSolvedLoaded)
        return;
    m_pendingSolvedLoaded = true;
    QFile file(pendingSolvedPath());
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isArray())
        return;
    const QJsonArray entries = document.array();
    for (const QJsonValue &value : entries) {
        if (!value.isObject() || m_pendingSolved.size() >= kPendingLimit)
            break;
        const QJsonObject object = value.toObject();
        PendingSolved pending;
        pending.userId = object.value(QStringLiteral("userId")).toString();
        pending.ojCode = object.value(QStringLiteral("oj")).toString().trimmed().toLower();
        pending.problemId = object.value(QStringLiteral("problem_id")).toString().trimmed().toUpper();
        pending.recordId = object.value(QStringLiteral("record_id")).toString().trimmed();
        pending.externalUid = object.value(QStringLiteral("external_uid")).toString().trimmed();
        pending.difficulty = object.value(QStringLiteral("difficulty")).toInt(-1);
        pending.capturedAt = static_cast<qint64>(
            object.value(QStringLiteral("capturedAt")).toDouble(0));
        if (!pending.userId.isEmpty() && !pending.ojCode.isEmpty()
            && !pending.problemId.isEmpty()) {
            m_pendingSolved.append(pending);
        }
    }
}

void KideAccountController::savePendingSolved()
{
    QJsonArray entries;
    for (const PendingSolved &pending : m_pendingSolved) {
        QJsonObject object;
        object.insert(QStringLiteral("userId"), pending.userId);
        object.insert(QStringLiteral("oj"), pending.ojCode);
        object.insert(QStringLiteral("problem_id"), pending.problemId);
        object.insert(QStringLiteral("record_id"), pending.recordId);
        object.insert(QStringLiteral("external_uid"), pending.externalUid);
        object.insert(QStringLiteral("difficulty"), pending.difficulty);
        object.insert(QStringLiteral("capturedAt"), static_cast<double>(pending.capturedAt));
        entries.append(object);
    }
    QSaveFile file(pendingSolvedPath());
    if (!file.open(QIODevice::WriteOnly))
        return;
    file.write(QJsonDocument(entries).toJson(QJsonDocument::Compact));
    if (!file.commit())
        return;
}

void KideAccountController::enqueueSolved(const QString &userId, const QString &ojCode,
                                           const QString &problemId, const QString &recordId,
                                           int difficulty, const QString &externalUid)
{
    loadPendingSolved();
    for (const PendingSolved &existing : m_pendingSolved) {
        if (existing.userId == userId
            && existing.ojCode.compare(ojCode, Qt::CaseInsensitive) == 0
            && existing.problemId.compare(problemId, Qt::CaseInsensitive) == 0) {
            return;
        }
    }
    if (m_pendingSolved.size() >= kPendingLimit)
        return;
    PendingSolved pending;
    pending.userId = userId;
    pending.ojCode = ojCode;
    pending.problemId = problemId;
    pending.recordId = recordId;
    pending.externalUid = externalUid;
    pending.difficulty = difficulty;
    pending.capturedAt = QDateTime::currentMSecsSinceEpoch();
    m_pendingSolved.append(pending);
    savePendingSolved();
    flushPendingSolved();
}

void KideAccountController::recordAcceptedProblem(const QString &ojCode,
                                                   const QString &problemId,
                                                   const QString &recordId,
                                                   int difficulty,
                                                   const QString &submissionUsername,
                                                   const QString &luoguUid)
{
    if (!m_loggedIn || m_currentUserId.isEmpty() || m_token.isEmpty())
        return;
    if (submissionUsername.trimmed().isEmpty()
        || submissionUsername != m_currentUser)
        return;
    const QString oj = ojCode.trimmed().toLower();
    const QString problem = problemId.trimmed().toUpper();
    if (oj != QStringLiteral("luogu") || problem.size() < 2 || problem.size() > 64)
        return;
    const QString externalUid = luoguUid.trimmed();
    if (externalUid.isEmpty() || externalUid.size() > 20) {
        setLastError(QStringLiteral("未能确认当前洛谷 UID；本次 AC 未自动记入历史过题，"
                                    "请先重新登录洛谷后再同步。"));
        return;
    }
    for (const QChar ch : externalUid) {
        if (!ch.isDigit()) {
            setLastError(QStringLiteral("洛谷 UID 无效；本次 AC 未自动记入历史过题。"));
            return;
        }
    }
    bool hasDigit = false;
    for (const QChar ch : problem) {
        if (ch.isDigit()) {
            hasDigit = true;
            continue;
        }
        if (ch < QLatin1Char('A') || ch > QLatin1Char('Z'))
            return;
    }
    if (!hasDigit)
        return;
    const QString record = recordId.trimmed();
    if (record.size() > 20)
        return;
    for (const QChar ch : record) {
        if (!ch.isDigit())
            return;
    }
    if (difficulty < 0 || difficulty > 8)
        difficulty = -1;
    // The terminal AC has already been confirmed by the official record.  Show
    // it immediately instead of waiting for a later cloud sync; the queued
    // upload remains idempotent and only reconciles server metadata.
    SolvedProblemRecord accepted;
    accepted.ojCode = oj;
    accepted.problemId = problem;
    accepted.difficulty = difficulty;
    accepted.acceptedAt = QDateTime::currentDateTimeUtc();
    m_solvedProblems.upsert(accepted);
    enqueueSolved(m_currentUserId, oj, problem, record, difficulty, externalUid);
}

void KideAccountController::startSolvedSync()
{
    if (!m_loggedIn || m_currentUserId.isEmpty() || m_token.isEmpty())
        return;
    ++m_solvedSyncGeneration;
    if (m_solvedSyncReply) {
        disconnect(m_solvedSyncReply, nullptr, this, nullptr);
        m_solvedSyncReply->abort();
        m_solvedSyncReply->deleteLater();
        m_solvedSyncReply = nullptr;
    }
    m_solvedCursor.clear();
    m_solvedSyncRetry = 0;
    m_solvedProblems.clear();
    m_solvedProblems.beginSync();
    loadPendingSolved();
    flushPendingSolved();
    qInfo("KIDE solved sync started for %s", qPrintable(m_currentUser));
    requestSolvedPage(m_solvedSyncGeneration);
}

void KideAccountController::retrySolvedSync()
{
    if (!m_loggedIn || m_currentUserId.isEmpty() || m_token.isEmpty())
        return;
    startSolvedSync();
}

void KideAccountController::resetSolvedState()
{
    ++m_solvedSyncGeneration;
    ++m_solvedUploadGeneration;
    if (m_solvedSyncReply) {
        disconnect(m_solvedSyncReply, nullptr, this, nullptr);
        m_solvedSyncReply->abort();
        m_solvedSyncReply->deleteLater();
        m_solvedSyncReply = nullptr;
    }
    if (m_solvedUploadReply) {
        disconnect(m_solvedUploadReply, nullptr, this, nullptr);
        m_solvedUploadReply->abort();
        m_solvedUploadReply->deleteLater();
        m_solvedUploadReply = nullptr;
    }
    m_solvedCursor.clear();
    m_solvedSyncRetry = 0;
    m_solvedUploadRetry = 0;
    m_pendingSolved.clear();
    m_pendingSolvedLoaded = false;
    m_currentUserId.clear();
    m_solvedProblems.clear();
}

void KideAccountController::requestSolvedPage(quint64 generation)
{
    if (generation != m_solvedSyncGeneration || !m_loggedIn || m_token.isEmpty())
        return;
    QString path = QStringLiteral("/v1/me/solved-problems?limit=%1").arg(kSolvedPageSize);
    if (!m_solvedCursor.isEmpty()) {
        path += QStringLiteral("&cursor=")
            + QString::fromLatin1(QUrl::toPercentEncoding(m_solvedCursor));
    }
    QString error;
    QNetworkRequest request = makeRequest(path, false, &error);
    if (error.isEmpty() && !configureSsl(request, &error))
        return;
    if (!error.isEmpty()) {
        m_solvedProblems.failSync(error);
        return;
    }
    request.setRawHeader("Authorization", QByteArray("Bearer ") + m_token);
    m_solvedSyncReply = m_network->get(request);
    connect(m_solvedSyncReply, &QNetworkReply::finished, this, [this, generation] {
        if (generation != m_solvedSyncGeneration || !m_solvedSyncReply)
            return;
        QNetworkReply *reply = m_solvedSyncReply;
        m_solvedSyncReply = nullptr;
        handleSolvedSyncReply(reply, generation);
        reply->deleteLater();
    });
}

void KideAccountController::handleSolvedSyncReply(QNetworkReply *reply, quint64 generation)
{
    if (generation != m_solvedSyncGeneration)
        return;
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QJsonDocument document = QJsonDocument::fromJson(reply->readAll());
    if (status == 200 && document.isObject()) {
        const QJsonArray items = document.object().value(QStringLiteral("items")).toArray();
        for (const QJsonValue &value : items) {
            SolvedProblemRecord record;
            if (value.isObject() && parseSolvedRecord(value.toObject(), &record))
                m_solvedProblems.upsert(record);
        }
        const QString nextCursor = document.object()
            .value(QStringLiteral("next_cursor")).toString();
        if (!nextCursor.isEmpty() && nextCursor != m_solvedCursor) {
            m_solvedCursor = nextCursor;
            m_solvedSyncRetry = 0;
            requestSolvedPage(generation);
            return;
        }
        m_solvedCursor = nextCursor;
        m_solvedSyncRetry = 0;
        m_solvedProblems.finishSync();
        qInfo("KIDE solved sync complete for %s: %d items",
              qPrintable(m_currentUser), m_solvedProblems.count());
        flushPendingSolved();
        return;
    }
    if (status == 401) {
        m_solvedProblems.failSync(QStringLiteral("登录状态已失效，无法同步做题记录。"));
        return;
    }
    m_solvedSyncRetry++;
    if (m_solvedSyncRetry > 3) {
        m_solvedProblems.failSync(QStringLiteral("无法同步云端做题记录，请稍后重试。"));
        return;
    }
    scheduleSolvedSyncRetry(generation);
}

void KideAccountController::scheduleSolvedSyncRetry(quint64 generation)
{
    const int delayMs = 2000 << (m_solvedSyncRetry - 1);
    QTimer::singleShot(delayMs, this, [this, generation] {
        if (generation == m_solvedSyncGeneration && m_loggedIn)
            requestSolvedPage(generation);
    });
}

void KideAccountController::flushPendingSolved()
{
    if (!m_loggedIn || m_currentUserId.isEmpty() || m_token.isEmpty()
        || m_solvedUploadReply)
        return;
    int index = -1;
    for (int i = 0; i < m_pendingSolved.size(); ++i) {
        if (m_pendingSolved.at(i).userId == m_currentUserId) {
            index = i;
            break;
        }
    }
    if (index < 0)
        return;
    const PendingSolved pending = m_pendingSolved.at(index);
    QJsonObject body;
    body.insert(QStringLiteral("oj"), pending.ojCode);
    body.insert(QStringLiteral("problem_id"), pending.problemId);
    body.insert(QStringLiteral("record_id"), pending.recordId);
    if (!pending.externalUid.isEmpty())
        body.insert(QStringLiteral("external_uid"), pending.externalUid);
    if (pending.difficulty >= 0)
        body.insert(QStringLiteral("difficulty"), pending.difficulty);
    QString error;
    QNetworkRequest request = makeRequest(QStringLiteral("/v1/me/solved-problems"),
                                          true, &error);
    if (error.isEmpty() && !configureSsl(request, &error))
        return;
    if (!error.isEmpty()) {
        setLastError(error);
        return;
    }
    request.setRawHeader("Authorization", QByteArray("Bearer ") + m_token);
    const quint64 generation = ++m_solvedUploadGeneration;
    m_solvedUploadReply = m_network->post(
        request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(m_solvedUploadReply, &QNetworkReply::finished, this, [this, generation] {
        if (generation != m_solvedUploadGeneration || !m_solvedUploadReply)
            return;
        QNetworkReply *reply = m_solvedUploadReply;
        m_solvedUploadReply = nullptr;
        handleSolvedUploadReply(reply, generation);
        reply->deleteLater();
    });
}

void KideAccountController::handleSolvedUploadReply(QNetworkReply *reply, quint64 generation)
{
    if (generation != m_solvedUploadGeneration)
        return;
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QJsonDocument document = QJsonDocument::fromJson(reply->readAll());
    QJsonObject root;
    if (document.isObject())
        root = document.object();

    auto removeFirstForCurrentUser = [this]() {
        for (int i = 0; i < m_pendingSolved.size(); ++i) {
            if (m_pendingSolved.at(i).userId == m_currentUserId) {
                m_pendingSolved.removeAt(i);
                return;
            }
        }
    };

    if (status == 200 || status == 201) {
        removeFirstForCurrentUser();
        savePendingSolved();
        const QJsonObject item = root.value(QStringLiteral("item")).toObject();
        SolvedProblemRecord record;
        if (parseSolvedRecord(item, &record))
            m_solvedProblems.upsert(record);
        qInfo("KIDE solved record uploaded: %s/%s",
              qPrintable(record.ojCode), qPrintable(record.problemId));
        m_solvedUploadRetry = 0;
        flushPendingSolved();
        return;
    }
    if (status == 401) {
        setLastError(QStringLiteral("登录状态已失效，做题记录暂时无法上传。"));
        return;
    }
    if (status == 409) {
        removeFirstForCurrentUser();
        savePendingSolved();
        const QString code = root.value(QStringLiteral("error")).toObject()
            .value(QStringLiteral("code")).toString();
        setLastError(code == QStringLiteral("binding_conflict")
            ? QStringLiteral("此洛谷账号已绑定其他 KIDE 账号，本次 AC 未记入历史过题。")
            : QStringLiteral("此洛谷账号尚未绑定当前 KIDE 账号，"
                             "本次 AC 未记入历史过题；请先同步数据。"));
        m_solvedUploadRetry = 0;
        flushPendingSolved();
        return;
    }
    if (status >= 400 && status < 500 && status != 429) {
        // The server rejected the metadata; keeping it would retry forever.
        removeFirstForCurrentUser();
        savePendingSolved();
        setLastError(QStringLiteral("一条做题记录未通过服务器校验，已跳过。"));
        m_solvedUploadRetry = 0;
        flushPendingSolved();
        return;
    }
    m_solvedUploadRetry++;
    if (m_solvedUploadRetry > 5) {
        setLastError(QStringLiteral("做题记录上传失败，将在下次登录时重试。"));
        return;
    }
    const int delayMs = status == 429 ? 5000
                                      : qMin(30000, 2000 << (m_solvedUploadRetry - 1));
    const quint64 retryGeneration = m_solvedUploadGeneration;
    QTimer::singleShot(delayMs, this, [this, retryGeneration] {
        if (retryGeneration == m_solvedUploadGeneration && m_loggedIn)
            flushPendingSolved();
    });
}
