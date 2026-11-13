#include "effects/ConfettiQuickItem.h"

#include <QQuickWindow>
#include <QRandomGenerator>
#include <QSGGeometry>
#include <QSGGeometryNode>
#include <QSGMaterial>
#include <QSGVertexColorMaterial>
#include <QWindow>
#include <algorithm>
#include <cmath>

namespace {
constexpr int kMaxParticles = ConfettiSystem::kMaxParticles;

void initializeIndices(QSGGeometry *geometry)
{
    quint16 *indices = geometry->indexDataAsUShort();
    for (int i = 0; i < kMaxParticles; ++i) {
        const quint16 base = static_cast<quint16>(i * 4);
        indices[i * 6 + 0] = base;
        indices[i * 6 + 1] = static_cast<quint16>(base + 1);
        indices[i * 6 + 2] = static_cast<quint16>(base + 2);
        indices[i * 6 + 3] = base;
        indices[i * 6 + 4] = static_cast<quint16>(base + 2);
        indices[i * 6 + 5] = static_cast<quint16>(base + 3);
    }
}
}

ConfettiQuickItem::ConfettiQuickItem(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents, true);
    setClip(true);
    setAcceptedMouseButtons(Qt::NoButton);
    setFiltersChildMouseEvents(false);

    m_timer.setTimerType(Qt::PreciseTimer);
    m_timer.setInterval(16);
    connect(&m_timer, &QTimer::timeout, this, &ConfettiQuickItem::tick);
    connect(this, &QQuickItem::windowChanged, this,
            &ConfettiQuickItem::onWindowChanged);
}

void ConfettiQuickItem::onWindowChanged(QQuickWindow *window)
{
    if (m_window)
        disconnect(m_window, nullptr, this, nullptr);
    m_window = window;
    if (m_window) {
        connect(m_window, &QQuickWindow::visibilityChanged, this,
                [this](QWindow::Visibility) { updateTimerForVisibility(); });
    }
}

void ConfettiQuickItem::updateTimerForVisibility()
{
    if (!m_window)
        return;
    if (m_window->visibility() == QWindow::Minimized) {
        m_timer.stop();
    } else if (m_system.running() && !m_timer.isActive()) {
        // Do not let a long minimized interval become one enormous dt.
        m_lastNs = m_clock.nsecsElapsed();
        m_timer.start();
    }
}

void ConfettiQuickItem::geometryChange(const QRectF &newGeometry,
                                       const QRectF &oldGeometry)
{
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        QMutexLocker locker(&m_mutex);
        m_system.setViewport(newGeometry.size());
    }
    update();
}

void ConfettiQuickItem::startCelebration()
{
    QMutexLocker locker(&m_mutex);
    if (m_system.running())
        return;
    if (width() < 2.0 || height() < 2.0)
        return;

    m_system.setViewport(QSizeF(width(), height()));
    m_system.setSeed(QRandomGenerator::global()->generate());
    m_system.start();
    m_rightBurstNotified = false;
    m_clock.restart();
    m_lastNs = 0;
    m_timer.start();
    update();
    emit runningChanged();
}

void ConfettiQuickItem::stopEmission()
{
    {
        QMutexLocker locker(&m_mutex);
        m_system.stopEmission();
    }
    update();
}

void ConfettiQuickItem::stop()
{
    bool wasRunning = false;
    {
        QMutexLocker locker(&m_mutex);
        wasRunning = m_system.running();
        m_system.stop();
    }
    m_timer.stop();
    m_rightBurstNotified = false;
    update();
    if (wasRunning)
        emit runningChanged();
}

