#include "luogu/LuoguCaptchaController.h"

#include <QBuffer>
#include <QImage>
#include <QImageReader>
#include <QTest>

class TestCaptcha : public QObject
{
    Q_OBJECT

private slots:
    void decodesPngDataUrl();
    void rejectsInvalidData();
    void clearDropsImage();
};

static QByteArray pngBase64()
{
    QImage image(160, 48, QImage::Format_RGB32);
    image.fill(Qt::white);
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return bytes.toBase64();
}

void TestCaptcha::decodesPngDataUrl()
{
    CaptchaImageProvider provider;
    LuoguCaptchaController controller(&provider);
    const QString url = QStringLiteral("data:image/png;base64,")
        + QString::fromLatin1(pngBase64());
    QVERIFY(controller.setImageData(url));
    QVERIFY(controller.hasImage());
    QCOMPARE(controller.state(), QStringLiteral("Ready"));
    QVERIFY(controller.imageSource().startsWith(QStringLiteral("image://captcha/")));
    QSize size;
    const QImage image = provider.requestImage(QString(), &size, QSize());
    QVERIFY(!image.isNull());
    QCOMPARE(size, QSize(160, 48));
}

void TestCaptcha::rejectsInvalidData()
{
    CaptchaImageProvider provider;
    LuoguCaptchaController controller(&provider);
    QVERIFY(!controller.setImageData(QStringLiteral("not-a-data-url")));
    QVERIFY(!controller.hasImage());
    QVERIFY(!controller.setImageData(QStringLiteral("data:image/png;base64,AAAA")));
    QVERIFY(!controller.hasImage());
}

void TestCaptcha::clearDropsImage()
{
    CaptchaImageProvider provider;
    LuoguCaptchaController controller(&provider);
    QVERIFY(controller.setImageData(QStringLiteral("data:image/png;base64,")
                                    + QString::fromLatin1(pngBase64())));
    controller.clear();
    QVERIFY(!controller.hasImage());
    QVERIFY(controller.imageSource().isEmpty());
    QVERIFY(provider.requestImage(QString(), nullptr, QSize()).isNull());
}

QTEST_GUILESS_MAIN(TestCaptcha)
#include "tst_captcha.moc"
