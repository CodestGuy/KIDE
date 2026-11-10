#include "luogu/LuoguProblemProvider.h"

#include "judge/SampleExtractor.h"
#include "luogu/LuoguProvider.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>

namespace {

QString stringValue(const QJsonObject &object, const char *key)
{
    const QJsonValue value = object.value(QLatin1String(key));
    return value.isString() ? value.toString() : QString();
}

int firstInt(const QJsonArray &array, int fallback = 0)
{
    return array.isEmpty() ? fallback : array.at(0).toInt(fallback);
}

QString buildMarkdown(const QString &background, const QString &description,
                      const QString &formatI, const QString &formatO, const QString &hint)
{
    QString markdown;
    const auto append = [&markdown](const QString &heading, const QString &body) {
        if (body.trimmed().isEmpty())
            return;
        if (!markdown.isEmpty())
            markdown += QStringLiteral("\n\n");
        if (!heading.isEmpty())
            markdown += QStringLiteral("## %1\n\n").arg(heading);
        markdown += body.trimmed();
    };
    // Luogu exposes background and description as distinct fields.  B2007 has
    // no background, while P1001 has both; treating description as the whole
    // statement loses the actual problem text on many problems.
    append(QStringLiteral("题目背景"), background);
    append(QStringLiteral("题目描述"), description);
    append(QStringLiteral("输入格式"), formatI);
    append(QStringLiteral("输出格式"), formatO);
    append(QStringLiteral("提示"), hint);
    return markdown;
}

} // namespace

LuoguProblemProvider::LuoguProblemProvider(QObject *parent)
    : QObject(parent)
{
    qRegisterMetaType<ProblemData>("ProblemData");
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(20000);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        QNetworkReply *reply = m_reply;
        if (!reply)
            return;
        m_reply = nullptr;
        reply->abort();
        reply->deleteLater();
        if (m_loading) {
            m_loading = false;
            emit loadingChanged(false);
            emit loadFailed(QStringLiteral("获取洛谷题面超时，请检查网络后重试。"));
        }
    });
}

void LuoguProblemProvider::fetch(const QString &problemId)
{
    if (m_reply) {
        QNetworkReply *oldReply = m_reply;
        m_reply = nullptr;
        oldReply->abort();
        oldReply->deleteLater();
    }
    m_timeout.stop();

    m_requestedProblemId = problemId;
    const QString url = QStringLiteral("https://www.luogu.com.cn/problem/%1?_contentOnly=1").arg(problemId);
    QNetworkRequest request{QUrl(url)};
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("KIDE/0.1 (Windows; Qt %1)").arg(QString::fromLatin1(qVersion())));
    request.setRawHeader("Accept", "text/html,application/xhtml+xml,application/json;q=0.9");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(20000);

    m_loading = true;
    emit loadingChanged(true);
    m_reply = m_network.get(request);
    m_timeout.start();
    connect(m_reply, &QNetworkReply::finished, this, &LuoguProblemProvider::handleFinished);
}

void LuoguProblemProvider::handleFinished()
{
    QNetworkReply *reply = m_reply;
    if (!reply)
        return;
    m_reply = nullptr;
    m_timeout.stop();
    reply->deleteLater();

    if (m_loading) {
        m_loading = false;
        emit loadingChanged(false);
    }

    const QVariant statusAttribute = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
    const int status = statusAttribute.toInt();
    if (status == 403) {
        emit loadFailed(QStringLiteral("洛谷返回 403：当前网络被限制访问题面。未绕过访问限制。"));
        return;
    }
    if (status == 429) {
        emit loadFailed(QStringLiteral("洛谷返回 429：请求过于频繁，请稍后再试。"));
        return;
    }
    if (reply->error() != QNetworkReply::NoError) {
        emit loadFailed(QStringLiteral("网络请求失败：%1").arg(reply->errorString()));
        return;
    }
    if (status != 200) {
        emit loadFailed(QStringLiteral("洛谷返回 HTTP %1，无法获取公开题面。").arg(status));
        return;
    }

    const QString finalHost = reply->url().host().toLower();
    if (finalHost != QStringLiteral("www.luogu.com.cn")
        && finalHost != QStringLiteral("luogu.com.cn")) {
        emit loadFailed(QStringLiteral("洛谷题面请求被重定向到非官方主机，已拒绝解析。"));
        return;
    }

    const QByteArray page = reply->readAll();
    ProblemData problem;
    QString error;
    if (!parseProblemPage(page, m_requestedProblemId, &problem, &error)) {
        emit loadFailed(error);
        return;
    }
    emit problemLoaded(problem);
}

