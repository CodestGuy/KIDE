import QtQuick
import KIDE 1.0

// KIDE single-letter startup splash: native Qt Quick Canvas + NumberAnimation.
// K artwork matches the supplied black/white outline icon; no KIDE wordmark.
// Use this Item as an overlay in the existing main window.
//
// Deep-sea variant: the field is an abyssal darkness with drifting
// bioluminescent motes, the scanning blade is a cold teal beam, and the K
// settles into a breathing cyan-white glow.  Timing and the leftward handoff
// to the login view are unchanged.
Item {
    id: splash
    property bool autoStart: true
    property bool readyToDismiss: false // Bind this to KIDE's real UI-ready flag.
    property int scanDuration: 1350
    property real scanProgress: 0
    property bool introComplete: false
    // Scene-graph-only transform used by KideStartupOverlay.  It never
    // recreates or repaints the Canvas while moving the completed K.
    property real logoOffsetX: 0
    property real logoOffsetY: 0
    property real logoScale: 1
    // Ambient login background; deliberately below logoStage so the real K
    // remains the topmost visual element.
    property bool particleNetworkActive: false
    property real particleNetworkOpacity: 0
    signal introFinished()
    signal finished()

    visible: true
    opacity: 1.0
    focus: true
    readonly property real logoSize: Math.min(width * 0.78, height * 1.30, 700)

    // 0 while scanning, then eases to 1 when the K is fully lit: drives the
    // bloom and the breathing pulse.
    property real lit: 0
    property real breath: 0

    function start() {
        intro.stop()
        dismiss.stop()
        introComplete = false
        scanProgress = 0
        lit = 0
        breath = 0
        motes.resetMotes()
        opacity = 1
        visible = true
        intro.start()
    }

    function requestDismiss() {
        if (introComplete && readyToDismiss && !dismiss.running)
            dismiss.start()
    }

    function dismissNow() {
        if (!dismiss.running)
            dismiss.start()
    }

    // Public hover bridge used by the overlay layer above KideLoginView.  It
    // lets the cursor interact with particles even when the visible cursor is
    // over the K artwork, without adding a mouse area that could capture clicks.
    function setParticleHover(x, y) {
        particleNetwork.setExternalHover(x, y)
    }

    function clearParticleHover() {
        particleNetwork.clearMouse()
    }

    onReadyToDismissChanged: requestDismiss()
    Component.onCompleted: { if (autoStart) start() }

    // ---------------------------------------------------------------- field
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#04070C" }
            GradientStop { position: 0.55; color: "#05090F" }
            GradientStop { position: 1.0; color: "#04070C" }
        }
    }

    // Dim abyssal glow that grows as the K approaches full illumination.
    Rectangle {
        anchors.fill: parent
        opacity: 0.35 + 0.35 * splash.lit
        gradient: Gradient {
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop { position: 1.0; color: Qt.rgba(0.06, 0.35, 0.42, 0.20) }
        }
    }

    // Slow Brownian motes: each speck has its own position and velocity, and
    // its velocity is nudged by a small random acceleration on every tick.
    // Unlike the old phase-driven y offset, this gives independent, wandering
    // paths instead of a uniform upward slide.
    Canvas {
        id: motes
        anchors.fill: parent
        opacity: 0.55 + 0.45 * splash.lit
        property var particles: []
        property real lastUpdateMs: 0
        readonly property int particleCount: 44
        readonly property real maxSpeed: 34

        function seedMotes() {
            if (width <= 0 || height <= 0)
                return
            const list = []
            for (let i = 0; i < particleCount; ++i) {
                const angle = Math.random() * Math.PI * 2
                const speed = 9 + Math.random() * 21
                list.push({
                    x: Math.random() * width,
                    y: Math.random() * height,
                    vx: Math.cos(angle) * speed,
                    vy: Math.sin(angle) * speed,
                    r: 0.7 + Math.random() * 1.6,
                    a: 0.10 + Math.random() * 0.32,
                    phase: Math.random() * Math.PI * 2
                })
            }
            particles = list
            lastUpdateMs = 0
            requestPaint()
        }

        function resetMotes() {
            particles = []
            seedMotes()
        }

        function advance(nowMs) {
            if (!particles.length) {
                seedMotes()
                lastUpdateMs = nowMs
                return
            }
            if (lastUpdateMs <= 0)
                lastUpdateMs = nowMs
            let dt = (nowMs - lastUpdateMs) / 1000
            lastUpdateMs = nowMs
            dt = Math.max(0.001, Math.min(0.06, dt))

            const margin = 12
            const list = particles
            for (let i = 0; i < list.length; ++i) {
                const p = list[i]
                // Ornstein-Uhlenbeck-style jitter: persistent velocity plus a
                // gentle random push, damped so the speck never darts.
                p.vx += (Math.random() - 0.5) * 22 * dt
                p.vy += (Math.random() - 0.5) * 22 * dt
                p.vx *= 0.994
                p.vy *= 0.994

                let speed = Math.sqrt(p.vx * p.vx + p.vy * p.vy)
                if (speed < 4) {
                    const scale = 4 / Math.max(speed, 0.001)
                    p.vx *= scale
                    p.vy *= scale
                    speed = 4
                } else if (speed > maxSpeed) {
                    const scale = maxSpeed / speed
                    p.vx *= scale
                    p.vy *= scale
                }

                p.x += p.vx * dt
                p.y += p.vy * dt

                // Soft reflection keeps every speck inside the visible field.
                if (p.x < margin) {
                    p.x = margin
                    p.vx = Math.abs(p.vx) * 0.8
                } else if (p.x > width - margin) {
                    p.x = width - margin
                    p.vx = -Math.abs(p.vx) * 0.8
                }
                if (p.y < margin) {
                    p.y = margin
                    p.vy = Math.abs(p.vy) * 0.8
                } else if (p.y > height - margin) {
                    p.y = height - margin
                    p.vy = -Math.abs(p.vy) * 0.8
                }
            }
            requestPaint()
        }

        onWidthChanged: seedMotes()
        onHeightChanged: seedMotes()
        Component.onCompleted: seedMotes()

        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            if (width <= 0 || height <= 0)
                return
            const list = particles
            for (let i = 0; i < list.length; ++i) {
                const p = list[i]
                const twinkle = 0.88 + 0.12 * Math.sin(p.phase + lastUpdateMs / 2600)
                const a = p.a * twinkle
                const g = ctx.createRadialGradient(p.x, p.y, 0, p.x, p.y, p.r * 5)
                g.addColorStop(0.0, "rgba(159,233,223," + (a * 0.55).toFixed(3) + ")")
                g.addColorStop(1.0, "rgba(159,233,223,0)")
                ctx.fillStyle = g
                ctx.beginPath()
                ctx.arc(p.x, p.y, p.r * 5, 0, Math.PI * 2)
                ctx.fill()

                ctx.beginPath()
                ctx.arc(p.x, p.y, p.r, 0, Math.PI * 2)
                ctx.fillStyle = "rgba(220,255,250," + a.toFixed(3) + ")"
                ctx.fill()
            }
        }
    }

    // Move at 30fps while the K is being introduced.  The brownian update is
    // cheap (44 specks), and it stops once the intro settles to avoid keeping
    // a full-window Canvas repainting behind the login view.
    Timer {
        interval: 33
        repeat: true
        running: splash.visible && !splash.introComplete
        onTriggered: motes.advance(Date.now())
    }

    KideParticleNetwork {
        id: particleNetwork
        x: 0
        y: 0
        width: splash.width * 0.40
        height: splash.height
        visible: splash.particleNetworkOpacity > 0.001
        active: splash.particleNetworkActive
        opacity: splash.particleNetworkOpacity
    }

    Item {
        id: logoStage
        width: splash.logoSize
        height: width
        x: (splash.width - width) / 2 + splash.logoOffsetX
        y: (splash.height - height) / 2 + splash.logoOffsetY
        scale: splash.logoScale
        transformOrigin: Item.Center
        clip: false

        // Two concentric, centred bloom layers.  Keep the second scale small
        // so it adds depth instead of reading as an offset rectangular ghost.
        Item {
            anchors.fill: parent
            opacity: (0.30 + 0.55 * splash.lit) * (0.92 + 0.08 * splash.breath)

            Image {
                anchors.fill: parent
                source: "assets/k_glow.png"
                fillMode: Image.PreserveAspectFit
                smooth: true
                mipmap: true
                opacity: 0.32
            }

            Image {
                anchors.fill: parent
                source: "assets/k_glow.png"
                fillMode: Image.PreserveAspectFit
                smooth: true
                mipmap: true
                opacity: 0.18
                scale: 1.08
                transformOrigin: Item.Center
            }
        }

        // Resting outline before the scan reaches the stroke.
        Image {
            anchors.fill: parent
            source: "assets/k_outline.png"
            fillMode: Image.PreserveAspectFit
            smooth: true
            mipmap: true
            opacity: 0.10 + 0.06 * splash.lit
        }

        // Lit body of the K.  Use a QML Image clipped by the scan edge instead
        // of rasterising the mask through Canvas: the scene-graph texture
        // filter keeps the anti-aliased edge smooth when the K is scaled.
        Item {
            id: litKClip
            width: logoStage.width * Math.max(0, Math.min(1, splash.scanProgress))
            height: logoStage.height
            clip: true

            Image {
                width: logoStage.width
                height: logoStage.height
                source: "assets/k_outline.png"
                fillMode: Image.PreserveAspectFit
                smooth: true
                mipmap: true
            }
        }

        // Travelling cold-cyan blade / halo riding the contour.
        KideMaskedSweep {
            anchors.fill: parent
            maskSource: Qt.resolvedUrl("assets/k_glow.png")
            progress: splash.scanProgress
            glow: true
            opacity: 0.85
            coreColor: "#A8F4FF"
            haloColor: Theme.abyssGlowCyan
        }
    }

    // 0.18s quiet lead-in; 1.35s sweep; 0.45s hold; then optional 0.30s exit.
    SequentialAnimation {
        id: intro
        PauseAnimation { duration: 180 }
        NumberAnimation {
            target: splash
            property: "scanProgress"
            from: 0
            to: 1
            duration: splash.scanDuration
            easing.type: Easing.InOutCubic
        }
        ParallelAnimation {
            // The blade leaves the K fully lit.
            NumberAnimation {
                target: splash
                property: "lit"
                from: 0
                to: 1
                duration: 380
                easing.type: Easing.OutCubic
            }
            PauseAnimation { duration: 450 }
        }
        ScriptAction {
            script: {
                splash.introComplete = true
                splash.introFinished()
                splash.requestDismiss()
            }
        }
    }

    // Breathing pulse of the finished mark, starts once it is fully lit.
    NumberAnimation {
        target: splash
        property: "breath"
        from: 0
        to: 1
        duration: 1600
        loops: Animation.Infinite
        easing.type: Easing.InOutSine
        running: splash.introComplete && splash.visible
    }

    SequentialAnimation {
        id: dismiss
        NumberAnimation {
            target: splash
            property: "opacity"
            from: 1
            to: 0
            duration: 500
            easing.type: Easing.InOutQuad
        }
        ScriptAction {
            script: {
                splash.visible = false
                splash.finished()
            }
        }
    }
}
