#include "luogu/LuoguPracticeReader.h"

#include <algorithm>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QNetworkCookieJar>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSet>
#include <QTimer>
#include <QUrl>

namespace {
constexpr auto kPracticeBaseUrl = "https://www.luogu.com.cn/user/%1/practice";
constexpr int kMaxAttempts = 3;
constexpr int kMaxRedirects = 5;
constexpr int kRequestTimeoutMs = 25000;

bool validProblemId(const QString &raw, QString *normalized)
{
    const QString value = raw.trimmed().toUpper();
    if (value.size() < 2 || value.size() > 64)
        return false;
    if (value.at(0) < QLatin1Char('A') || value.at(0) > QLatin1Char('Z'))
        return false;
    bool hasDigit = false;
    for (const QChar ch : value) {
        if (ch >= QLatin1Char('0') && ch <= QLatin1Char('9')) {
            hasDigit = true;
            continue;
        }
        if ((ch < QLatin1Char('A') || ch > QLatin1Char('Z'))
            && ch != QLatin1Char('_') && ch != QLatin1Char('-'))
            return false;
    }
    if (!hasDigit)
        return false;
    if (normalized)
        *normalized = value;
    return true;
}

QString jsonUidString(const QJsonValue &value)
{
    if (value.isString())
        return value.toString().trimmed();
    if (value.isDouble())
        return QString::number(static_cast<qint64>(value.toDouble()));
    return {};
}
}

LuoguPracticeReader::LuoguPracticeReader(QObject *parent)
    : QObject(parent)
    , m_network(new QNetworkAccessManager(this))
    , m_timeout(new QTimer(this))
{
    // Keep the C3VK redirect cookie in memory for this single user-triggered
    // page read.  No browser profile, cookie database or credential is touched.
    m_network->setCookieJar(new QNetworkCookieJar(m_network));
    m_timeout->setSingleShot(true);
    m_timeout->setInterval(kRequestTimeoutMs);
    connect(m_timeout, &QTimer::timeout, this, [this] {
        if (!m_active || !m_reply)
            return;
        m_timedOut = true;
        // abort() emits finished synchronously; handleReply() owns the single
        // retry path so a timeout cannot schedule two competing requests.
        m_reply->abort();
    });
}

void LuoguPracticeReader::fetch(const QString &uid, const QString &cookieHeader)
{
    cancel();
    m_uid = uid.trimmed();
    m_cookieHeader = cookieHeader.trimmed();
    m_attempt = 0;
    m_redirects = 0;
    m_active = true;
    emit progressText(QStringLiteral("正在后台读取洛谷公开练习页…"));
    startRequest(QUrl(QString::fromLatin1(kPracticeBaseUrl).arg(m_uid)));
}

void LuoguPracticeReader::cancel()
{
    m_active = false;
    m_timeout->stop();
    clearReply();
    m_cookieHeader.clear();
}

void LuoguPracticeReader::clearReply()
{
    if (!m_reply)
        return;
    disconnect(m_reply, nullptr, this, nullptr);
    m_reply->abort();
    m_reply->deleteLater();
    m_reply = nullptr;
}

void LuoguPracticeReader::startRequest(const QUrl &url, bool allowRedirectRetry)
{
    Q_UNUSED(allowRedirectRetry);
    if (!m_active)
        return;
    clearReply();
    m_timedOut = false;
    m_timeout->start();

    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QVariant::fromValue(QNetworkRequest::ManualRedirectPolicy));
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("KIDE/0.1 (Qt)"));
    request.setRawHeader("Accept", "text/html,application/xhtml+xml");
    request.setRawHeader("Accept-Language", "zh-CN,zh;q=0.9");
    if (!m_cookieHeader.isEmpty())
        request.setRawHeader("Cookie", m_cookieHeader.toUtf8());
    m_reply = m_network->get(request);
    connect(m_reply, &QNetworkReply::finished, this, [this, reply = m_reply] {
        if (reply == m_reply)
            handleReply(reply);
    });
}

