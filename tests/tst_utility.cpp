#include "utility/Utf8StreamDecoder.h"

#include <QtTest>

class UtilityTest : public QObject
{
    Q_OBJECT

private slots:
    void utf8SplitAcrossEveryByte();
    void utf8MultipleReads();
};

void UtilityTest::utf8SplitAcrossEveryByte()
{
    const QString expected = QStringLiteral("你好，信息学竞赛！ Hello 123");
    const QByteArray bytes = expected.toUtf8();

    Utf8StreamDecoder decoder;
    QString decoded;
    for (int i = 0; i < bytes.size(); ++i)
        decoded += decoder.decode(bytes.mid(i, 1));

    QCOMPARE(decoded, expected);
    QVERIFY(!decoder.usingSystemEncoding());
}

void UtilityTest::utf8MultipleReads()
{
    const QString expected = QStringLiteral("第一行\n第二行：中文输出\n");
    const QByteArray bytes = expected.toUtf8();

    Utf8StreamDecoder decoder;
    QString decoded;
    for (int offset = 0; offset < bytes.size(); offset += 5)
        decoded += decoder.decode(bytes.mid(offset, 5));

    QCOMPARE(decoded, expected);
}

QTEST_GUILESS_MAIN(UtilityTest)
#include "tst_utility.moc"