void ConfettiQuickItem::tick()
{
    bool running = false;
    {
        QMutexLocker locker(&m_mutex);
        running = m_system.running();
    }
    if (!running) {
        m_timer.stop();
        emit runningChanged();
        return;
    }

    const qint64 now = m_clock.nsecsElapsed();
    double dt = static_cast<double>(now - m_lastNs) / 1e9;
    m_lastNs = now;
    if (dt <= 0.0)
        return;
    dt = std::min(dt, 0.05);

    // Keep the integrator stable after a short event-loop stall.  The
    // per-step integration is still driven by real elapsed time.
    const int steps = std::max(1, static_cast<int>(std::ceil(dt / 0.016)));
    bool shouldNotifyRight = false;
    {
        QMutexLocker locker(&m_mutex);
        for (int i = 0; i < steps; ++i)
            m_system.advance(dt / steps);
        running = m_system.running();
        if (!m_rightBurstNotified && m_system.rightEmissionFinished()) {
            m_rightBurstNotified = true;
            shouldNotifyRight = true;
        }
    }

    if (shouldNotifyRight)
        emit rightBurstFinished();
    update();
    if (!running) {
        m_timer.stop();
        emit runningChanged();
    }
}

QSGNode *ConfettiQuickItem::updatePaintNode(QSGNode *oldNode,
                                            UpdatePaintNodeData *)
{
    auto *node = static_cast<QSGGeometryNode *>(oldNode);
    if (!node) {
        node = new QSGGeometryNode;
        auto *geometry = new QSGGeometry(
            QSGGeometry::defaultAttributes_ColoredPoint2D(),
            kMaxParticles * 4, kMaxParticles * 6);
        geometry->setDrawingMode(QSGGeometry::DrawTriangles);
        geometry->setVertexDataPattern(QSGGeometry::DynamicPattern);
        geometry->setIndexDataPattern(QSGGeometry::StaticPattern);
        initializeIndices(geometry);

        auto *material = new QSGVertexColorMaterial;
        material->setFlag(QSGMaterial::Blending, true);

        node->setGeometry(geometry);
        node->setFlag(QSGNode::OwnsGeometry);
        node->setMaterial(material);
        node->setFlag(QSGNode::OwnsMaterial);
    }

    QSGGeometry *geometry = node->geometry();
    QSGGeometry::ColoredPoint2D *vertices = geometry->vertexDataAsColoredPoint2D();
    int slot = 0;

    QMutexLocker locker(&m_mutex);
    for (const ConfettiParticle &p : m_system.particles()) {
        if (slot >= kMaxParticles)
            break;
        QSGGeometry::ColoredPoint2D *quad = vertices + slot * 4;
        ++slot;
        if (!p.active) {
            // Degenerate transparent quad: the fixed index buffer still points
            // at it, but it contributes no pixels.
            for (int i = 0; i < 4; ++i)
                quad[i].set(0.0f, 0.0f, 0, 0, 0, 0);
            continue;
        }

        const float flip = std::abs(std::cos(p.flipPhase));
        const float projectedWidth = std::max(0.18f, flip) * p.width;
        const float halfW = projectedWidth * 0.5f;
        const float halfH = p.height * 0.5f;
        const float brightness = 0.84f + 0.16f * flip;
        const int r = std::clamp(static_cast<int>(qRed(p.color) * brightness), 0, 255);
        const int g = std::clamp(static_cast<int>(qGreen(p.color) * brightness), 0, 255);
        const int b = std::clamp(static_cast<int>(qBlue(p.color) * brightness), 0, 255);

        const float ca = std::cos(p.rotation);
        const float sa = std::sin(p.rotation);
        const float lx[4] = {-halfW, halfW, halfW, -halfW};
        const float ly[4] = {-halfH, -halfH, halfH, halfH};
        for (int i = 0; i < 4; ++i) {
            const float rx = lx[i] * ca - ly[i] * sa;
            const float ry = lx[i] * sa + ly[i] * ca;
            quad[i].set(p.x + rx, p.y + ry,
                        static_cast<uchar>(r), static_cast<uchar>(g),
                        static_cast<uchar>(b), 255);
        }
    }

    // Keep one fixed-capacity geometry.  Remaining slots are already
    // degenerate/transparent from the loop above only if they were written;
    // clear the rest once per frame as well.
    for (; slot < kMaxParticles; ++slot) {
        QSGGeometry::ColoredPoint2D *quad = vertices + slot * 4;
        for (int i = 0; i < 4; ++i)
            quad[i].set(0.0f, 0.0f, 0, 0, 0, 0);
    }
    node->markDirty(QSGNode::DirtyGeometry);
    return node;
}
