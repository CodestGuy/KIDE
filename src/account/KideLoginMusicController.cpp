#include "account/KideLoginMusicController.h"

#include <QAbstractAnimation>
#include <QAudioDevice>
#include <QAudioOutput>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QEasingCurve>
#include <QFileInfo>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QPropertyAnimation>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>
#include <QUrl>

namespace {
constexpr qreal kDefaultVolume = 0.20;
constexpr int kFadeInMs = 400;
constexpr int kFadeOutMs = 450;
constexpr int kMuteFadeMs = 180;
constexpr auto kEnabledKey = "LoginMusic/Enabled";
constexpr auto kVolumeKey = "LoginMusic/Volume";

QString preferencesPath()
{
    const QString directory =
        QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    if (!directory.isEmpty())
        QDir().mkpath(directory);
    return QDir(directory).filePath(QStringLiteral("settings.ini"));
}
}

KideLoginMusicController::KideLoginMusicController(QObject *parent)
    : QObject(parent)
{
    loadPreferences();
    createPlayer();
    m_volumeSaveTimer = new QTimer(this);
    m_volumeSaveTimer->setSingleShot(true);
    m_volumeSaveTimer->setInterval(300);
    connect(m_volumeSaveTimer, &QTimer::timeout,
            this, &KideLoginMusicController::saveVolume);
    resolveSource();
}

KideLoginMusicController::~KideLoginMusicController()
{
    if (m_volumeSaveTimer && m_volumeSaveTimer->isActive())
        saveVolume();
    if (m_fade)
        m_fade->stop();
    if (m_player)
        m_player->stop();
}

QString KideLoginMusicController::stateString() const
{
    switch (m_state) {
    case State::Stopped: return QStringLiteral("stopped");
    case State::Starting: return QStringLiteral("starting");
    case State::FadingIn: return QStringLiteral("fadingIn");
    case State::Playing: return QStringLiteral("playing");
    case State::FadingOut: return QStringLiteral("fadingOut");
    case State::Paused: return QStringLiteral("paused");
    case State::Error: return QStringLiteral("error");
    }
    return QStringLiteral("stopped");
}

bool KideLoginMusicController::playing() const
{
    return m_player && m_player->playbackState() == QMediaPlayer::PlayingState
        && m_state != State::Stopped && m_state != State::Error;
}

qint64 KideLoginMusicController::positionMs() const
{
    return m_player ? m_player->position() : 0;
}

qint64 KideLoginMusicController::durationMs() const
{
    return m_player ? m_player->duration() : 0;
}

void KideLoginMusicController::createPlayer()
{
    m_player = new QMediaPlayer(this);
    m_audio = new QAudioOutput(this);
    m_player->setAudioOutput(m_audio);
    m_player->setLoops(QMediaPlayer::Infinite);
    m_audio->setVolume(0.0f);

    m_fade = new QPropertyAnimation(m_audio, "volume", this);
    connect(m_fade, &QPropertyAnimation::finished,
            this, &KideLoginMusicController::onFadeFinished);

    connect(m_player, &QMediaPlayer::playbackStateChanged,
            this, [this](QMediaPlayer::PlaybackState state) {
        emit stateChanged();
        if (state == QMediaPlayer::PlayingState && m_state == State::Starting)
            beginFadeIn();
    });
    connect(m_player, &QMediaPlayer::positionChanged, this,
            [this](qint64 position) {
        if (m_state == State::Playing && m_lastPosition > 5000 && position < 1000)
            qInfo() << "KIDE login music looped at" << position << "ms";
        m_lastPosition = position;
        emit positionChanged();
    });
    connect(m_player, &QMediaPlayer::durationChanged, this,
            [this](qint64 duration) {
        if (duration > 0)
            qInfo() << "KIDE login music duration:" << duration << "ms";
        emit durationChanged();
    });
    connect(m_player, &QMediaPlayer::errorOccurred, this,
            [this](QMediaPlayer::Error error, const QString &message) {
        if (error == QMediaPlayer::NoError)
            return;
        reportError(message.isEmpty()
                        ? QStringLiteral("媒体播放失败。")
                        : QStringLiteral("媒体播放失败：%1").arg(message));
    });
}

