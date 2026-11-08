import QtQuick

// KIDE single-letter startup splash: native Qt Quick Canvas + NumberAnimation.
// K artwork matches the supplied black/white outline icon; no KIDE wordmark.
// Use this Item as an overlay in the existing main window.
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

    function start() {
        intro.stop()
        dismiss.stop()
        introComplete = false
        scanProgress = 0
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

    Rectangle { anchors.fill: parent; color: "#000000" }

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

        // Subtle initial outline while the scan approaches from offscreen.
        Image {
            anchors.fill: parent
            source: "assets/k_outline.png"
            fillMode: Image.PreserveAspectFit
            smooth: true
            mipmap: true
            opacity: 0.14
        }

        KideMaskedSweep {
            anchors.fill: parent
            maskSource: Qt.resolvedUrl("assets/k_outline.png")
            progress: splash.scanProgress
        }

        KideMaskedSweep {
            anchors.fill: parent
            maskSource: Qt.resolvedUrl("assets/k_glow.png")
            progress: splash.scanProgress
            glow: true
            opacity: 0.64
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
        PauseAnimation { duration: 450 }
        ScriptAction {
            script: {
                splash.introComplete = true
                splash.introFinished()
                splash.requestDismiss()
            }
        }
    }

    SequentialAnimation {
        id: dismiss
        NumberAnimation {
            target: splash
            property: "opacity"
            from: 1
            to: 0
            duration: 300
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
