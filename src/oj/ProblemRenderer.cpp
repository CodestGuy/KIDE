#include "oj/ProblemRenderer.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

namespace ProblemRenderer {

QString assetsDirectory()
{
    return QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("assets/web"));
}

QString render(const ProblemData &problem, const QString &templatePath, QString *error)
{
    QFile file(templatePath);
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("题面模板不存在：%1").arg(templatePath);
        return {};
    }
    QString html = QString::fromUtf8(file.readAll());
    const QString marker = QStringLiteral("__PROBLEM_DATA__");
    if (!html.contains(marker)) {
        if (error)
            *error = QStringLiteral("题面模板缺少数据占位符。");
        return {};
    }

    QJsonObject data;
    data.insert(QStringLiteral("markdown"), problem.statementMarkdown);
    data.insert(QStringLiteral("title"), problem.title);
    data.insert(QStringLiteral("problemId"), problem.problemId);
    data.insert(QStringLiteral("sourceUrl"), problem.sourceUrl);
    QString json = QString::fromUtf8(QJsonDocument(data).toJson(QJsonDocument::Compact));
    // A JSON string can contain "</script>" from the statement.  Escaping '<'
    // keeps the JSON payload inert inside the HTML script element.
    json.replace(QLatin1Char('<'), QStringLiteral("\\u003c"));
    html.replace(marker, json);
    return html;
}

} // namespace ProblemRenderer
