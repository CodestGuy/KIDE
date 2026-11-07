#pragma once

#include <QImage>
#include <QMutex>
#include <QObject>
#include <QQuickImageProvider>
#include <QString>

// Holds the one-time CAPTCHA image.  The image is deliberately kept only in
// memory for the lifetime of the pending verification task.
class CaptchaImageProvider final : public QQuickImageProvider
{
public:
    CaptchaImageProvider();

    QImage requestImage(const QString &id, QSize *size,
                        const QSize &requestedSize) override;
    void setImage(const QImage &image);
    void clear();

private:
    mutable QMutex m_mutex;
    QImage m_image;
};

class LuoguCaptchaController final : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString imageSource READ imageSource NOTIFY imageSourceChanged)
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorMessageChanged)
    Q_PROPERTY(bool hasImage READ hasImage NOTIFY imageSourceChanged)

public:
    explicit LuoguCaptchaController(CaptchaImageProvider *provider,
                                    QObject *parent = nullptr);

    QString imageSource() const { return m_imageSource; }
    QString state() const { return m_state; }
    QString errorMessage() const { return m_errorMessage; }
    bool hasImage() const { return !m_imageSource.isEmpty(); }

    Q_INVOKABLE bool setImageData(const QString &dataUrl);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void markLoading();
    Q_INVOKABLE void markVerifying();
    Q_INVOKABLE void markError(const QString &message);
    Q_INVOKABLE void markReady();

signals:
    void imageSourceChanged();
    void stateChanged();
    void errorMessageChanged();

private:
    void setState(const QString &state);

    CaptchaImageProvider *m_provider = nullptr;
    QString m_imageSource;
    QString m_state = QStringLiteral("Idle");
    QString m_errorMessage;
    quint64 m_revision = 0;
};