bool LuoguProblemProvider::parseProblemPage(const QByteArray &page, const QString &expectedProblemId,
                                            ProblemData *problem, QString *errorMessage)
{
    if (!problem) {
        if (errorMessage)
            *errorMessage = QStringLiteral("内部错误：题目数据为空。");
        return false;
    }

    const QString html = QString::fromUtf8(page);
    static const QRegularExpression scriptPattern(
        QStringLiteral("<script[^>]*id\\s*=\\s*[\"']lentille-context[\"'][^>]*>(.*?)</script>"),
        QRegularExpression::DotMatchesEverythingOption | QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch scriptMatch = scriptPattern.match(html);
    if (!scriptMatch.hasMatch()) {
        if (html.contains(QStringLiteral("challenge-platform"), Qt::CaseInsensitive)
            || html.contains(QStringLiteral("cf-chl"), Qt::CaseInsensitive)) {
            if (errorMessage)
                *errorMessage = QStringLiteral("洛谷返回了安全验证页面；未绕过验证，请在官方网页查看题目。");
        } else if (errorMessage) {
            *errorMessage = QStringLiteral("无法解析洛谷题面：页面结构可能已变化。");
        }
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(scriptMatch.captured(1).toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("洛谷题面 JSON 解析失败：%1").arg(parseError.errorString());
        return false;
    }

    const QJsonObject root = document.object();
    if (root.value(QStringLiteral("status")).toInt(200) != 200) {
        if (errorMessage)
            *errorMessage = QStringLiteral("洛谷题面接口返回状态 %1。")
                                .arg(root.value(QStringLiteral("status")).toInt());
        return false;
    }
    const QJsonObject data = root.value(QStringLiteral("data")).toObject();
    const QJsonObject sourceProblem = data.value(QStringLiteral("problem")).toObject();
    if (sourceProblem.isEmpty()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("题面数据为空，题号可能不存在或题目未公开。");
        return false;
    }

    ProblemData result;
    result.platformId = QStringLiteral("luogu");
    result.problemId = stringValue(sourceProblem, "pid");
    result.title = stringValue(sourceProblem, "name");
    // Luogu's structured problem payload currently exposes the eight-level
    // numeric difficulty directly: 0..8.  Keep unknown/missing distinct from
    // the real 0 ("暂无评定") value.
    const QJsonValue difficultyValue = sourceProblem.value(QStringLiteral("difficulty"));
    if (difficultyValue.isDouble()) {
        const int value = difficultyValue.toInt(-1);
        if (value >= 0 && value <= 8)
            result.difficulty = value;
    }
    result.sourceUrl = QStringLiteral("https://www.luogu.com.cn/problem/%1")
                           .arg(result.problemId.isEmpty() ? expectedProblemId : result.problemId);
    if (result.problemId.isEmpty())
        result.problemId = expectedProblemId;
    if (!expectedProblemId.isEmpty()
        && result.problemId.compare(expectedProblemId, Qt::CaseInsensitive) != 0) {
        if (errorMessage)
            *errorMessage = QStringLiteral("洛谷返回了错误的题目：期望 %1，实际 %2。")
                                .arg(expectedProblemId, result.problemId);
        return false;
    }

    // The current page exposes both `content` and a legacy `contenu` object.
    QJsonObject content = sourceProblem.value(QStringLiteral("content")).toObject();
    if (content.isEmpty())
        content = sourceProblem.value(QStringLiteral("contenu")).toObject();
    result.background = stringValue(content, "background");
    result.description = stringValue(content, "description");
    result.inputDescription = stringValue(content, "formatI");
    result.outputDescription = stringValue(content, "formatO");
    result.hint = stringValue(content, "hint");
    result.statementMarkdown = buildMarkdown(result.background, result.description,
                                             result.inputDescription,
                                             result.outputDescription, result.hint);
    result.rawStatement = result.statementMarkdown;

    QString sampleWarning;
    result.samples = SampleExtractor::fromJson(sourceProblem.value(QStringLiteral("samples")).toArray(),
                                               &sampleWarning);
    Q_UNUSED(sampleWarning);

    const QJsonObject limits = sourceProblem.value(QStringLiteral("limits")).toObject();
    result.timeLimitMs = firstInt(limits.value(QStringLiteral("time")).toArray());
    const int memoryKb = firstInt(limits.value(QStringLiteral("memory")).toArray());
    result.memoryLimitMB = memoryKb > 0 ? std::max(1, memoryKb / 1024) : 0;
    result.valid = !result.problemId.isEmpty() && !result.title.isEmpty();
    if (!result.valid) {
        if (errorMessage)
            *errorMessage = QStringLiteral("洛谷题面缺少题号或标题，无法显示。");
        return false;
    }
    *problem = result;
    return true;
}
