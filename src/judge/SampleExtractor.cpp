#include "judge/SampleExtractor.h"

#include <QRegularExpression>
#include <QTextDocumentFragment>

#include <algorithm>

namespace SampleExtractor {

QString normalizeNewlines(const QString &text)
{
    QString normalized = text;
    normalized.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    normalized.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    return normalized;
}

QList<SampleData> fromJson(const QJsonArray &samples, QString *warning)
{
    QList<SampleData> result;
    for (const QJsonValue &entry : samples) {
        if (!entry.isArray()) {
            if (warning)
                *warning = QStringLiteral("样例数据中存在非数组条目，已跳过。");
            continue;
        }
        const QJsonArray pair = entry.toArray();
        if (pair.size() < 2 || !pair.at(0).isString() || !pair.at(1).isString()) {
            if (warning)
                *warning = QStringLiteral("样例数据中存在不完整的输入/输出，已跳过。");
            continue;
        }
        SampleData sample;
        sample.input = normalizeNewlines(pair.at(0).toString());
        sample.expectedOutput = normalizeNewlines(pair.at(1).toString());
        result.append(sample);
    }
    return result;
}

QList<SampleData> fromHtml(const QString &html, QString *warning)
{
    // Deliberately narrow: an explicit sample heading followed by <pre>.  This
    // is only a fallback when no structured sample array is available.
    static const QRegularExpression inputPattern(
        QStringLiteral("<h[1-6][^>]*>[^<]*(?:样例输入|输入样例|Sample Input)[^<]*</h[1-6]>\\s*<pre[^>]*>(.*?)</pre>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);
    static const QRegularExpression outputPattern(
        QStringLiteral("<h[1-6][^>]*>[^<]*(?:样例输出|输出样例|Sample Output)[^<]*</h[1-6]>\\s*<pre[^>]*>(.*?)</pre>"),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::DotMatchesEverythingOption);

    QStringList inputs;
    QStringList outputs;
    auto collect = [](const QRegularExpression &pattern, const QString &source, QStringList *target) {
        auto iterator = pattern.globalMatch(source);
        while (iterator.hasNext()) {
            const QRegularExpressionMatch match = iterator.next();
            const QString plain = QTextDocumentFragment::fromHtml(match.captured(1)).toPlainText();
            target->append(plain);
        }
    };
    collect(inputPattern, html, &inputs);
    collect(outputPattern, html, &outputs);

    QList<SampleData> result;
    const int count = std::min(inputs.size(), outputs.size());
    for (int index = 0; index < count; ++index)
        result.append({normalizeNewlines(inputs.at(index)), normalizeNewlines(outputs.at(index))});
    if (warning && (inputs.size() != outputs.size() || inputs.isEmpty()))
        *warning = QStringLiteral("HTML 中未找到成对的样例题块。");
    return result;
}

} // namespace SampleExtractor
