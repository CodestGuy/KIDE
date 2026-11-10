#pragma once

#include <QObject>
#include <QString>

class QAudioOutput;
class QMediaPlayer;
class QPropertyAnimation;
class QTimer;

// Owns the single login-screen background-music player.  It is deliberately a
// long-lived object: changing between login/register or fading out must never
// recreate the player.  Playback itself is asynchronous Qt Multimedia work and
// never blocks the GUI thread.
class KideLoginMusicController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(qreal volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(QString state READ stateString NOTIFY stateChanged)
    Q_PROPERTY(bool available READ available NOTIFY stateChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY stateChanged)
    Q_PROPERTY(qint64 positionMs READ positionMs NOTIFY positionChanged)
    Q_PROPERTY(qint64 durationMs READ durationMs NOTIFY durationChanged)

public:
    enum class State {
        Stopped,
        Starting,
        FadingIn,
        Playing,
        FadingOut,
        Paused,
        Error,
    };
    Q_ENUM(State)

    explicit KideLoginMusicController(QObject *parent = nullptr);
    ~KideLoginMusicController() override;

    bool muted() const { return m_muted; }
    qreal volume() const { return m_userVolume; }
    QString stateString() const;
    bool available() const { return m_available; }
    bool playing() const;
    qint64 positionMs() const;
    qint64 durationMs() const;

    // Called only when the startup splash has finished and the login view is
    // actually becoming visible.
    Q_INVOKABLE void startForLogin();
    // Called only from KideAccountController::loginSucceeded, i.e. after the
    // server has confirmed the session.  Never from the login button itself.
    Q_INVOKABLE void fadeOutAndStop();
    Q_INVOKABLE void toggleMuted();
    Q_INVOKABLE void stopImmediately();
    // Pause the login music while the window is minimized; resume at the same
    // position when the login window returns.
    Q_INVOKABLE void setWindowMinimized(bool minimized);

public slots:
    void setMuted(bool muted);
    void setVolume(qreal volume);

signals:
    void mutedChanged();
    void volumeChanged();
    void stateChanged();
    void positionChanged();
    void durationChanged();

private:
    enum class FadeReason {
        None,
        FadeIn,
        FadeOut,
        Mute,
        Unmute,
    };

    void createPlayer();
    void resolveSource();
    void beginFadeIn();
    void beginFadeOut();
    void startFade(qreal endVolume, int durationMs, int easingType,
                   FadeReason reason);
    void stopFade();
    void onFadeFinished();
    void setState(State state);
    void setAvailable(bool available);
    void loadPreferences();
    void saveEnabled();
    void saveVolume();
    void reportError(const QString &message);

    QMediaPlayer *m_player = nullptr;
    QAudioOutput *m_audio = nullptr;
    QPropertyAnimation *m_fade = nullptr;
    QTimer *m_volumeSaveTimer = nullptr;
    State m_state = State::Stopped;
    FadeReason m_fadeReason = FadeReason::None;
    QString m_sourcePath;
    qreal m_userVolume = 0.20;
    bool m_muted = false;
    bool m_available = true;
    qint64 m_lastPosition = 0;
};