void LuoguPracticeReader::handleReply(QNetworkReply *reply)
{
    if (!m_active || reply != m_reply)
        return;
    m_timeout->stop();
    const int status = reply->attribute(
        QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();
    const QUrl requestedUrl = reply->request().url();
    const QUrl location = reply->attribute(
        QNetworkRequest::RedirectionTargetAttribute).toUrl();

    if (status == 301 || status == 302 || status == 303 || status == 307
        || status == 308) {
        if (location.isEmpty()) {
            fail(QStringLiteral("洛谷练习页返回了无目标的重定向。"));
            return;
        }
        if (++m_redirects > kMaxRedirects) {
            fail(QStringLiteral("洛谷练习页重定向次数过多。"));
            return;
        }
        const QUrl target = location.isRelative()
            ? requestedUrl.resolved(location) : location;
        if (target.host() != QStringLiteral("www.luogu.com.cn")
            && target.host() != QStringLiteral("luogu.com.cn")) {
            fail(QStringLiteral("洛谷练习页重定向到了非洛谷地址。"));
            return;
        }
        clearReply();
        startRequest(target);
        return;
    }

    if (status == 200) {
        if (body.isEmpty()) {
            fail(QStringLiteral("洛谷练习页内容为空，未写入任何 K 星。"));
            return;
        }
        LuoguPracticeData data;
        QString parseError;
        bool privacy = false;
        if (!parsePracticeHtml(body, m_uid, &data, &parseError, &privacy)) {
            if (privacy) {
                m_active = false;
                clearReply();
                emit privacyBlocked(parseError);
            } else {
                fail(parseError);
            }
            return;
        }
        m_active = false;
        clearReply();
        emit progressText(QStringLiteral("已读取 %1 道已通过题目，正在校验…")
                              .arg(data.total));
        emit finished(data);
        return;
    }

    if (status == 429 || status == 503) {
        scheduleRetry(QStringLiteral("洛谷暂时限制了访问（HTTP %1）").arg(status));
        return;
    }
    if (status == 401 || status == 403) {
        fail(QStringLiteral("洛谷拒绝读取公开练习页（HTTP %1）。").arg(status));
        return;
    }
    if (status == 404) {
        fail(QStringLiteral("未找到该洛谷 UID 的公开练习页。"));
        return;
    }
    if (status == 0) {
        scheduleRetry(m_timedOut
            ? QStringLiteral("读取洛谷练习页超时")
            : QStringLiteral("网络连接失败：%1").arg(reply->errorString()));
        return;
    }
    fail(QStringLiteral("洛谷练习页返回 HTTP %1。").arg(status));
}

void LuoguPracticeReader::scheduleRetry(const QString &error)
{
    m_timeout->stop();
    clearReply();
    if (!m_active)
        return;
    if (m_attempt >= kMaxAttempts - 1) {
        fail(error);
        return;
    }
    ++m_attempt;
    emit progressText(QStringLiteral("%1；正在重试 %2/%3…")
                          .arg(error).arg(m_attempt).arg(kMaxAttempts - 1));
    QTimer::singleShot(700 * m_attempt, this, [this] {
        if (!m_active)
            return;
        startRequest(QUrl(QString::fromLatin1(kPracticeBaseUrl).arg(m_uid)));
    });
}

void LuoguPracticeReader::fail(const QString &message)
{
    m_active = false;
    m_timeout->stop();
    clearReply();
    emit failed(message);
}

bool LuoguPracticeReader::parsePracticeHtml(const QByteArray &html,
                                             const QString &expectedUid,
                                             LuoguPracticeData *data,
                                             QString *error,
                                             bool *privacyBlocked)
{
    if (error)
        error->clear();
    if (privacyBlocked)
        *privacyBlocked = false;
    if (!data) {
        if (error)
            *error = QStringLiteral("内部解析目标为空。");
        return false;
    }
    const QString document = QString::fromUtf8(html);
    static const QRegularExpression contextPattern(
        QStringLiteral("<script[^>]*id=\"lentille-context\"[^>]*>(.*?)</script>"),
        QRegularExpression::DotMatchesEverythingOption
            | QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = contextPattern.match(document);
    if (!match.hasMatch()) {
        if (error)
            *error = QStringLiteral("洛谷练习页结构已变化：未找到 lentille-context 数据。");
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument json = QJsonDocument::fromJson(
        match.captured(1).toUtf8(), &parseError);
    if (!json.isObject()) {
        if (error)
            *error = QStringLiteral("洛谷练习页数据不是有效 JSON：%1")
                         .arg(parseError.errorString());
        return false;
    }
    const QJsonObject root = json.object();
    const QJsonObject contextData = root.value(QStringLiteral("data")).toObject();
    if (contextData.isEmpty()) {
        if (error)
            *error = QStringLiteral("洛谷练习页没有用户数据。");
        return false;
    }
    const QString actualUid = jsonUidString(
        contextData.value(QStringLiteral("user")).toObject()
            .value(QStringLiteral("uid")));
    if (!expectedUid.isEmpty() && actualUid != expectedUid) {
        if (error)
            *error = QStringLiteral("读取到的洛谷 UID 与当前登录 UID 不一致。");
        return false;
    }
    if (contextData.value(QStringLiteral("privacy")).toBool(false)) {
        if (privacyBlocked)
            *privacyBlocked = true;
        if (error)
            *error = QStringLiteral("该洛谷账号的练习数据未公开，"
                                    "无法读取已通过题目。");
        return false;
    }
    const QJsonValue passedValue = contextData.value(QStringLiteral("passed"));
    if (!passedValue.isArray()) {
        if (error)
            *error = QStringLiteral("洛谷练习页未提供“已通过的题目”列表。");
        return false;
    }

    LuoguPracticeData parsed;
    parsed.uid = actualUid;
    for (int difficulty = 0; difficulty <= 8; ++difficulty)
        parsed.countsByDifficulty.insert(difficulty, 0);

    QSet<QString> seen;
    const QJsonArray passed = passedValue.toArray();
    for (const QJsonValue &value : passed) {
        if (!value.isObject()) {
            if (error)
                *error = QStringLiteral("已通过题目列表中存在无效条目。");
            return false;
        }
        const QJsonObject object = value.toObject();
        QString problemId;
        const QString rawProblemId = object.value(QStringLiteral("pid")).toString();
        if (!validProblemId(rawProblemId, &problemId)) {
            if (error)
                *error = QStringLiteral("已通过题目列表中存在非法题号：%1")
                             .arg(rawProblemId.left(64));
            return false;
        }
        const QJsonValue difficultyValue = object.value(QStringLiteral("difficulty"));
        const int difficulty = difficultyValue.isDouble()
            ? difficultyValue.toInt(-1) : -1;
        if (difficulty < 0 || difficulty > 8) {
            if (error)
                *error = QStringLiteral("题目 %1 的难度不在 0–8 范围内。")
                             .arg(problemId);
            return false;
        }
        if (seen.contains(problemId)) {
            // Duplicate relations are idempotent only if they agree.
            const auto existing = std::find_if(
                parsed.items.cbegin(), parsed.items.cend(),
                [&problemId](const LuoguPracticeItem &item) {
                    return item.problemId == problemId;
                });
            if (existing == parsed.items.cend()
                || existing->difficulty != difficulty) {
                if (error)
                    *error = QStringLiteral("题目 %1 在页面中重复且难度冲突。")
                                 .arg(problemId);
                return false;
            }
            continue;
        }
        seen.insert(problemId);
        parsed.items.append({problemId, difficulty});
        parsed.countsByDifficulty[difficulty] += 1;
    }

    const QJsonValue reported = contextData.value(QStringLiteral("user"))
        .toObject().value(QStringLiteral("passedProblemCount"));
    if (!reported.isDouble()) {
        if (error)
            *error = QStringLiteral("洛谷页面没有提供已通过题目统计，"
                                    "无法确认数据完整性。");
        return false;
    }
    parsed.reportedCount = reported.toInt(-1);
    if (parsed.reportedCount < 0) {
        if (error)
            *error = QStringLiteral("洛谷页面的已通过题目统计无效。");
        return false;
    }
    parsed.total = parsed.items.size();
    if (parsed.total != parsed.reportedCount) {
        if (error)
            *error = QStringLiteral(
                "洛谷页面统计为 %1 道，但实际解析到 %2 道；为避免不完整同步，"
                "本次未写入云端。").arg(parsed.reportedCount).arg(parsed.total);
        return false;
    }
    if (data)
        *data = parsed;
    return true;
}
