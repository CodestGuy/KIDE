#include "judge/SampleExtractor.h"
#include "luogu/LuoguProblemProvider.h"
#include "luogu/LuoguProvider.h"

#include <QJsonArray>
#include <QtTest>

class LuoguTest : public QObject
{
    Q_OBJECT

private slots:
    void normalizesProblemIds();
    void rejectsInvalidIdsAndUrls();
    void parsesStructuredProblemPage();
    void descriptionOnlyStatementDoesNotInventBackground();
    void rejectsPageWithoutStructuredData();
    void extractsStructuredSamples();
    void extractsOnlyLabelledHtmlSamples();
};

void LuoguTest::normalizesProblemIds()
{
    LuoguProvider provider;
    QString error;
    QCOMPARE(provider.normalizeProblemId(QStringLiteral("P1001"), &error), QStringLiteral("P1001"));
    QCOMPARE(provider.normalizeProblemId(QStringLiteral("p1001"), &error), QStringLiteral("P1001"));
    QCOMPARE(provider.normalizeProblemId(QStringLiteral("P17810"), &error), QStringLiteral("P17810"));
    QCOMPARE(provider.normalizeProblemId(QStringLiteral("B2007"), &error), QStringLiteral("B2007"));
    QCOMPARE(provider.normalizeProblemId(QStringLiteral("b2007"), &error), QStringLiteral("B2007"));
    QCOMPARE(provider.normalizeProblemId(
                 QStringLiteral("https://www.luogu.com.cn/problem/P1001"), &error),
             QStringLiteral("P1001"));
    QCOMPARE(provider.normalizeProblemId(
                 QStringLiteral("https://luogu.com.cn/problem/b2007"), &error),
             QStringLiteral("B2007"));
    QVERIFY(error.isEmpty());
}

void LuoguTest::rejectsInvalidIdsAndUrls()
{
    LuoguProvider provider;
    const QStringList invalid = {
        QStringLiteral("ABC"),
        QStringLiteral("12345"),
        QStringLiteral("P"),
        QStringLiteral("B"),
        QStringLiteral("Pabc"),
        QStringLiteral("http://www.luogu.com.cn/problem/P1001"),
        QStringLiteral("https://www.luogu.com.cn.evil.test/problem/P1001"),
        QStringLiteral("https://example.com/problem/P1001"),
        QStringLiteral("https://www.luogu.com.cn/problem/P1001/extra"),
        QStringLiteral("https://user@www.luogu.com.cn/problem/P1001"),
        QStringLiteral("https://www.luogu.com.cn:8443/problem/P1001"),
    };
    for (const QString &value : invalid) {
        QString error;
        QVERIFY2(provider.normalizeProblemId(value, &error).isEmpty(), qPrintable(value));
        QVERIFY(!error.isEmpty());
    }
}

void LuoguTest::parsesStructuredProblemPage()
{
    const QByteArray page = R"HTML(
<!DOCTYPE html><html><head><title>P1001 A+B Problem - 洛谷</title></head><body>
<script id="lentille-context" type="application/json">{
  "instance":"main","status":200,
  "data":{"problem":{
    "pid":"P1001","name":"A+B Problem",
    "content":{
      "background":"这是一道 A+B 的背景说明。",
      "description":"给定两个整数 $a,b$，输出它们的和。",
      "formatI":"输入两个以空格分隔的整数 $a,b$。",
      "formatO":"输出一个整数，表示 $a+b$。",
      "hint":"**数据范围**\n\n$|a|,|b| \\le 10^9$。"
    },
    "samples":[["20 30\n","50\n"]],
    "limits":{"time":[1000],"memory":[524288]}
  }},
  "time":1
}</script>
</body></html>)HTML";

    ProblemData problem;
    QString error;
    QVERIFY2(LuoguProblemProvider::parseProblemPage(page, QStringLiteral("P1001"), &problem, &error),
             qPrintable(error));
    QVERIFY(problem.valid);
    QCOMPARE(problem.problemId, QStringLiteral("P1001"));
    QCOMPARE(problem.title, QStringLiteral("A+B Problem"));
    QCOMPARE(problem.timeLimitMs, 1000);
    QCOMPARE(problem.memoryLimitMB, 512);
    QCOMPARE(problem.samples.size(), 1);
    QCOMPARE(problem.samples.at(0).input, QStringLiteral("20 30\n"));
    QCOMPARE(problem.samples.at(0).expectedOutput, QStringLiteral("50\n"));
    QVERIFY(problem.statementMarkdown.contains(QStringLiteral("这是一道 A+B 的背景说明")));
    QVERIFY(problem.statementMarkdown.contains(QStringLiteral("给定两个整数")));
    QVERIFY(problem.statementMarkdown.contains(QStringLiteral("## 题目描述")));
    QVERIFY(problem.statementMarkdown.contains(QStringLiteral("## 输入格式")));
    QVERIFY(problem.sourceUrl.endsWith(QStringLiteral("/P1001")));
}

