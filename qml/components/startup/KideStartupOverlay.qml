import QtQuick
import KIDE 1.0
import KIDE.Backend 1.0

// One overlay owns the whole cold-start experience: the existing K light
// scan, the completed K moving to the left, the local login form and the final
// fade to the already-created IDE.  The KideLightScan object is never recreated
// during the transition.
Item {
    id: root
    signal finished()
    signal loginPresented()

    readonly property real targetStageSize:
        Math.min(width * 0.40 * 0.62, height * 0.42, 420)
    property real transitionProgress: 0
    property real particleReveal: 0
    property bool loginStarted: false
    property bool exiting: false
    property bool authSucceeded: false

    function handleAuthSucceeded() {
        if (root.exiting || root.authSucceeded)
            return
        root.authSucceeded = true
        // This is reached only from a server-verified login/session signal.
        loginView.playSuccessWatercolor()
    }

    // Keep mouse events away from the IDE below until the overlay is gone.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onWheel: function(wheel) { wheel.accepted = true }
    }

    KideLightScan {
        id: splash
        anchors.fill: parent
        readyToDismiss: false
        logoOffsetX: -root.width * 0.30 * root.transitionProgress
        logoScale: 1 + (root.targetStageSize / splash.logoSize - 1)
                        * root.transitionProgress
        particleNetworkActive: root.loginStarted && !root.exiting
        particleNetworkOpacity: root.particleReveal
        onIntroFinished: root.maybeStartLogin()
        onFinished: root.finished()
    }

    KideLoginView {
        id: loginView
        anchors.fill: parent
        visible: false
        revealProgress: 0
        onLoginRequested: function(username, password) {
            // The controller decides success only from the server response.
            KideAccount.login(username, password)
        }
        onRegistrationRequested: function(username, email, password) {
            KideAccount.registerAccount(username, email, password)
        }
        onContinueSessionRequested: KideAccount.continueSession()
        onWatercolorFinished: root.finishLogin()
    }

    // Hover-only layer above the transparent left part of the login view.
    // It does not handle clicks or keyboard focus; it only forwards pointer
    // coordinates to the particle canvas so hovering over K works too.
    Item {
        id: particleHoverLayer
        x: 0
        y: 0
        width: root.width * 0.40
        height: root.height
        visible: root.loginStarted && !root.exiting
                 && splash.particleNetworkOpacity > 0.001
        onVisibleChanged: {
            if (!visible)
                splash.clearParticleHover()
        }

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.AllButtons
            onEntered: splash.setParticleHover(mouse.x, mouse.y)
            onPositionChanged: splash.setParticleHover(mouse.x, mouse.y)
            onExited: splash.clearParticleHover()
        }
    }

    Connections {
        target: KideAccount
        function onCredentialsLoadedChanged() {
            loginView.applyCredentials()
            root.maybeStartLogin()
        }
        function onLoginSucceeded() {
            root.handleAuthSucceeded()
        }
        function onLoginFailed(message) {
            loginView.showError(message)
        }
        function onRegistrationSucceeded(username) {
            loginView.registrationSucceeded(username)
        }
        function onRegistrationFailed(message) {
            loginView.showRegistrationError(message)
        }
    }

    NumberAnimation {
        id: logoMove
        target: root
        property: "transitionProgress"
        from: 0
        to: 1
        duration: 600
        easing.type: Easing.InOutCubic
    }

    SequentialAnimation {
        id: loginReveal
        PauseAnimation { duration: 160 }
        NumberAnimation {
            target: loginView
            property: "revealProgress"
            from: 0
            to: 1
            duration: 400
            easing.type: Easing.InOutCubic
        }
    }

    SequentialAnimation {
        id: particleRevealAnimation
        PauseAnimation { duration: 180 }
        NumberAnimation {
            target: root
            property: "particleReveal"
            from: 0
            to: 1
            duration: 500
            easing.type: Easing.InOutCubic
        }
    }

    SequentialAnimation {
        id: exitAnimation
        ParallelAnimation {
            NumberAnimation {
                target: loginView
                property: "opacity"
                from: 1
                to: 0
                duration: 500
                easing.type: Easing.InOutQuad
            }
            ScriptAction { script: splash.dismissNow() }
        }
    }

    function maybeStartLogin() {
        if (loginStarted || !splash.introComplete || !KideAccount.credentialsLoaded)
            return
        loginStarted = true
        loginView.applyCredentials()
        loginView.visible = true
        root.loginPresented()
        logoMove.start()
        loginReveal.start()
        particleRevealAnimation.start()
    }

    function finishLogin() {
        if (exiting)
            return
        exiting = true
        particleRevealAnimation.stop()
        loginView.enabled = false
        // Authentication succeeded, but the music must stay alive until the
        // watercolor animation has fully finished.  Start both the 450ms audio
        // fade and the visual exit here; the visual exit is 500ms, so the IDE
        // is revealed only after the player has stopped.
        KideLoginMusic.fadeOutAndStop()
        exitAnimation.start()
    }

    Component.onCompleted: {
        // Local QSettings/Credential Manager I/O is started while the light
        // scan is already running; the transition waits for both to be ready.
        Qt.callLater(function() {
            KideAccount.load()
            maybeStartLogin()
        })
    }
}
