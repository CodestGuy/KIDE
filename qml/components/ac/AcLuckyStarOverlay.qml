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
    // Star and stats are positioned in fractions so a resize after the reward
    // starts preserves the composition.  Only the fraction is animated; the
    // Image's scale and rotation remain the original animation's values.
    property real starCenterFraction: 0.50
    property bool settlementStarted: false
    property bool settlementStatsVisible: false
    property bool awaitingAwardSkin: false
    property bool flashFinished: false

    readonly property real dividerFinalHeight: Math.max(210,
                                                        Math.min(280, height * 0.34))
    readonly property real dividerX: {
        const preferred = Math.max(width * 0.56,
                                   width * starCenterFraction + starSize * 0.5 + 48)
        return Math.max(0, Math.min(width - 250, preferred))
    }
    readonly property real statsX: dividerX + 38
    readonly property real statsWidth: Math.max(180, width - statsX - 36)
    readonly property real statsY: height * 0.5 - 99
    signal dismissed()

    visible: active
    z: 30000
    focus: active

    function spriteFor(value) {
        return AcStarAssets.plainStar(value)
    }

    function sourceFor(value) {
        // One decision per reward, made only here in start().  The manager
        // returns a special-paper URL only when the single 20% roll wins and
        // that difficulty's folder has a usable image.  In every other case
        // the permanent QRC plain star is used without another roll.
        const selected = AcStarAssets.selectStar(value)
        return selected.length > 0 ? selected : spriteFor(value)
    }

    function resetSettlement() {
        settlementDelayTimer.stop()
        dividerStartTimer.stop()
        statsDelayTimer.stop()
        starMoveAnim.stop()
        dividerGrowAnim.stop()
        statsRevealAnim.stop()
        settlementStarted = false
        settlementStatsVisible = false
        starCenterFraction = 0.50
        dividerUpper.height = 0
        dividerLower.height = 0
        statsColumn.opacity = 0
    }

    function startSettlement() {
        if (settlementStarted || state !== "waiting" || !active)
            return
        settlementStarted = true
        starMoveAnim.restart()
        dividerStartTimer.start()
    }

    function start(value) {
        if (state !== "idle")
            return
        awaitingAwardSkin = false
        flashFinished = false
        awardTimeout.stop()
        difficulty = value
        fallbackSource = spriteFor(value)
        resetSettlement()
        confetti.stop()
        // Randomness happens exactly once per reward, before the flash.  The
        // same source is kept through rotation, growth, hold and dismissal.
        star.source = sourceFor(value)
        // The selected source is fixed for this whole reward lifecycle.  No
        // QML binding or image-status callback performs another roll.
        star.opacity = 0
        star.scale = 0.12
        entranceAngle = -330
        whiteFill.opacity = 0
        glow.opacity = 0
        glow.scale = 0.10
        state = "flash"
        flashAnim.restart()
    }

    // Real AC path: the white flash starts immediately, but the star does not
    // begin until the server-confirmed permanent skin has been resolved.
    function startPending(value) {
        if (state !== "idle")
            return
        difficulty = value
        fallbackSource = spriteFor(value)
        resetSettlement()
        confetti.stop()
        star.source = fallbackSource
        star.opacity = 0
        star.scale = 0.12
        entranceAngle = -330
        whiteFill.opacity = 0
        glow.opacity = 0
        glow.scale = 0.10
        awaitingAwardSkin = true
        flashFinished = false
        state = "flash"
        flashAnim.restart()
        awardTimeout.start()
    }

    function applyAwardSkin(source) {
        if (state !== "flash")
            return
        if (source.length > 0)
            star.source = source
        awaitingAwardSkin = false
        awardTimeout.stop()
        if (flashFinished) {
            state = "star"
            starAnim.restart()
        }
    }

    function dismiss() {
        if (state !== "waiting")
            return
        state = "closing"
        resetSettlement()
        flashAnim.stop()
        starAnim.stop()
        confetti.stop()
        AcSettlement.clearReward()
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
        onRightBurstFinished: settlementDelayTimer.start()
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
        x: root.width * root.starCenterFraction - width / 2
        y: (root.height - height) / 2
        transformOrigin: Item.Center
        smooth: true
        asynchronous: true
        opacity: 0
        scale: 0.12
        rotation: root.entranceAngle
        source: "assets/plain_gray.png"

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

    // Two joined halves, not a single full-height line.  They grow away from
    // the same centre point; the gradients fade toward the outer endpoints.
    Item {
        id: dividerLayer
        visible: root.settlementStarted
        x: root.dividerX
        y: root.height * 0.5 - root.dividerFinalHeight / 2
        width: 2
        height: root.dividerFinalHeight

        Rectangle {
            id: dividerUpper
            width: parent.width
            height: 0
            y: parent.height / 2 - height
            antialiasing: true
            gradient: Gradient {
                GradientStop { position: 0.0; color: "#0064748B" }
                GradientStop { position: 1.0; color: "#5964748B" }
            }
        }

        Rectangle {
            id: dividerLower
            width: parent.width
            height: 0
            y: parent.height / 2
            antialiasing: true
            gradient: Gradient {
                GradientStop { position: 0.0; color: "#5964748B" }
                GradientStop { position: 1.0; color: "#0064748B" }
            }
        }
    }

    Column {
        id: statsColumn
        visible: root.settlementStarted
        x: root.statsX
        y: root.statsY
        width: root.statsWidth
        spacing: 10
        opacity: 0

        AcStatRow {
            width: parent.width
            labelText: "时间："
            unitText: "ms"
            targetValue: AcSettlement.timeAvailable ? AcSettlement.timeMs : 0
            available: AcSettlement.timeAvailable
            play: root.settlementStatsVisible
            startDelay: 0
        }
        AcStatRow {
            width: parent.width
            labelText: "空间："
            unitText: "KB"
            targetValue: AcSettlement.memoryAvailable ? AcSettlement.memoryKb : 0
            available: AcSettlement.memoryAvailable
            play: root.settlementStatsVisible
            startDelay: 50
        }
        AcStatRow {
            width: parent.width
            labelText: "码长："
            unitText: "B"
            targetValue: AcSettlement.codeAvailable ? AcSettlement.codeBytes : 0
            available: AcSettlement.codeAvailable
            play: root.settlementStatsVisible
            startDelay: 100
        }
        AcStatRow {
            width: parent.width
            labelText: "重试："
            unitText: "次"
            targetValue: AcSettlement.retryCount
            available: true
            play: root.settlementStatsVisible
            startDelay: 150
        }
    }

    NumberAnimation {
        id: starMoveAnim
        target: root
        property: "starCenterFraction"
        from: 0.50
        to: 0.30
        duration: 560
        easing.type: Easing.InOutCubic
    }

    ParallelAnimation {
        id: dividerGrowAnim
        NumberAnimation {
            target: dividerUpper
            property: "height"
            from: 0
            to: root.dividerFinalHeight / 2
            duration: 320
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: dividerLower
            property: "height"
            from: 0
            to: root.dividerFinalHeight / 2
            duration: 320
            easing.type: Easing.OutCubic
        }
    }

    NumberAnimation {
        id: statsRevealAnim
        target: statsColumn
        property: "opacity"
        from: 0
        to: 1
        duration: 180
        easing.type: Easing.OutCubic
    }

    Timer {
        id: settlementDelayTimer
        interval: 180
        repeat: false
        onTriggered: root.startSettlement()
    }

    Timer {
        id: dividerStartTimer
        interval: 120
        repeat: false
        onTriggered: {
            if (!root.settlementStarted)
                return
            dividerGrowAnim.restart()
            statsDelayTimer.start()
        }
    }

    Timer {
        id: statsDelayTimer
        interval: 100
        repeat: false
        onTriggered: {
            if (!root.settlementStarted)
                return
            root.settlementStatsVisible = true
            statsRevealAnim.restart()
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
            flashFinished = true
            if (!awaitingAwardSkin) {
                state = "star"
                starAnim.restart()
            }
        }
    }

    Timer {
        id: awardTimeout
        interval: 2600
        repeat: false
        onTriggered: {
            if (root.awaitingAwardSkin)
                root.applyAwardSkin("")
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
            resetSettlement()
            awardTimeout.stop()
            awaitingAwardSkin = false
            flashFinished = false
            AcSettlement.clearReward()
            confetti.stop()
            glow.opacity = 0
            whiteFill.opacity = 0
            star.opacity = 0
        }
    }
}