void LuoguTest::descriptionOnlyStatementDoesNotInventBackground()
{
    const QByteArray page = R"HTML(
<script id="lentille-context" type="application/json">{
 "status":200,
 "data":{"problem":{"pid":"B2007","name":"A + B 问题",
  "content":{"background":"","description":"在大部分在线题库中，A+B 是第一题。",
             "formatI":"一行两个整数。","formatO":"一个整数。","hint":""},
  "samples":[["1 2\n","3\n"]],"limits":{"time":[1000],"memory":[131072]}}}
}</script>)HTML";
    ProblemData problem;
    QString error;
    QVERIFY2(LuoguProblemProvider::parseProblemPage(page, QStringLiteral("B2007"), &problem, &error),
             qPrintable(error));
    QVERIFY(problem.statementMarkdown.contains(QStringLiteral("## 题目描述")));
    QVERIFY(problem.statementMarkdown.contains(QStringLiteral("A+B 是第一题")));
    QVERIFY(!problem.statementMarkdown.contains(QStringLiteral("## 题目背景")));
}

void LuoguTest::rejectsPageWithoutStructuredData()
{
    ProblemData problem;
    QString error;
    QVERIFY(!LuoguProblemProvider::parseProblemPage("<html><body>not a problem</body></html>",
                                                     QStringLiteral("P1001"), &problem, &error));
    QVERIFY(!error.isEmpty());

    const QByteArray challenge =
        "<html><body><div id=\"challenge-platform\"></div></body></html>";
    QVERIFY(!LuoguProblemProvider::parseProblemPage(challenge, QStringLiteral("P1001"),
                                                     &problem, &error));
    QVERIFY(error.contains(QStringLiteral("安全验证")));
}

void LuoguTest::extractsStructuredSamples()
{
    QJsonArray samples;
    samples.append(QJsonArray{QStringLiteral("1 2\n"), QStringLiteral("3\n")});
    samples.append(QJsonArray{QStringLiteral("\n"), QStringLiteral("0\n")});
    samples.append(QJsonArray{QStringLiteral("broken")});
    QString warning;
    const QList<SampleData> result = SampleExtractor::fromJson(samples, &warning);
    QCOMPARE(result.size(), 2);
    QCOMPARE(result.at(0).input, QStringLiteral("1 2\n"));
    QCOMPARE(result.at(1).expectedOutput, QStringLiteral("0\n"));
    QVERIFY(!warning.isEmpty());
}

void LuoguTest::extractsOnlyLabelledHtmlSamples()
{
    const QString html = QStringLiteral(
        "<h2>题目描述</h2><pre>#include &lt;iostream&gt;</pre>"
        "<h2>样例输入</h2><pre>1 2\n</pre>"
        "<h2>样例输出</h2><pre>3\n</pre>");
    QString warning;
    const QList<SampleData> result = SampleExtractor::fromHtml(html, &warning);
    QCOMPARE(result.size(), 1);
    // QTextDocumentFragment normalizes the trailing whitespace of an HTML
    // <pre>; structured Luogu samples keep their exact strings via fromJson().
    QCOMPARE(result.at(0).input, QStringLiteral("1 2 "));
    QCOMPARE(result.at(0).expectedOutput, QStringLiteral("3 "));

    QVERIFY(SampleExtractor::fromHtml(QStringLiteral("<pre>1</pre><pre>2</pre>"), &warning).isEmpty());
}

QTEST_GUILESS_MAIN(LuoguTest)
#include "tst_luogu.moc"