void KideLoginMusicController::resolveSource()
{
    const QString path = QDir(QCoreApplication::applicationDirPath())
                             .filePath(QStringLiteral("assets/audio/login_bgm.m4a"));
    if (!QFileInfo::exists(path)) {
        reportError(QStringLiteral("登录背景音乐文件不存在：%1").arg(path));
        return;
    }
    if (m_sourcePath == path && m_player->source().isValid())
        return;
    m_sourcePath = path;
    m_player->setSource(QUrl::fromLocalFile(path));
    qInfo() << "KIDE login music source:" << path;
}

void KideLoginMusicController::startForLogin()
{
    if (m_state == State::FadingIn || m_state == State::Playing
        || m_state == State::Starting) {
        return;
    }
    if (!m_available || !m_player->source().isValid()) {
        setAvailable(true);
        resolveSource();
        if (!m_available)
            return;
    }
    if (QMediaDevices::defaultAudioOutput().isNull()) {
        reportError(QStringLiteral("未找到可用的默认音频输出设备。"));
        return;
    }

    stopFade();
    m_player->stop();
    m_player->setPosition(0);
    m_lastPosition = 0;
    m_audio->setVolume(0.0f);
    setState(State::Starting);
    m_player->play();
    if (m_player->playbackState() == QMediaPlayer::PlayingState)
        beginFadeIn();
}

void KideLoginMusicController::beginFadeIn()
{
    if (m_state != State::Starting)
        return;
    if (m_muted) {
        m_audio->setVolume(0.0f);
        setState(State::Playing);
        return;
    }
    setState(State::FadingIn);
    startFade(m_userVolume, kFadeInMs, static_cast<int>(QEasingCurve::InOutSine),
              FadeReason::FadeIn);
}

void KideLoginMusicController::fadeOutAndStop()
{
    if (m_state == State::Stopped || m_state == State::Error
        || m_state == State::FadingOut) {
        return;
    }
    stopFade();
    setState(State::FadingOut);
    // Starting from the live QAudioOutput value is essential: a success during
    // the fade-in must not jump to the user's target volume first.
    startFade(0.0, kFadeOutMs, static_cast<int>(QEasingCurve::OutCubic),
              FadeReason::FadeOut);
}

void KideLoginMusicController::toggleMuted()
{
    setMuted(!m_muted);
}

void KideLoginMusicController::setWindowMinimized(bool minimized)
{
    if (minimized) {
        if (m_state == State::Starting || m_state == State::FadingIn
            || m_state == State::Playing) {
            stopFade();
            m_player->pause();
            setState(State::Paused);
        }
        return;
    }
    if (m_state != State::Paused || !m_available)
        return;
    m_audio->setVolume(0.0f);
    setState(State::Starting);
    m_player->play();
    if (m_player->playbackState() == QMediaPlayer::PlayingState)
        beginFadeIn();
}

void KideLoginMusicController::stopImmediately()
{
    stopFade();
    if (m_player)
        m_player->stop();
    if (m_player)
        m_player->setPosition(0);
    m_lastPosition = 0;
    if (m_audio)
        m_audio->setVolume(0.0f);
    setState(State::Stopped);
}

void KideLoginMusicController::setMuted(bool muted)
{
    if (m_muted == muted)
        return;
    m_muted = muted;
    saveEnabled();
    qInfo() << "KIDE login music muted:" << m_muted;
    emit mutedChanged();

    if (m_state == State::FadingOut || m_state == State::Stopped
        || m_state == State::Error) {
        return;
    }
    if (m_state == State::Starting || m_state == State::Paused) {
        if (m_muted)
            m_audio->setVolume(0.0f);
        return;
    }
    stopFade();
    if (m_muted) {
        startFade(0.0, kMuteFadeMs, static_cast<int>(QEasingCurve::InOutSine),
                  FadeReason::Mute);
    } else {
        startFade(m_userVolume, kMuteFadeMs,
                  static_cast<int>(QEasingCurve::InOutSine), FadeReason::Unmute);
    }
}

