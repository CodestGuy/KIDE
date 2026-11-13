#include "effects/ConfettiSystem.h"

#include <QSet>
#include <QtTest>
#include <cmath>

namespace {
bool finiteParticle(const ConfettiParticle &p)
{
    return std::isfinite(p.x) && std::isfinite(p.y)
        && std::isfinite(p.vx) && std::isfinite(p.vy)
        && std::isfinite(p.rotation) && std::isfinite(p.flipPhase);
}
}

class ConfettiSystemTest : public QObject
{
    Q_OBJECT

private slots:
    void launchesLeftBeforeRight()
    {
        ConfettiSystem system;
        system.setViewport(QSizeF(1280, 800));
        system.setSeed(1234);
        system.start();
        QVERIFY(system.running());
        QVERIFY(system.leftLaunched());
        QVERIFY(!system.rightLaunched());
        QCOMPARE(system.spawnedLeft(), 140);
        QCOMPARE(system.spawnedRight(), 0);

        system.advance(0.016); // 0.05 clamp: use real 60 Hz steps below
        for (int i = 0; i < 17; ++i)
            system.advance(1.0 / 60.0); // 0.283 s
        QVERIFY(!system.rightLaunched());
        for (int i = 0; i < 2; ++i)
            system.advance(1.0 / 60.0); // 0.317 s
        QVERIFY(system.rightLaunched());
        QCOMPARE(system.totalCount(), 280);
        QVERIFY(system.activeCount() > 0);
    }

    void staysWithinParticleLimit()
    {
        ConfettiSystem system;
        system.setViewport(QSizeF(1920, 1080));
        system.setSeed(9);
        system.start();
        for (int i = 0; i < 120; ++i)
            system.advance(1.0 / 60.0);
        QVERIFY(system.totalCount() <= ConfettiSystem::kMaxParticles);
        QVERIFY(system.totalCount() >= 200);
    }

    void rightEmissionCompletesWhileParticlesStillFlying()
    {
        ConfettiSystem system;
        system.setViewport(QSizeF(1280, 800));
        system.setSeed(31);
        system.start();
        QVERIFY(!system.rightEmissionFinished());
        bool finished = false;
        for (int i = 0; i < 60; ++i) {
            system.advance(1.0 / 60.0);
            if (system.rightEmissionFinished()) {
                finished = true;
                break;
            }
        }
        QVERIFY(finished);
        QVERIFY(system.running());
        QVERIFY(system.activeCount() > 0);
    }

    void stopEmissionKeepsCurrentParticlesAndSuppressesTheRightCannon()
    {
        ConfettiSystem system;
        system.setViewport(QSizeF(1280, 800));
        system.setSeed(41);
        system.start();
        for (int i = 0; i < 5; ++i)
            system.advance(1.0 / 60.0);
        const int active = system.activeCount();
        QVERIFY(active > 0);
        QVERIFY(!system.rightLaunched());
        system.stopEmission();
        QVERIFY(system.running());
        QVERIFY(system.rightEmissionFinished());
        QCOMPARE(system.spawnedRight(), 0);
        for (int i = 0; i < 12; ++i)
            system.advance(1.0 / 60.0);
        QCOMPARE(system.spawnedRight(), 0);
        QVERIFY(system.activeCount() > 0);
        QVERIFY(system.activeCount() <= active);
    }

    void allParticlesEventuallyLeave()
    {
        ConfettiSystem system;
        system.setViewport(QSizeF(1280, 800));
        system.setSeed(77);
        system.start();
        for (int i = 0; i < 1200; ++i)
            system.advance(1.0 / 60.0);
        QVERIFY(!system.running());
        QCOMPARE(system.activeCount(), 0);
    }

    void stopClearsAndCancelsPendingRight()
    {
        ConfettiSystem system;
        system.setViewport(QSizeF(1280, 800));
        system.setSeed(4);
        system.start();
        system.advance(0.20);
        QVERIFY(system.totalCount() > 0);
        system.stop();
        QVERIFY(!system.running());
        QCOMPARE(system.totalCount(), 0);
        system.advance(1.0);
        QVERIFY(!system.rightLaunched());
    }

    void repeatedStartDoesNotAccumulate()
    {
        ConfettiSystem system;
        system.setViewport(QSizeF(1280, 800));
        system.setSeed(11);
        system.start();
        system.advance(0.10);
        system.start();
        QCOMPARE(system.totalCount(), 140);
        QCOMPARE(system.spawnedLeft(), 140);
        QCOMPARE(system.spawnedRight(), 0);
    }

    void smallViewportIsSafe()
    {
        ConfettiSystem system;
        system.setViewport(QSizeF(320, 240));
        system.setSeed(5);
        system.start();
        for (int i = 0; i < 300; ++i) {
            system.advance(1.0 / 60.0);
            for (const ConfettiParticle &p : system.particles())
                QVERIFY(finiteParticle(p));
        }
        QVERIFY(system.totalCount() <= ConfettiSystem::kMaxParticles);
    }

    void resizeDoesNotProduceInvalidCoordinates()
    {
        ConfettiSystem system;
        system.setViewport(QSizeF(1280, 800));
        system.setSeed(15);
        system.start();
        system.advance(0.6);
        system.setViewport(QSizeF(640, 400));
        system.advance(0.5);
        for (const ConfettiParticle &p : system.particles())
            QVERIFY(finiteParticle(p));
    }

    void frameSteppingAndColorsAreStable()
    {        ConfettiSystem a;
        a.setViewport(QSizeF(1280, 800));
        a.setSeed(2026);
        a.start();
        ConfettiSystem b;
        b.setViewport(QSizeF(1280, 800));
        b.setSeed(2026);
        b.start();

        for (int i = 0; i < 240; ++i)
            a.advance(1.0 / 120.0);
        for (int i = 0; i < 120; ++i)
            b.advance(1.0 / 60.0);

        QVERIFY(a.running());
        QVERIFY(b.running());
        QVERIFY(a.activeCount() > 0);
        QVERIFY(b.activeCount() > 0);
        QVERIFY(std::abs(a.activeCount() - b.activeCount()) < 8);
        for (const ConfettiParticle &p : a.particles()) {
            QVERIFY(finiteParticle(p));
            QVERIFY(p.width >= 1.0f);
            QVERIFY(p.height >= 2.0f);
            QVERIFY(p.height / p.width >= 1.5f);
        }
        QSet<QRgb> colors;
        for (const ConfettiParticle &p : a.particles())
            colors.insert(p.color);
        QVERIFY(colors.size() >= 5);
    }

    void simulationBudgetIsSmall()
    {
        ConfettiSystem system;
        system.setViewport(QSizeF(1280, 800));
        system.setSeed(99);
        system.start();
        QElapsedTimer timer;
        timer.start();
        const int frames = 600;
        for (int i = 0; i < frames; ++i)
            system.advance(1.0 / 60.0);
        const double ms = timer.nsecsElapsed() / 1e6 / frames;
        qInfo("confetti simulation: %.3f ms/frame, %d particles",
              ms, system.totalCount());
        QVERIFY2(ms < 4.0, "CPU simulation is unexpectedly expensive");
    }
};

QTEST_GUILESS_MAIN(ConfettiSystemTest)
#include "tst_confetti.moc"
