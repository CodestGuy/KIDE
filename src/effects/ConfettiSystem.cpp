#include "effects/ConfettiSystem.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
constexpr double kRightLaunchTime = 0.30;
constexpr int kParticlesPerSide = 140;
constexpr float kPi = 3.14159265358979323846f;

const std::array<QRgb, 10> kPalette = {
    qRgb(229, 57, 53),    // red
    qRgb(251, 140, 0),    // orange
    qRgb(253, 216, 53),   // yellow
    qRgb(67, 160, 71),    // green
    qRgb(0, 172, 193),    // cyan
    qRgb(30, 136, 229),   // blue
    qRgb(142, 36, 170),   // purple
    qRgb(236, 64, 122),   // pink
    qRgb(216, 27, 96),    // magenta
    qRgb(0, 191, 165),    // turquoise
};
}

ConfettiSystem::ConfettiSystem()
    : m_rng(std::random_device{}())
{
    m_particles.reserve(kMaxParticles);
}

void ConfettiSystem::setViewport(const QSizeF &size)
{
    if (!size.isValid() || size.width() < 2.0 || size.height() < 2.0)
        return;
    if (m_running && m_viewport.width() > 2.0 && m_viewport.height() > 2.0) {
        const float sx = static_cast<float>(size.width() / m_viewport.width());
        const float sy = static_cast<float>(size.height() / m_viewport.height());
        const float ss = (sx + sy) * 0.5f;
        for (ConfettiParticle &p : m_particles) {
            p.x *= sx;
            p.y *= sy;
            p.vx *= sx;
            p.vy *= sy;
            p.width = std::max(1.0f, p.width * ss);
            p.height = std::max(2.0f, p.height * ss);
        }
    }
    m_viewport = size;
}

void ConfettiSystem::setSeed(quint32 seed)
{
    m_rng.seed(seed);
}

void ConfettiSystem::start()
{
    m_particles.clear();
    m_elapsed = 0.0;
    m_leftLaunched = false;
    m_rightLaunched = false;
    m_rightEmissionComplete = false;
    m_emissionStopped = false;
    m_leftSpawned = 0;
    m_rightSpawned = 0;
    m_running = true;
    launch(-1);
    m_leftLaunched = true;
}

void ConfettiSystem::stopEmission()
{
    if (!m_running)
        return;
    m_emissionStopped = true;
    // Suppress the delayed right cannon and pending releases.  Active pieces
    // keep their physics until they leave the viewport or are explicitly
    // cleared by stop() at the end of the overlay exit.
    m_rightLaunched = true;
    m_rightEmissionComplete = true;
}

void ConfettiSystem::stop()
{
    m_particles.clear();
    m_running = false;
    m_leftLaunched = false;
    m_rightLaunched = false;
    m_rightEmissionComplete = false;
    m_emissionStopped = false;
    m_leftSpawned = 0;
    m_rightSpawned = 0;
    m_elapsed = 0.0;
}

float ConfettiSystem::unit(std::mt19937 &rng, float lo, float hi)
{
    std::uniform_real_distribution<float> d(lo, hi);
    return d(rng);
}

void ConfettiSystem::launch(int side)
{
    const float w = static_cast<float>(m_viewport.width());
    const float h = static_cast<float>(m_viewport.height());
    const float density = std::clamp(std::min(w, h) / 720.0f, 0.55f, 1.0f);
    const int count = std::min(
        static_cast<int>(std::round(kParticlesPerSide * density)),
        kMaxParticles - static_cast<int>(m_particles.size()));
    if (count <= 0)
        return;

    const float sizeScale = std::clamp(h / 800.0f, 0.70f, 1.35f);
    const float baseAngle = side < 0 ? -0.88f : -2.26f; // -50.4 deg / -129.5 deg
    const float angleSpread = 0.40f;
    const float originX = side < 0 ? w * 0.05f : w * 0.95f;
    const float originY = h * 0.94f;
    const float sideTime = side > 0 ? static_cast<float>(kRightLaunchTime) : 0.0f;

    for (int i = 0; i < count; ++i) {
        ConfettiParticle p;
        p.side = side;
        p.x = originX + unit(m_rng, -0.025f, 0.025f) * w;
        p.y = originY + unit(m_rng, -0.018f, 0.004f) * h;

        const float angle = baseAngle + unit(m_rng, -angleSpread, angleSpread);
        const float speed = h * unit(m_rng, 1.15f, 1.95f);
        p.vx = std::cos(angle) * speed;
        p.vy = std::sin(angle) * speed;

        p.width = unit(m_rng, 3.0f, 7.0f) * sizeScale;
        p.height = p.width * unit(m_rng, 2.2f, 3.8f);
        p.rotation = unit(m_rng, 0.0f, 2.0f * kPi);
        const float spin = unit(m_rng, 1.8f, 7.5f);
        p.angularVelocity = (m_rng() & 1u) ? spin : -spin;
        p.flipPhase = unit(m_rng, 0.0f, 2.0f * kPi);
        p.flipSpeed = unit(m_rng, 2.0f, 7.0f);
        p.windPhase = unit(m_rng, 0.0f, 2.0f * kPi);
        p.windFrequency = unit(m_rng, 0.65f, 1.75f);
        p.windAmplitude = unit(m_rng, 25.0f, 75.0f);
        p.dragBase = unit(m_rng, 0.55f, 0.95f);
        p.dragGain = unit(m_rng, 4.8f, 6.5f);
        p.gravity = unit(m_rng, 650.0f, 850.0f) * sizeScale;
        p.releaseAt = sideTime + unit(m_rng, 0.0f, 0.14f);
        p.lifetime = 12.0f;
        p.color = kPalette[m_rng() % kPalette.size()];

        m_particles.push_back(p);
    }

    if (side < 0)
        m_leftSpawned += count;
    else
        m_rightSpawned += count;
}

