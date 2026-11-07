#include "luogu/LuoguProvider.h"

#include <QRegularExpression>
#include <QUrl>

LuoguProvider::LuoguProvider(QObject *parent)
    : OJProvider(parent)
{
}

bool LuoguProvider::canonicalId(const QString &candidate, QString *normalized, QString *errorMessage)
{
    static const QRegularExpression pattern(QStringLiteral("^[PBpb][0-9]+$"));
    if (!pattern.match(candidate).hasMatch()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("题号格式错误，请输入 P1001、P17810 或 B2007 这类题号。");
        return false;
    }
    if (normalized)
        *normalized = candidate.toUpper();
    return true;
}

QString LuoguProvider::normalizeProblemId(const QString &input, QString *errorMessage) const
{
    const QString trimmed = input.trimmed();
    if (trimmed.isEmpty()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("请输入洛谷题号，例如 P1001。");
        return {};
    }

    // Full official problem URLs are accepted, but only over HTTPS and only on
    // the exact luogu.com.cn host.  Subdomains other than www are rejected so a
    // crafted URL cannot turn the fetcher into a generic network client.
    if (trimmed.contains(QStringLiteral("://"))) {
        const QUrl url(trimmed, QUrl::StrictMode);
        const QString host = url.host().toLower();
        const bool officialHost = host == QStringLiteral("www.luogu.com.cn")
            || host == QStringLiteral("luogu.com.cn");
        if (!url.isValid() || url.scheme() != QStringLiteral("https") || !officialHost
            || url.port() != -1 || !url.userInfo().isEmpty()) {
            if (errorMessage)
                *errorMessage = QStringLiteral("只支持 https://www.luogu.com.cn/problem/P1001 形式的官方题面链接。");
            return {};
        }

        static const QRegularExpression pathPattern(
            QStringLiteral("^/problem/([PBpb][0-9]+)/?$"));
        const auto match = pathPattern.match(url.path());
        if (!match.hasMatch()) {
            if (errorMessage)
                *errorMessage = QStringLiteral("链接必须指向洛谷 /problem/<题号> 页面。");
            return {};
        }
        QString normalized;
        if (!canonicalId(match.captured(1), &normalized, errorMessage))
            return {};
        return normalized;
    }

    QString normalized;
    if (!canonicalId(trimmed, &normalized, errorMessage))
        return {};
    return normalized;
}

bool LuoguProvider::supportsProblemId(const QString &problemId) const
{
    return !normalizeProblemId(problemId, nullptr).isEmpty();
}

QString LuoguProvider::problemUrl(const QString &problemId) const
{
    return QStringLiteral("https://www.luogu.com.cn/problem/%1").arg(problemId);
}
