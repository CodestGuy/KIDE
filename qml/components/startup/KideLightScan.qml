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
        motes.phase = 0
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

    // Drifting bioluminescent motes.  Purely decorative; they stay dim so the
    // K remains the focus.  A single phase value re-seeds the field slowly, so
    // the specks appear to float rather than jump.
    Canvas {
        id: motes
        anchors.fill: parent
        opacity: 0.55 + 0.45 * splash.lit
        property real phase: 0
        onPhaseChanged: requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const w = width, h = height
            if (w <= 0 || h <= 0)
                return
            let seed = 11
            function rand() {
                seed = (seed * 16807) % 2147483647
                return seed / 2147483647
            }
            const drift = motes.phase * 6
            for (let i = 0; i < 42; ++i) {
                const x = rand() * w
                // Slow upward drift with wraparound, like suspended plankton.
                const y = (rand() * h - drift) % h
                const wy = y < 0 ? y + h : y
                const r = 0.7 + rand() * 1.6
                const a = 0.10 + rand() * 0.32
                // Soft halo, then a crisp core.
                const g = ctx.createRadialGradient(x, wy, 0, x, wy, r * 5)
                g.addColorStop(0.0, "rgba(159,233,223," + (a * 0.55).toFixed(3) + ")")
                g.addColorStop(1.0, "rgba(159,233,223,0)")
                ctx.fillStyle = g
                ctx.beginPath()
                ctx.arc(x, wy, r * 5, 0, Math.PI * 2)
                ctx.fill()

                ctx.beginPath()
                ctx.arc(x, wy, r, 0, Math.PI * 2)
                ctx.fillStyle = "rgba(220,255,250," + a.toFixed(3) + ")"
                ctx.fill()
            }
        }
    }

    // Move at 30fps while the K is being introduced; stop once the scan has
    // settled so the login screen does not keep repainting a full-window Canvas.
    Timer {
        interval: 33
        repeat: true
        running: splash.visible && !splash.introComplete
        onTriggered: motes.phase += 0.037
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