void ConfettiSystem::advance(double dt)
{
    if (!m_running || dt <= 0.0)
        return;

    // The QQuickItem sub-steps long frames, but keep a hard ceiling here as
    // well so a test or a stalled event loop cannot tunnel every particle out.
    const float step = static_cast<float>(std::min(dt, 0.05));
    m_elapsed += step;

    if (!m_rightLaunched && m_elapsed >= kRightLaunchTime) {
        launch(1);
        m_rightLaunched = true;
    }

    for (ConfettiParticle &p : m_particles) {
        if (!p.launched) {
            if (m_emissionStopped) {
                p.active = false;
                continue;
            }
            if (m_elapsed + 1e-9 >= p.releaseAt) {
                p.launched = true;
                p.active = true;
                p.age = 0.0f;
            }
            continue;
        }
        if (!p.active)
            continue;
        updateParticle(p, step);
    }

    if (m_rightLaunched && !m_rightEmissionComplete) {
        bool pending = false;
        for (const ConfettiParticle &p : m_particles) {
            if (p.side > 0 && !p.launched) {
                pending = true;
                break;
            }
        }
        if (!pending)
            m_rightEmissionComplete = true;
    }

    if (m_rightLaunched && activeCount() == 0)
        m_running = false;
}

void ConfettiSystem::updateParticle(ConfettiParticle &p, float dt)
{
    p.age += dt;

    // The drag grows as the paper opens up.  The early burst stays fast; the
    // later fall approaches a soft terminal speed instead of accelerating
    // like a stone.
    const float drag = p.dragBase + p.dragGain * std::clamp(p.age / 1.5f, 0.0f, 1.0f);
    const float globalWind = 28.0f * std::sin(static_cast<float>(m_elapsed) * 0.70f)
        + 14.0f * std::sin(static_cast<float>(m_elapsed) * 1.70f + 1.3f);
    const float localWind = p.windAmplitude
        * std::sin(p.age * p.windFrequency + p.windPhase);
    const float wind = globalWind + localWind;

    p.vx += (-drag * p.vx + wind) * dt;
    p.vy += (p.gravity - drag * p.vy) * dt;

    p.vx = std::clamp(p.vx, -2600.0f, 2600.0f);
    p.vy = std::clamp(p.vy, -2600.0f, 2600.0f);
    p.x += p.vx * dt;
    p.y += p.vy * dt;
    p.rotation += p.angularVelocity * dt;
    p.flipPhase += p.flipSpeed * dt;

    const float halfDiag = 0.5f * std::sqrt(p.width * p.width
                                            + p.height * p.height);
    const float viewW = static_cast<float>(m_viewport.width());
    const float viewH = static_cast<float>(m_viewport.height());
    const float sideMargin = std::max(140.0f, p.width * 2.0f);

    if (p.y - halfDiag > viewH + 6.0f
        || p.x < -sideMargin || p.x > viewW + sideMargin
        || p.age > p.lifetime
        || !std::isfinite(p.x) || !std::isfinite(p.y)
        || !std::isfinite(p.vx) || !std::isfinite(p.vy)) {
        p.active = false;
    }
}

int ConfettiSystem::activeCount() const
{
    int n = 0;
    for (const ConfettiParticle &p : m_particles) {
        if (p.active)
            ++n;
    }
    return n;
}
