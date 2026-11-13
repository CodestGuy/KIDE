#pragma once

#include <QRgb>
#include <QSizeF>

#include <array>
#include <random>
#include <vector>

// One piece of rectangular confetti.  All parameters are chosen when the
// particle is created; the simulation never re-randomises an active particle.
struct ConfettiParticle
{
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;

    float width = 4.0f;
    float height = 12.0f;

    float rotation = 0.0f;
    float angularVelocity = 0.0f;

    float flipPhase = 0.0f;
    float flipSpeed = 0.0f;

    float windPhase = 0.0f;
    float windFrequency = 1.0f;
    float windAmplitude = 40.0f;

    float dragBase = 0.7f;
    float dragGain = 2.4f;
    float gravity = 1050.0f;

    float age = 0.0f;
    float releaseAt = 0.0f;
    float lifetime = 12.0f;

    QRgb color = qRgb(230, 70, 70);
    bool launched = false;
    bool active = false;
    int side = 0; // -1 left, +1 right
};

// Lightweight, GUI-thread confetti simulation.  The QQuickItem drives this
// with real elapsed time and copies only active particle positions into a
// single Scene Graph vertex buffer.  Keeping the simulation independent of
// Qt Quick makes the physics and lifecycle directly unit-testable.
class ConfettiSystem
{
public:
    static constexpr int kMaxParticles = 400;

    ConfettiSystem();

    void setViewport(const QSizeF &size);
    QSizeF viewport() const { return m_viewport; }

    void setSeed(quint32 seed);
    void start();
    void stop();
    // Stop launching new paper (including the delayed right cannon and pending
    // particles) while keeping already-flying paper alive for a soft fade.
    void stopEmission();
    void advance(double dt);

    bool running() const { return m_running; }
    bool leftLaunched() const { return m_leftLaunched; }
    bool rightLaunched() const { return m_rightLaunched; }
    bool rightEmissionFinished() const { return m_rightEmissionComplete; }
    double elapsed() const { return m_elapsed; }
    int activeCount() const;
    int totalCount() const { return static_cast<int>(m_particles.size()); }
    int spawnedLeft() const { return m_leftSpawned; }
    int spawnedRight() const { return m_rightSpawned; }

    const std::vector<ConfettiParticle> &particles() const
    {
        return m_particles;
    }

private:
    void launch(int side);
    void activatePending();
    void updateParticle(ConfettiParticle &p, float dt);
    static float unit(std::mt19937 &rng, float lo, float hi);

    QSizeF m_viewport{1280.0, 800.0};
    std::vector<ConfettiParticle> m_particles;
    std::mt19937 m_rng;
    double m_elapsed = 0.0;
    bool m_running = false;
    bool m_leftLaunched = false;
    bool m_rightLaunched = false;
    bool m_rightEmissionComplete = false;
    bool m_emissionStopped = false;
    int m_leftSpawned = 0;
    int m_rightSpawned = 0;
};
