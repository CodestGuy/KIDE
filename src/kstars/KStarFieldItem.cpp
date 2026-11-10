#include "kstars/KStarFieldItem.h"

#include <QByteArray>
#include <QColor>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMatrix4x4>
#include <QMutexLocker>
#include <QSet>
#include <QQuickWindow>
#include <QSGGeometry>
#include <QSGGeometryNode>
#include <QSGMaterial>
#include <QSGMaterialShader>
#include <QSGTexture>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace {

constexpr char kAtlasPath[] = ":/kstars/kstar_atlas_1152x384.png";
constexpr char kManifestPath[] = ":/kstars/kstar_atlas_manifest.json";
constexpr char kVertexShaderPath[] = ":/kstars/kstar.vert.qsb";
constexpr char kFragmentShaderPath[] = ":/kstars/kstar.frag.qsb";
constexpr qreal kPi = 3.14159265358979323846;

struct KStarVertex
{
    float x;
    float y;
    float u;
    float v;
    float alpha;
    float tintR;
    float tintG;
    float tintB;
    float whiteCore;
};

const QSGGeometry::Attribute kStarAttributes[] = {
    QSGGeometry::Attribute::create(0, 2, QSGGeometry::FloatType, true),
    QSGGeometry::Attribute::create(1, 2, QSGGeometry::FloatType),
    QSGGeometry::Attribute::create(2, 1, QSGGeometry::FloatType),
    QSGGeometry::Attribute::create(3, 3, QSGGeometry::FloatType),
    QSGGeometry::Attribute::create(4, 1, QSGGeometry::FloatType)
};
const QSGGeometry::AttributeSet kStarAttributeSet = {
    5, sizeof(KStarVertex), kStarAttributes
};

