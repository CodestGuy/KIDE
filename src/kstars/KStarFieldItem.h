#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QImage>
#include <QMutex>
#include <QQuickItem>
#include <QTimer>
#include <QVariantList>
#include <QVector>

#include <atomic>

class QSGNode;

// GPU-batched K-star field.  One QSGGeometryNode/one atlas texture/one material
// renders every star as a 4-vertex, 6-index textured quad.  The GUI thread
// supplies an immutable snapshot; the render thread only reads it.
class KStarFieldItem : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(bool started READ started WRITE setStarted NOTIFY startedChanged)
    Q_PROPERTY(QString layoutSeed READ layoutSeed WRITE setLayoutSeed
               NOTIFY layoutSeedChanged)
    Q_PROPERTY(int starCount READ starCount NOTIFY starCountChanged)

public:
    explicit KStarFieldItem(QQuickItem *parent = nullptr);
    ~KStarFieldItem() override;

    bool started() const { return m_started.load(std::memory_order_relaxed); }
    void setStarted(bool started);
    QString layoutSeed() const { return m_layoutSeed; }
    void setLayoutSeed(const QString &seed);
    int starCount() const { return m_starCount; }

    // Each entry is expected to contain oj, problem_id and optionally
    // difficulty.  Duplicate (oj, problem_id) pairs are ignored.
    Q_INVOKABLE void setProblems(const QVariantList &problems);

signals:
    void startedChanged();
    void layoutSeedChanged();
    void starCountChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *data) override;

private:
    struct Star {
        QString key;
        int difficulty = -1;
        QString style;
        quint64 seed = 0;
        qreal nx = 0.5;
        qreal ny = 0.5;
        qreal sizeFactor = 1.0;
        qreal phase = 0.0;
        qreal speed = 16.0;
        qreal angle = 0.0;
        qreal x = 0.0;
        qreal y = 0.0;
        qreal vx = 0.0;
        qreal vy = 0.0;
        bool motionValid = false;
        qreal birth = 0.2;
        qreal fade = 0.3;
        // Only the larger soft/radiant stars keep the atlas' white-hot core.
        // Small stars get their difficulty tint in the shader instead.
        bool whiteCore = true;
    };

    struct Sprite {
        float u0 = 0.0f;
        float v0 = 0.0f;
        float u1 = 1.0f;
        float v1 = 1.0f;
        float tintR = 1.0f;
        float tintG = 1.0f;
        float tintB = 1.0f;
    };

    void loadAtlas();
    void rebuildStarsLocked();
    void initializeMotionLocked(qreal viewWidth, qreal viewHeight);
    void remapMotionLocked(qreal viewWidth, qreal viewHeight);
    void clampStarLocked(Star &star, qreal viewWidth, qreal viewHeight,
                         qreal spriteSize);
    void tick();
    static quint64 mix64(quint64 value);
    static qreal unit(quint64 value);
    Sprite spriteFor(int difficulty, const QString &style);
    void stopTicker();

    QImage m_atlas;
    QHash<int, QHash<QString, Sprite>> m_sprites;
    mutable QMutex m_mutex;
    QVector<Star> m_stars;
    QString m_layoutSeed = QStringLiteral("kide");
    int m_starCount = 0;
    bool m_catalogLoaded = false;

    std::atomic<bool> m_started{false};
    std::atomic<qint64> m_animMs{0};
    QTimer m_ticker;
    bool m_perfEnabled = false;
    bool m_frameSignalConnected = false;
    QVector<int> m_frameDeltas;
    QElapsedTimer m_frameClock;
    QElapsedTimer m_clock;
    qreal m_lastWidth = 0.0;
    qreal m_lastHeight = 0.0;
};
