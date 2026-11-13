import QtQuick
import QtQuick.Controls
import KIDE 1.0
import KIDE.Backend 1.0
import KIDE.Effects 1.0

// Temporary AC celebration layer.  It never touches editor/document state.
Item {
    id: root

    property int difficulty: -1
    property string state: "idle" // idle | flash | star | waiting | closing
    property real entranceAngle: 0
    property string fallbackSource: ""
    readonly property bool active: state !== "idle"
    readonly property int starSize: Math.round(Math.max(280, Math.min(460,
                                       Math.min(width, height) * 0.42)))
    signal dismissed()

    visible: active
    z: 30000
    focus: active

    function spriteFor(value) {
        switch (value) {
        case 1: return "assets/star_red.png"
        case 2: return "assets/star_orange.png"
        case 3: return "assets/star_yellow.png"
        case 4: return "assets/star_green.png"
        case 5: return "assets/star_teal.png"
        case 6: return "assets/star_blue.png"
        case 7: return "assets/star_purple.png"
        case 8: return "assets/star_black.png"
        default: return "assets/star_gray.png"
        }
    }

    function sourceFor(value) {
        // The manager returns a file URL when the external library has a
        // matching difficulty colour.  It returns empty for an absent/empty
        // folder, in which case the old QRC texture remains the safe fallback.
        const selected = AcStarAssets.nextStar(value)
        return selected.length > 0 ? selected : spriteFor(value)
    }

    function start(value) {
        if (state !== "idle")
            return
        difficulty = value
        fallbackSource = spriteFor(value)
        confetti.stop()
        // Randomness happens exactly once per reward, before the flash.  The
        // same source is kept through rotation, growth, hold and dismissal.
        star.source = sourceFor(value)
        star.opacity = 0
        star.scale = 0.12
        entranceAngle = -330
        whiteFill.opacity = 0
        glow.opacity = 0
        glow.scale = 0.10
        state = "flash"
        flashAnim.restart()
    }

    function dismiss() {
        if (state !== "waiting")
            return
        state = "closing"
        flashAnim.stop()
        starAnim.stop()
        confetti.stop()
        state = "idle"
        dismissed()
    }

    Rectangle {
        id: whiteFill
        anchors.fill: parent
        color: "#FFFFFF"
        opacity: 0
    }

    // The confetti is a single batched Scene Graph item.  It sits above the
    // white reward surface but below the glow/star, and has no input handlers.
    ConfettiField {
        id: confetti
        anchors.fill: parent
    }

    Image {
        id: glow
        width: Math.max(root.width, root.height) * 1.15
        height: width
        x: (root.width - width) / 2
        y: (root.height - height) / 2
        transformOrigin: Item.Center
        source: "assets/white_flash.png"
        smooth: true
        opacity: 0
        scale: 0.10
    }

    Image {
        id: star
        width: root.starSize
        height: root.starSize
        x: (root.width - width) / 2
        y: (root.height - height) / 2
        transformOrigin: Item.Center
        smooth: true
        asynchronous: true
        opacity: 0
        scale: 0.12
        rotation: root.entranceAngle
        source: "assets/star_gray.png"

        onStatusChanged: {
            // A corrupt/removed library file must not leave the reward blank.
            // Only fall back while the white flash is still covering the scene;
            // an already-visible star never changes texture mid-animation.
            if (status === Image.Error && root.state === "flash"
                    && root.fallbackSource.length > 0
                    && source !== root.fallbackSource) {
                source = root.fallbackSource
            }
        }
    }

    ParallelAnimation {
        id: flashAnim
        NumberAnimation {
            target: glow
            property: "opacity"
            from: 0; to: 1
            duration: 180
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: glow
            property: "scale"
            from: 0.03; to: 1.35
            duration: 500
            easing.type: Easing.OutCubic
        }
        SequentialAnimation {
            PauseAnimation { duration: 300 }
            NumberAnimation {
                target: whiteFill
                property: "opacity"
                from: 0; to: 1
                duration: 200
                easing.type: Easing.OutCubic
            }
        }
        onFinished: {
            glow.opacity = 0
            state = "star"
            starAnim.restart()
        }
    }

    ParallelAnimation {
        id: starAnim
        // Deliberately animate a numeric proxy.  Item.rotation alone must not
        // normalize -330 to 30 or shorten the intended 330-degree entrance.
        NumberAnimation {
            target: root
            property: "entranceAngle"
            from: -330; to: 0
            duration: 860
            easing.type: Easing.OutQuart
        }
        NumberAnimation {
            target: star
            property: "opacity"
            from: 0; to: 1
            duration: 220
            easing.type: Easing.OutCubic
        }
        SequentialAnimation {
            NumberAnimation {
                target: star
                property: "scale"
                from: 0.12; to: 1.05
                duration: 700
                easing.type: Easing.OutCubic
            }
            NumberAnimation {
                target: star
                property: "scale"
                from: 1.05; to: 1.0
                duration: 160
                easing.type: Easing.InOutQuad
            }
        }
        onFinished: {
            entranceAngle = 0
            star.scale = 1.0
            star.opacity = 1.0
            state = "waiting"
            // Natural completion only.  stop()/dismiss() never reaches this.
            confetti.startCelebration()
        }
    }

    MouseArea {
        anchors.fill: parent
        enabled: root.state !== "idle"
        acceptedButtons: Qt.AllButtons
        preventStealing: true
        propagateComposedEvents: false
        onPressed: function(mouse) {
            // The event is consumed for the whole animation.  Only a fresh
            // press after the star has fully appeared dismisses the reward.
            mouse.accepted = true
            if (root.state === "waiting")
                root.dismiss()
        }
        onReleased: function(mouse) { mouse.accepted = true }
        onWheel: function(wheel) { wheel.accepted = true }
    }

    Shortcut {
        sequence: "Esc"
        enabled: root.state === "waiting"
        onActivated: root.dismiss()
    }

    onStateChanged: {
        if (state === "idle") {
            confetti.stop()
            glow.opacity = 0
            whiteFill.opacity = 0
            star.opacity = 0
        }
    }
}