qreal smoothstep01(qreal value)
{
    const qreal t = std::clamp(value, 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

quint64 fnv1a(const QByteArray &bytes, quint64 seed = 1469598103934665603ULL)
{
    quint64 hash = seed;
    for (const char ch : bytes) {
        hash ^= static_cast<unsigned char>(ch);
        hash *= 1099511628211ULL;
    }
    return hash;
}

class KStarMaterialShader;

class KStarMaterial final : public QSGMaterial
{
public:
    explicit KStarMaterial(QSGTexture *texture)
        : m_texture(texture)
    {
        setFlag(Blending);
    }

    ~KStarMaterial() override
    {
        delete m_texture;
    }

    QSGMaterialType *type() const override
    {
        static QSGMaterialType materialType;
        return &materialType;
    }

    QSGMaterialShader *createShader(QSGRendererInterface::RenderMode) const override;

    int compare(const QSGMaterial *other) const override
    {
        const auto *material = static_cast<const KStarMaterial *>(other);
        if (m_texture == material->m_texture)
            return 0;
        return reinterpret_cast<quintptr>(m_texture)
                < reinterpret_cast<quintptr>(material->m_texture) ? -1 : 1;
    }

    QSGTexture *texture() const { return m_texture; }
    void setTexture(QSGTexture *texture) { m_texture = texture; }

private:
    QSGTexture *m_texture = nullptr;
};

class KStarMaterialShader final : public QSGMaterialShader
{
public:
    KStarMaterialShader()
    {
        setShaderFileName(VertexStage, QString::fromLatin1(kVertexShaderPath));
        setShaderFileName(FragmentStage, QString::fromLatin1(kFragmentShaderPath));
        setFlag(UpdatesGraphicsPipelineState);
    }

    bool updateUniformData(RenderState &state, QSGMaterial *newMaterial,
                           QSGMaterial *oldMaterial) override
    {
        Q_UNUSED(newMaterial);
        Q_UNUSED(oldMaterial);
        QByteArray *data = state.uniformData();
        if (!data || data->size() < 68)
            return false;
        const QMatrix4x4 matrix = state.combinedMatrix();
        std::memcpy(data->data(), matrix.constData(), 64);
        const float opacity = state.opacity();
        std::memcpy(data->data() + 64, &opacity, sizeof(float));
        return true;
    }

    void updateSampledImage(RenderState &state, int binding, QSGTexture **texture,
                            QSGMaterial *newMaterial, QSGMaterial *oldMaterial) override
    {
        Q_UNUSED(state);
        Q_UNUSED(oldMaterial);
        if (binding != 1 || !texture)
            return;
        auto *material = static_cast<KStarMaterial *>(newMaterial);
        *texture = material->texture();
        if (*texture) {
            // createTextureFromImage() leaves image upload pending.  The
            // built-in simple-texture node commits it implicitly; a custom
            // material must enqueue it explicitly or the sampler remains empty.
            (*texture)->commitTextureOperations(state.rhi(),
                                                state.resourceUpdateBatch());
        }
    }

    bool updateGraphicsPipelineState(RenderState &state,
                                     GraphicsPipelineState *pipeline,
                                     QSGMaterial *newMaterial,
                                     QSGMaterial *oldMaterial) override
    {
        Q_UNUSED(state);
        Q_UNUSED(newMaterial);
        Q_UNUSED(oldMaterial);
        if (!pipeline)
            return false;
        // The atlas is uploaded as RGBA8888_Premultiplied.
        pipeline->blendEnable = true;
        pipeline->srcColor = GraphicsPipelineState::One;
        pipeline->dstColor = GraphicsPipelineState::OneMinusSrcAlpha;
        pipeline->opColor = GraphicsPipelineState::BlendOp::Add;
        pipeline->separateBlendFactors = true;
        pipeline->srcAlpha = GraphicsPipelineState::One;
        pipeline->dstAlpha = GraphicsPipelineState::OneMinusSrcAlpha;
        pipeline->opAlpha = GraphicsPipelineState::BlendOp::Add;
        return true;
    }
};

QSGMaterialShader *KStarMaterial::createShader(QSGRendererInterface::RenderMode) const
{
    return new KStarMaterialShader;
}

} // namespace

KStarFieldItem::KStarFieldItem(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    loadAtlas();
    m_perfEnabled = qEnvironmentVariableIsSet("KIDE_KSTARS_PERF");
    m_ticker.setInterval(16);
    m_ticker.setTimerType(Qt::PreciseTimer);
    connect(&m_ticker, &QTimer::timeout, this, &KStarFieldItem::tick);
}

KStarFieldItem::~KStarFieldItem()
{
    stopTicker();
}

void KStarFieldItem::loadAtlas()
{
    if (m_catalogLoaded)
        return;
    m_catalogLoaded = true;

    QFile manifestFile(QString::fromLatin1(kManifestPath));
    if (manifestFile.open(QIODevice::ReadOnly)) {
        const QJsonDocument document = QJsonDocument::fromJson(manifestFile.readAll());
        const QJsonArray entries = document.object().value(QStringLiteral("entries")).toArray();
        for (const QJsonValue &value : entries) {
            const QJsonObject entry = value.toObject();
            const int difficulty = entry.value(QStringLiteral("difficulty")).toInt(-1);
            const QString style = entry.value(QStringLiteral("style")).toString();
            if (difficulty < 0 || style.isEmpty())
                continue;
            Sprite sprite;
            sprite.u0 = static_cast<float>(entry.value(QStringLiteral("u0")).toDouble(0.0));
            sprite.v0 = static_cast<float>(entry.value(QStringLiteral("v0")).toDouble(0.0));
            sprite.u1 = static_cast<float>(entry.value(QStringLiteral("u1")).toDouble(1.0));
            sprite.v1 = static_cast<float>(entry.value(QStringLiteral("v1")).toDouble(1.0));
            const QColor tint(entry.value(QStringLiteral("hex")).toString());
            if (tint.isValid()) {
                sprite.tintR = static_cast<float>(tint.redF());
                sprite.tintG = static_cast<float>(tint.greenF());
                sprite.tintB = static_cast<float>(tint.blueF());
            }
            m_sprites[difficulty].insert(style, sprite);
        }
    }

    QImage image(QString::fromLatin1(kAtlasPath));
    if (!image.isNull()) {
        // The source atlas is straight-alpha.  Scene graph source-over blending
        // and the shader both expect premultiplied RGBA.
        m_atlas = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    } else {
        qWarning("KStars: failed to load atlas %s", kAtlasPath);
    }
}

void KStarFieldItem::stopTicker()
{
    m_ticker.stop();
}

void KStarFieldItem::setStarted(bool started)
{
    if (m_started.load(std::memory_order_relaxed) == started)
        return;
    m_started.store(started, std::memory_order_relaxed);
    if (started) {
        m_animMs.store(0, std::memory_order_relaxed);
        m_clock.restart();
        {
            QMutexLocker locker(&m_mutex);
            m_lastWidth = 0.0;
            m_lastHeight = 0.0;
            initializeMotionLocked(width(), height());
        }
        m_frameDeltas.clear();
        m_frameClock.restart();
        if (m_perfEnabled && window() && !m_frameSignalConnected) {
            m_frameSignalConnected = true;
            connect(window(), &QQuickWindow::frameSwapped, this, [this] {
                if (!m_perfEnabled || !m_started.load(std::memory_order_relaxed))
                    return;
                const qint64 delta = m_frameClock.restart();
                if (delta > 0 && delta < 200)
                    m_frameDeltas.append(static_cast<int>(delta));
                if (m_frameDeltas.size() < 120)
                    return;
                QVector<int> sorted = m_frameDeltas;
                std::sort(sorted.begin(), sorted.end());
                const int p95 = sorted.at(qMin(sorted.size() - 1,
                                               static_cast<qsizetype>(sorted.size() * 0.95)));
                int sum = 0;
                for (const int value : sorted)
                    sum += value;
                qInfo("KStars perf: stars=%d frames=%d avg=%.2fms p95=%dms",
                      m_starCount, sorted.size(),
                      static_cast<double>(sum) / sorted.size(), p95);
                m_frameDeltas.clear();
            }, Qt::DirectConnection);
        }
        m_ticker.start();
        update();
    } else {
        stopTicker();
        update();
    }
    emit startedChanged();
}

void KStarFieldItem::setLayoutSeed(const QString &seed)
{
    const QString normalized = seed.trimmed();
    if (m_layoutSeed == normalized)
        return;
    {
        QMutexLocker locker(&m_mutex);
        m_layoutSeed = normalized;
        rebuildStarsLocked();
    }
    emit layoutSeedChanged();
    update();
}

void KStarFieldItem::tick()
{
    if (!m_started.load(std::memory_order_relaxed))
        return;
    // Do not advance the intro/drift clock while the window is minimized or
    // otherwise not visible.  Capping the delta also prevents a long UI stall
    // from turning into a visual jump.
    if (!window() || !window()->isVisible()
        || window()->visibility() == QWindow::Minimized) {
        // Do not accumulate the hidden interval into the next visible frame.
        m_clock.restart();
        return;
    }
    if (width() <= 0.0 || height() <= 0.0)
        return;
    qint64 delta = m_clock.isValid() ? m_clock.restart() : 16;
    delta = std::clamp<qint64>(delta, 0, 100);
    if (delta > 0) {
        QMutexLocker locker(&m_mutex);
        const qreal viewWidth = width();
        const qreal viewHeight = height();
        if (m_lastWidth <= 0.0 || m_lastHeight <= 0.0)
            initializeMotionLocked(viewWidth, viewHeight);
        else if (std::abs(viewWidth - m_lastWidth) > 0.5
                 || std::abs(viewHeight - m_lastHeight) > 0.5)
            remapMotionLocked(viewWidth, viewHeight);

        const qreal spriteSize = std::clamp(qMin(viewWidth, viewHeight) * 0.055,
                                            38.0, 68.0);
        const qreal dt = delta / 1000.0;
        for (Star &star : m_stars) {
            if (!star.motionValid) {
                star.x = star.nx * viewWidth;
                star.y = star.ny * viewHeight;
                star.vx = std::cos(star.angle) * star.speed;
                star.vy = std::sin(star.angle) * star.speed;
                star.motionValid = true;
            }
            star.x += star.vx * dt;
            star.y += star.vy * dt;
            clampStarLocked(star, viewWidth, viewHeight, spriteSize);
        }
    }
    m_animMs.fetch_add(delta, std::memory_order_relaxed);
    update();
}

quint64 KStarFieldItem::mix64(quint64 value)
{
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

qreal KStarFieldItem::unit(quint64 value)
{
    return static_cast<qreal>(value & 0xffffffffULL) / 4294967295.0;
}

KStarFieldItem::Sprite KStarFieldItem::spriteFor(int difficulty, const QString &style)
{
    const int normalizedDifficulty = difficulty < 0 ? 0 : std::clamp(difficulty, 0, 8);
    const auto styleMap = m_sprites.constFind(normalizedDifficulty);
    if (styleMap != m_sprites.constEnd()) {
        const auto sprite = styleMap->constFind(style);
        if (sprite != styleMap->constEnd())
            return *sprite;
        const auto fallback = styleMap->constFind(QStringLiteral("soft"));
        if (fallback != styleMap->constEnd())
            return *fallback;
    }
    return {};
}

void KStarFieldItem::setProblems(const QVariantList &problems)
{
    QVector<Star> parsed;
    parsed.reserve(problems.size());
    QSet<QString> seen;
    for (const QVariant &value : problems) {
        const QVariantMap map = value.toMap();
        const QString oj = map.value(QStringLiteral("oj")).toString().trimmed().toLower();
        const QString problem = map.value(QStringLiteral("problem_id")).toString().trimmed().toUpper();
        if (oj.isEmpty() || problem.isEmpty())
            continue;
        const QString key = oj + QLatin1Char('\n') + problem;
        if (seen.contains(key))
            continue;
        seen.insert(key);
        Star star;
        star.key = key;
        const QVariant difficultyValue = map.value(QStringLiteral("difficulty"));
        if (difficultyValue.isValid() && !difficultyValue.isNull()
            && difficultyValue.canConvert<int>()) {
            star.difficulty = difficultyValue.toInt();
        }
        parsed.append(star);
    }
    std::sort(parsed.begin(), parsed.end(), [](const Star &a, const Star &b) {
        return a.key < b.key;
    });
    {
        QMutexLocker locker(&m_mutex);
        QHash<QString, Star> previousMotion;
        for (const Star &oldStar : m_stars) {
            if (oldStar.motionValid)
                previousMotion.insert(oldStar.key, oldStar);
        }
        m_stars = std::move(parsed);
        rebuildStarsLocked();
        // A data refresh must not teleport stars that are already on screen.
        // Preserve the live motion state for keys that still exist.
        for (Star &star : m_stars) {
            const auto previous = previousMotion.constFind(star.key);
            if (previous == previousMotion.constEnd())
                continue;
            star.x = previous->x;
            star.y = previous->y;
            star.vx = previous->vx;
            star.vy = previous->vy;
            star.motionValid = true;
        }
        initializeMotionLocked(width(), height());
    }
    m_starCount = m_stars.size();
    emit starCountChanged();
    update();
}

void KStarFieldItem::rebuildStarsLocked()
{
    const quint64 userSeed = fnv1a(m_layoutSeed.toUtf8());
    for (Star &star : m_stars) {
        const quint64 base = mix64(userSeed ^ fnv1a(star.key.toUtf8()));
        star.seed = base;
        const quint64 styleSeed = mix64(base ^ 0x51f15e5aULL);
        const int styleValue = static_cast<int>(styleSeed % 100);
        star.style = styleValue < 55 ? QStringLiteral("soft")
                   : styleValue < 80 ? QStringLiteral("radiant")
                                     : QStringLiteral("pinpoint");
        star.nx = 0.035 + 0.93 * unit(mix64(base ^ 0x8a5cd789ULL));
        star.ny = 0.045 + 0.91 * unit(mix64(base ^ 0x2c1b3c6dULL));
        star.sizeFactor = 0.86 + 0.28 * unit(mix64(base ^ 0x9e3779b9ULL));
        // Keeping the white core on the larger soft/radiant sprites preserves
        // the "big star" look; tiny pinpoint sprites become pure color.
        star.whiteCore = star.style != QStringLiteral("pinpoint")
            && star.sizeFactor >= 1.08;
        star.phase = 2.0 * kPi * unit(mix64(base ^ 0x165667b1ULL));
        // Whole-field wandering: a stable direction and speed per star, with
        // the same 9-25 px/s range as the login particle field.  No fixed
        // home point and no tiny orbit around it.
        star.speed = 9.0 + 16.0 * unit(mix64(base ^ 0x4cf5ad43ULL));
        star.angle = 2.0 * kPi * unit(mix64(base ^ 0x85ebca6bULL));
        star.motionValid = false;
        star.x = 0.0;
        star.y = 0.0;
        star.vx = 0.0;
        star.vy = 0.0;
        star.birth = 0.10 + 0.90 * unit(mix64(base ^ 0xd3a2646cULL));
        star.fade = 0.18 + 0.24 * unit(mix64(base ^ 0xfd7046c5ULL));
    }
}

void KStarFieldItem::clampStarLocked(Star &star, qreal viewWidth,
                                     qreal viewHeight, qreal spriteSize)
{
    Q_UNUSED(spriteSize);
    // Bounce on the actual client-area edge.  The sprite's transparent halo may
    // be clipped at the very edge; that is intentional, otherwise stars appear
    // to bounce off a smaller invisible rectangle inset by half a sprite.
    if (viewWidth < 1.0) {
        star.x = 0.0;
        star.vx = 0.0;
    } else {
        if (star.x < 0.0) {
            star.x = 0.0;
            star.vx = std::abs(star.vx);
        } else if (star.x > viewWidth) {
            star.x = viewWidth;
            star.vx = -std::abs(star.vx);
        }
    }
    if (viewHeight < 1.0) {
        star.y = 0.0;
        star.vy = 0.0;
    } else {
        if (star.y < 0.0) {
            star.y = 0.0;
            star.vy = std::abs(star.vy);
        } else if (star.y > viewHeight) {
            star.y = viewHeight;
            star.vy = -std::abs(star.vy);
        }
    }
}

void KStarFieldItem::initializeMotionLocked(qreal viewWidth, qreal viewHeight)
{
    m_lastWidth = viewWidth;
    m_lastHeight = viewHeight;
    if (viewWidth <= 0.0 || viewHeight <= 0.0)
        return;
    const qreal spriteSize = std::clamp(qMin(viewWidth, viewHeight) * 0.055,
                                        38.0, 68.0);
    for (Star &star : m_stars) {
        if (!star.motionValid) {
            star.x = star.nx * viewWidth;
            star.y = star.ny * viewHeight;
            star.vx = std::cos(star.angle) * star.speed;
            star.vy = std::sin(star.angle) * star.speed;
            star.motionValid = true;
        }
        clampStarLocked(star, viewWidth, viewHeight, spriteSize);
    }
}

void KStarFieldItem::remapMotionLocked(qreal viewWidth, qreal viewHeight)
{
    if (viewWidth <= 0.0 || viewHeight <= 0.0)
        return;
    if (m_lastWidth <= 0.0 || m_lastHeight <= 0.0) {
        initializeMotionLocked(viewWidth, viewHeight);
        return;
    }
    const qreal sx = viewWidth / m_lastWidth;
    const qreal sy = viewHeight / m_lastHeight;
    const qreal spriteSize = std::clamp(qMin(viewWidth, viewHeight) * 0.055,
                                        38.0, 68.0);
    for (Star &star : m_stars) {
        if (star.motionValid) {
            star.x *= sx;
            star.y *= sy;
        }
        clampStarLocked(star, viewWidth, viewHeight, spriteSize);
    }
    m_lastWidth = viewWidth;
    m_lastHeight = viewHeight;
}

QSGNode *KStarFieldItem::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    if (!isVisible() || width() <= 0 || height() <= 0) {
        delete oldNode;
        return nullptr;
    }

    QSGGeometryNode *node = static_cast<QSGGeometryNode *>(oldNode);
    if (!node) {
        auto *geometry = new QSGGeometry(kStarAttributeSet, 0, 0,
                                         QSGGeometry::UnsignedIntType);
        geometry->setDrawingMode(QSGGeometry::DrawTriangles);
        node = new QSGGeometryNode;
        node->setGeometry(geometry);
        node->setFlag(QSGNode::OwnsGeometry);
        node->setMaterial(new KStarMaterial(nullptr));
        node->setFlag(QSGNode::OwnsMaterial);
    }

    auto *material = static_cast<KStarMaterial *>(node->material());
    if (material->texture() == nullptr && !m_atlas.isNull() && window()) {
        QSGTexture *texture = window()->createTextureFromImage(m_atlas);
        if (texture) {
            texture->setFiltering(QSGTexture::Linear);
            texture->setHorizontalWrapMode(QSGTexture::ClampToEdge);
            texture->setVerticalWrapMode(QSGTexture::ClampToEdge);
            material->setTexture(texture);
        }
    }

    // Keep the snapshot alive for the render pass without copying the full
    // star vector every frame.  GUI-side setProblems()/setLayoutSeed() hold the
    // same mutex and only run on account/data changes.
    QMutexLocker locker(&m_mutex);
    const QVector<Star> &stars = m_stars;
    const qint64 elapsedMs = m_animMs.load(std::memory_order_relaxed);

    QSGGeometry *geometry = node->geometry();
    const int starCount = stars.size();
    if (geometry->vertexCount() != starCount * 4
        || geometry->indexCount() != starCount * 6) {
        geometry->allocate(starCount * 4, starCount * 6);
    }
    geometry->setDrawingMode(QSGGeometry::DrawTriangles);

    KStarVertex *vertices = static_cast<KStarVertex *>(geometry->vertexData());
    quint32 *indices = geometry->indexDataAsUInt();
    // The quad is deliberately larger than the visible core: most of the
    // sprite area is transparent halo.  This keeps cores at 1-3 physical
    // pixels while retaining the fine colored bloom from the atlas.
    const qreal spriteSize = std::clamp(qMin(width(), height()) * 0.055, 38.0, 68.0);
    const qreal time = elapsedMs / 1000.0;
    const qreal viewWidth = width();
    const qreal viewHeight = height();
    for (int i = 0; i < starCount; ++i) {
        const Star &star = stars.at(i);
        const qreal fadeIn = smoothstep01((time - star.birth) / star.fade);
        const qreal breath = 0.86 + 0.14 * std::sin(time * 0.42 + star.phase);
        const float alpha = static_cast<float>(
            std::clamp(fadeIn * breath, 0.0, 1.0));
        // Positions are integrated and bounced by tick() on the GUI thread;
        // the render thread consumes the latest snapshot.
        const qreal x = star.motionValid ? star.x : star.nx * viewWidth;
        const qreal y = star.motionValid ? star.y : star.ny * viewHeight;
        const qreal half = spriteSize * star.sizeFactor * 0.5;
        const Sprite sprite = spriteFor(star.difficulty, star.style);
        const float whiteCore = star.whiteCore ? 1.0f : 0.0f;
        const int base = i * 4;
        vertices[base + 0] = { static_cast<float>(x - half),
                               static_cast<float>(y - half),
                               sprite.u0, sprite.v0, alpha,
                               sprite.tintR, sprite.tintG, sprite.tintB, whiteCore };
        vertices[base + 1] = { static_cast<float>(x + half),
                               static_cast<float>(y - half),
                               sprite.u1, sprite.v0, alpha,
                               sprite.tintR, sprite.tintG, sprite.tintB, whiteCore };
        vertices[base + 2] = { static_cast<float>(x + half),
                               static_cast<float>(y + half),
                               sprite.u1, sprite.v1, alpha,
                               sprite.tintR, sprite.tintG, sprite.tintB, whiteCore };
        vertices[base + 3] = { static_cast<float>(x - half),
                               static_cast<float>(y + half),
                               sprite.u0, sprite.v1, alpha,
                               sprite.tintR, sprite.tintG, sprite.tintB, whiteCore };
        const int indexBase = i * 4;
        indices[i * 6 + 0] = indexBase + 0;
        indices[i * 6 + 1] = indexBase + 1;
        indices[i * 6 + 2] = indexBase + 2;
        indices[i * 6 + 3] = indexBase + 0;
        indices[i * 6 + 4] = indexBase + 2;
        indices[i * 6 + 5] = indexBase + 3;
    }
    geometry->markVertexDataDirty();
    geometry->markIndexDataDirty();
    node->markDirty(QSGNode::DirtyGeometry | QSGNode::DirtyMaterial);
    return node;
}