void KideLoginMusicController::setVolume(qreal volume)
{
    const qreal bounded = qBound<qreal>(0.0, volume, 1.0);
    if (qFuzzyCompare(m_userVolume, bounded))
        return;
    m_userVolume = bounded;
    // Slider drags emit many values; persist the final one shortly after the
    // user stops moving instead of syncing the INI file on every pixel.
    m_volumeSaveTimer->start();
    emit volumeChanged();

    if (m_muted)
        return;
    if (m_state == State::Playing
        && m_fade->state() != QAbstractAnimation::Running) {
        m_audio->setVolume(static_cast<float>(m_userVolume));
    } else if (m_state == State::FadingIn) {
        stopFade();
        setState(State::Playing);
        startFade(m_userVolume, 160, static_cast<int>(QEasingCurve::InOutSine),
                  FadeReason::Unmute);
    }
}

void KideLoginMusicController::startFade(qreal endVolume, int durationMs,
                                         int easingType, FadeReason reason)
{
    m_fade->stop();
    m_fadeReason = reason;
    m_fade->setStartValue(m_audio->volume());
    m_fade->setEndValue(static_cast<float>(endVolume));
    m_fade->setDuration(durationMs);
    m_fade->setEasingCurve(static_cast<QEasingCurve::Type>(easingType));
    m_fade->start();
}

void KideLoginMusicController::stopFade()
{
    if (m_fade)
        m_fade->stop();
    m_fadeReason = FadeReason::None;
}

void KideLoginMusicController::onFadeFinished()
{
    const FadeReason reason = m_fadeReason;
    m_fadeReason = FadeReason::None;
    if (reason == FadeReason::FadeOut) {
        qInfo() << "KIDE login music fade-out complete; output volume"
                << m_audio->volume();
        m_player->stop();
        m_lastPosition = 0;
        m_player->setPosition(0);
        m_audio->setVolume(0.0f);
        setState(State::Stopped);
    } else if (reason == FadeReason::FadeIn
               || reason == FadeReason::Mute
               || reason == FadeReason::Unmute) {
        if (reason == FadeReason::FadeIn)
            qInfo() << "KIDE login music fade-in complete; output volume"
                    << m_audio->volume();
        if (m_player->playbackState() == QMediaPlayer::PlayingState)
            setState(State::Playing);
        else if (m_player->playbackState() == QMediaPlayer::PausedState)
            setState(State::Paused);
    }
}

void KideLoginMusicController::setState(State state)
{
    if (m_state == state)
        return;
    m_state = state;
    emit stateChanged();
    qInfo() << "KIDE login music state:" << stateString();
}

void KideLoginMusicController::setAvailable(bool available)
{
    if (m_available == available)
        return;
    m_available = available;
    emit stateChanged();
}

void KideLoginMusicController::loadPreferences()
{
    QSettings settings(preferencesPath(), QSettings::IniFormat);
    m_muted = !settings.value(QString::fromLatin1(kEnabledKey), true).toBool();
    m_userVolume = qBound<qreal>(
        0.0, settings.value(QString::fromLatin1(kVolumeKey), kDefaultVolume).toDouble(),
        1.0);
    qInfo() << "KIDE login music preferences: muted" << m_muted
            << "volume" << m_userVolume;
}

void KideLoginMusicController::saveEnabled()
{
    QSettings settings(preferencesPath(), QSettings::IniFormat);
    settings.setValue(QString::fromLatin1(kEnabledKey), !m_muted);
    settings.sync();
    qInfo() << "KIDE login music preference file:" << settings.fileName()
            << "status" << settings.status();
}

void KideLoginMusicController::saveVolume()
{
    QSettings settings(preferencesPath(), QSettings::IniFormat);
    settings.setValue(QString::fromLatin1(kVolumeKey), m_userVolume);
    settings.sync();
    qInfo() << "KIDE login music volume preference:" << m_userVolume;
}

void KideLoginMusicController::reportError(const QString &message)
{
    qWarning() << "KIDE login music:" << message;
    setAvailable(false);
    if (m_player)
        m_player->stop();
    if (m_audio)
        m_audio->setVolume(0.0f);
    setState(State::Error);
}
