#include "LuoguCaptchaController.h"

#include <QBuffer>
#include <QByteArray>
#include <QImageReader>

CaptchaImageProvider::CaptchaImageProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage CaptchaImageProvider::requestImage(const QString &, QSize *size,
                                          const QSize &requestedSize)
{
    QMutexLocker lock(&m_mutex);
    QImage result = m_image;
    if (size)
        *size = result.size();
    if (!result.isNull() && requestedSize.isValid() && !requestedSize.isEmpty())
        return result.scaled(requestedSize, Qt::KeepAspectRatio,
                             Qt::SmoothTransformation);
    return result;
}

void CaptchaImageProvider::setImage(const QImage &image)
{
    QMutexLocker lock(&m_mutex);
    m_image = image;
}

void CaptchaImageProvider::clear()
{
    QMutexLocker lock(&m_mutex);
    m_image = QImage();
}

LuoguCaptchaController::LuoguCaptchaController(CaptchaImageProvider *provider,
                                               QObject *parent)
    : QObject(parent)
    , m_provider(provider)
{
}

bool LuoguCaptchaController::setImageData(const QString &dataUrl)
{
    const int comma = dataUrl.indexOf(QLatin1Char(','));
    if (!dataUrl.startsWith(QStringLiteral("data:image/")) || comma < 0)
        return false;
    const QByteArray encoded = dataUrl.mid(comma + 1).toLatin1();
    QByteArray bytes = QByteArray::fromBase64(encoded);
    if (bytes.isEmpty())
        return false;

    QImage image;
    if (!image.loadFromData(bytes))
        return false;
    if (image.isNull())
        return false;

    m_provider->setImage(image);
    m_revision++;
    m_imageSource = QStringLiteral("image://captcha/%1").arg(m_revision);
    m_errorMessage.clear();
    m_state = QStringLiteral("Ready");
    emit imageSourceChanged();
    emit errorMessageChanged();
    emit stateChanged();
    return true;
}

void LuoguCaptchaController::clear()
{
    if (m_provider)
        m_provider->clear();
    m_imageSource.clear();
    m_errorMessage.clear();
    m_state = QStringLiteral("Idle");
    emit imageSourceChanged();
    emit errorMessageChanged();
    emit stateChanged();
}

void LuoguCaptchaController::markLoading()
{
    m_errorMessage.clear();
    setState(QStringLiteral("Loading"));
    emit errorMessageChanged();
}

void LuoguCaptchaController::markVerifying()
{
    m_errorMessage.clear();
    setState(QStringLiteral("Verifying"));
    emit errorMessageChanged();
}

void LuoguCaptchaController::markError(const QString &message)
{
    m_errorMessage = message;
    setState(QStringLiteral("Rejected"));
    emit errorMessageChanged();
}

void LuoguCaptchaController::markReady()
{
    setState(QStringLiteral("Ready"));
}

void LuoguCaptchaController::setState(const QString &state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged();
}
