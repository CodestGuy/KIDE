#pragma once

#include "effects/ConfettiSystem.h"

#include <QElapsedTimer>
#include <QMutex>
#include <QPointer>
#include <QQuickItem>
#include <QTimer>

class QQuickWindow;
class QSGNode;

// One Scene Graph node renders every confetti particle.  The GUI thread owns
// the simulation; updatePaintNode() only reads the already-stable particle
// array during the scene-graph sync phase.
class ConfettiQuickItem : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(int particleCount READ particleCount NOTIFY runningChanged)

public:
    explicit ConfettiQuickItem(QQuickItem *parent = nullptr);

    bool running() const { return m_system.running(); }
    int particleCount() const { return m_system.activeCount(); }

    Q_INVOKABLE void startCelebration();
    Q_INVOKABLE void stopEmission();
    Q_INVOKABLE void stop();

signals:
    void runningChanged();
    // Emitted once when the right cannon has launched every one of its
    // particles.  This is an emission event, not "all confetti left screen".
    void rightBurstFinished();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *data) override;
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;

private:
    void tick();
    void onWindowChanged(QQuickWindow *window);
    void updateTimerForVisibility();

    ConfettiSystem m_system;
    mutable QMutex m_mutex;
    QTimer m_timer;
    QElapsedTimer m_clock;
    qint64 m_lastNs = 0;
    bool m_rightBurstNotified = false;
    QPointer<QQuickWindow> m_window;
};
