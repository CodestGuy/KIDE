import QtQuick
import QtQuick.Controls
import KIDE 1.0
import KIDE.Backend 1.0
import KIDE.Effects 1.0

// AC celebration layer.  The lucky-star and ACCEPTED presentations are
// intentionally independent siblings; they share only the flash, cannons,
// left movement fraction, settlement column, dismissal and corner mask.
Item {
    id: root

    property int difficulty: -1
    property string state: "idle" // idle | flash | star | waiting | closing
    property string rewardKind: "star" // star | accepted | pending
    property string awardOutcome: "unconfirmed" // new | repeat | unconfirmed
    property string announcementKind: "none" // none | plain | special
    property bool announcementShown: false
    property real announcementOffset: 12
    property real entranceAngle: 0
    property string fallbackSource: ""
    readonly property bool active: state !== "idle"
    readonly property int starSize: Math.round(Math.max(280, Math.min(460,
                                       Math.min(width, height) * 0.42)))
    property real starCenterFraction: 0.50
    readonly property real subjectHalfWidth:
        rewardKind === "accepted" ? acceptedWord.implicitWidth / 2 : starSize / 2
    readonly property real dividerFinalHeight: Math.max(210,
                                                        Math.min(280, height * 0.34))
    readonly property real dividerX: {
        const preferred = Math.max(width * 0.56,
                                   width * starCenterFraction
                                   + subjectHalfWidth + 48)
        return Math.max(0, Math.min(width - 250, preferred))
    }
    readonly property real statsX: dividerX + 38
    readonly property real statsWidth: Math.max(180, width - statsX - 36)
    readonly property real statsY: height * 0.5 - 99
    property bool settlementStarted: false
    property bool settlementStatsVisible: false
    property bool awaitingAwardSkin: false
    property bool awaitingSkinImage: false
    property bool flashFinished: false
    property bool fpsProbeEnabled: false
    property int fpsProbeFrames: 0
    property real fpsProbeTotalMs: 0
    property real fpsProbeMaxMs: 0
    signal dismissed()

    visible: active
    z: 30000
    focus: active

    function spriteFor(value) {
        return AcStarAssets.plainStar(value)
    }

    function sourceFor(value) {
        // One decision per reward, made only for the demo/preview path.  Real
        // cloud AC rewards receive their source from the server confirmation.
        const selected = AcStarAssets.selectStar(value)
        return selected.length > 0 ? selected : spriteFor(value)
    }

    function resetSubject() {
        entranceAngle = -330
        star.opacity = 0
        star.scale = 0.12
        acceptedWord.opacity = 0
        acceptedWord.scale = 0.15
    }

    function resetAnnouncementVisual() {
        announcementAnim.stop()
        announcementShown = false
        announcementOffset = 12
        rewardAnnouncement.opacity = 0
        rewardAnnouncement.scale = 0.965
    }

    function revealAnnouncement() {
        if (announcementKind === "none" || announcementShown
                || state !== "waiting")
            return
        announcementShown = true
        announcementOffset = 12
        rewardAnnouncement.opacity = 0
        rewardAnnouncement.scale = 0.965
        announcementAnim.restart()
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
        dividerLayer.opacity = 1
        statsColumn.opacity = 0
        confetti.opacity = 1
    }

    function beginFlash() {
        awardTimeout.stop()
        skinReadyTimeout.stop()
        awaitingSkinImage = false
        fpsProbeFrames = 0
        fpsProbeTotalMs = 0
        fpsProbeMaxMs = 0
        resetSettlement()
        resetSubject()
        resetAnnouncementVisual()
        confetti.stop()
        confetti.opacity = 1
        whiteBase.visible = true
        whiteBase.opacity = 0
        whiteFill.visible = false
        whiteFill.opacity = 1
        whiteFill.progress = 0
        glow.opacity = 0
        glow.scale = 0.10
        flashFinished = false
        // Keep the image in the render list at a visually invisible alpha so
        // the texture is uploaded before the star rotation begins.
        if (rewardKind !== "accepted")
            star.opacity = 0.001
        state = "flash"
        flashAnim.restart()
    }

    // Demo/preview-only path.  This is the only remaining local 80/20 roll.
    function start(value, sourceOverride, announcement) {
        if (state !== "idle")
            return
        difficulty = value
        fallbackSource = spriteFor(value)
        rewardKind = "star"
        awardOutcome = "new"
        announcementKind = (announcement === "plain" || announcement === "special")
                           ? announcement : "none"
        awaitingAwardSkin = false
        star.source = (sourceOverride && sourceOverride.length > 0)
                      ? sourceOverride : sourceFor(value)
        beginFlash()
    }

    // Real AC path: white flash first, then the server-confirmed presentation.
    function startPending(value) {
        if (state !== "idle")
            return
        difficulty = value
        fallbackSource = spriteFor(value)
        rewardKind = "pending"
        awardOutcome = "unconfirmed"
        announcementKind = "none"
        awaitingAwardSkin = true
        star.source = fallbackSource
        beginFlash()
        awardTimeout.start()
    }

    function startAccepted(value, outcome) {
        if (state !== "idle")
            return
        difficulty = value
        fallbackSource = spriteFor(value)
        rewardKind = "accepted"
        awardOutcome = outcome.length > 0 ? outcome : "unconfirmed"
        announcementKind = "none"
        awaitingAwardSkin = false
        beginFlash()
    }

    // Test-only static frame for the corner mask.
    function previewExitProgress(value) {
        if (state !== "idle")
            return
        difficulty = 3
        rewardKind = "accepted"
        awardOutcome = "unconfirmed"
        announcementKind = "none"
        awaitingAwardSkin = false
        resetSettlement()
        resetSubject()
        resetAnnouncementVisual()
        confetti.stop()
        whiteBase.visible = false
        whiteBase.opacity = 0
        whiteFill.visible = true
        whiteFill.opacity = 1
        whiteFill.progress = Math.max(0, Math.min(1, value))
        acceptedWord.opacity = 1
        acceptedWord.scale = 1
        settlementStarted = true
        statsColumn.opacity = 1
        dividerUpper.height = dividerFinalHeight / 2
        dividerLower.height = dividerFinalHeight / 2
        state = "waiting"
    }

    function startSettlement() {
        if (settlementStarted || state !== "waiting" || !active)
            return
        settlementStarted = true
        starMoveAnim.restart()
        dividerStartTimer.start()
    }

    function startStar() {
        if (state !== "flash")
            return
        awaitingSkinImage = false
        skinReadyTimeout.stop()
        state = "star"
        starAnim.restart()
    }

    function beginAcceptedAnimation() {
        if (state !== "flash")
            return
        awaitingSkinImage = false
        skinReadyTimeout.stop()
        state = "star"
        acceptedAnim.restart()
    }

    function startSubject() {
        if (state !== "flash")
            return
        if (rewardKind === "star") {
            if (star.status !== Image.Ready) {
                if (star.status === Image.Error && fallbackSource.length > 0
                        && star.source !== fallbackSource) {
                    star.source = fallbackSource
                }
                awaitingSkinImage = true
                skinReadyTimeout.start()
                return
            }
            startStar()
        } else if (rewardKind === "accepted") {
            beginAcceptedAnimation()
        } else {
            applyAwardSkin("", "accepted", "unconfirmed")
        }
    }

    function startStarWhenReady() {
        if (!awaitingSkinImage || !flashFinished || state !== "flash")
            return
        if (star.status === Image.Ready) {
            startStar()
        } else if (star.status === Image.Error && fallbackSource.length > 0
                   && star.source !== fallbackSource) {
            star.source = fallbackSource
        }
    }

    function applyAwardSkin(source, mode, outcome, skinKind) {
        if (state !== "flash")
            return
        rewardKind = mode
        awardOutcome = outcome
        announcementKind = (mode === "star" && outcome === "new"
                            && (skinKind === "plain" || skinKind === "special"))
                           ? skinKind : "none"
        resetAnnouncementVisual()
        if (mode === "star") {
            if (source.length > 0)
                star.source = source
            star.opacity = 0.001
            acceptedWord.opacity = 0
            awaitingSkinImage = true
        } else {
            star.opacity = 0
            acceptedWord.opacity = 0
            acceptedWord.scale = 0.15
            awaitingSkinImage = false
            skinReadyTimeout.stop()
        }
        awaitingAwardSkin = false
        awardTimeout.stop()
        if (flashFinished)
            startSubject()
    }

    function dismiss() {
        if (state !== "waiting")
            return
        state = "closing"
        settlementDelayTimer.stop()
        dividerStartTimer.stop()
        statsDelayTimer.stop()
        starMoveAnim.stop()
        dividerGrowAnim.stop()
        statsRevealAnim.stop()
        starAnim.stop()
        acceptedAnim.stop()
        announcementAnim.stop()
        skinReadyTimeout.stop()
        awaitingSkinImage = false
        confetti.stopEmission()
        // The normal reward uses a cheap solid Rectangle.  Only Closing uses
        // the corner ShaderEffect.  Both are full white at this instant, so
        // switching layers cannot produce a visible flash.
        whiteBase.visible = false
        whiteBase.opacity = 0
        whiteFill.visible = true
        whiteFill.opacity = 1
        whiteFill.progress = 0
        exitAnim.restart()
    }

    // Fixed white layer used during flash, growth, cannons, and settlement.
    Rectangle {
        id: whiteBase
        anchors.fill: parent
        color: "#FFFFFF"
        opacity: 0
        visible: root.state !== "idle"
    }

    // Four-corner exit layer, hidden until Closing.
    ShaderEffect {
        id: whiteFill
        anchors.fill: parent
        opacity: 1
        visible: false
        property vector2d itemSize: Qt.vector2d(width, height)
        property real progress: 0
        property real feather: 24
        fragmentShader: "qrc:/kstars/corner_dismiss.frag.qsb"

        onStatusChanged: {
            if (status === ShaderEffect.Error)
                console.error("corner dismiss shader failed to load")
        }
    }

    ConfettiField {
        id: confetti
        anchors.fill: parent
        opacity: 1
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

    // ---------------------------------------------------------------------
    // Lucky-star presentation.  This is the original star animation, kept
    // independent of the ACCEPTED text and its animation.
    // ---------------------------------------------------------------------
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
            if (root.awaitingSkinImage)
                root.startStarWhenReady()
            if (status === Image.Error && root.state === "flash"
                    && root.fallbackSource.length > 0
                    && source !== root.fallbackSource) {
                source = root.fallbackSource
            }
        }
    }

    // ---------------------------------------------------------------------
    // Repeated-AC presentation.  Sibling of the star, never a parent/child.
    // ---------------------------------------------------------------------
    Text {
        id: acceptedWord
        x: root.width * root.starCenterFraction - width / 2
        y: (root.height - height) / 2
        width: implicitWidth
        height: implicitHeight
        text: "ACCEPTED"
        color: "#52C41A"
        font.family: "Segoe UI"
        font.pixelSize: Math.round(Math.max(58, Math.min(92, root.width * 0.045)))
        font.weight: Font.Bold
        font.letterSpacing: 2.2
        smooth: true
        opacity: 0
        scale: 0.15
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }

    // Two joined halves, fading at both outer ends.
    Item {
        id: dividerLayer
        visible: root.settlementStarted
        opacity: 1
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

    // One quiet line, horizontally centred in the client area.  It is a
    // sibling of the settlement content and does not participate in subject
    // layout.  The highlighted phrase comes from the official skin kind.
    Text {
        id: rewardAnnouncement
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.height * 0.17 - height / 2 + root.announcementOffset
        width: implicitWidth
        height: implicitHeight
        text: root.announcementKind === "special"
              ? "你找到了一个<font color=\"#B18438\">独特K星</font>！"
              : "你找到了一颗<font color=\"#29865F\">新的K星</font>！"
        textFormat: Text.StyledText
        wrapMode: Text.NoWrap
        color: "#304052"
        font.family: "Microsoft YaHei UI"
        font.pixelSize: Math.round(Math.max(23, Math.min(30,
                                                      root.width * 0.0175)))
        font.weight: Font.DemiBold
        font.letterSpacing: 0.4
        smooth: true
        opacity: 0
        scale: 0.965
        visible: root.announcementKind !== "none"
    }

    ParallelAnimation {
        id: announcementAnim
        NumberAnimation {
            target: rewardAnnouncement
            property: "opacity"
            from: 0
            to: 1
            duration: 300
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: root
            property: "announcementOffset"
            from: 12
            to: 0
            duration: 460
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: rewardAnnouncement
            property: "scale"
            from: 0.965
            to: 1.0
            duration: 460
            easing.type: Easing.OutCubic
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
            root.revealAnnouncement()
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
                target: whiteBase
                property: "opacity"
                from: 0; to: 1
                duration: 200
                easing.type: Easing.OutCubic
            }
        }
        onFinished: {
            glow.opacity = 0
            flashFinished = true
            if (!awaitingAwardSkin)
                startSubject()
        }
    }

    Timer {
        id: awardTimeout
        interval: 2600
        repeat: false
        onTriggered: {
            if (root.awaitingAwardSkin)
                root.applyAwardSkin("", "accepted", "unconfirmed")
        }
    }

    Timer {
        id: skinReadyTimeout
        interval: 2000
        repeat: false
        onTriggered: {
            if (!root.awaitingSkinImage || root.state !== "flash")
                return
            if (root.fallbackSource.length > 0
                    && root.star.source !== root.fallbackSource)
                root.star.source = root.fallbackSource
            root.awaitingSkinImage = false
            root.startStar()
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
            confetti.startCelebration()
        }
    }

    SequentialAnimation {
        id: acceptedAnim
        ParallelAnimation {
            NumberAnimation {
                target: acceptedWord
                property: "scale"
                from: 0.15; to: 1.055
                duration: 470
                easing.type: Easing.OutCubic
            }
            NumberAnimation {
                target: acceptedWord
                property: "opacity"
                from: 0; to: 1
                duration: 220
                easing.type: Easing.OutCubic
            }
        }
        NumberAnimation {
            target: acceptedWord
            property: "scale"
            from: 1.055; to: 1.0
            duration: 150
            easing.type: Easing.InOutQuad
        }
        onFinished: {
            acceptedWord.scale = 1.0
            acceptedWord.opacity = 1.0
            state = "waiting"
            confetti.startCelebration()
        }
    }

    ParallelAnimation {
        id: exitAnim
        NumberAnimation {
            target: star
            property: "opacity"
            to: 0
            duration: 210
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: acceptedWord
            property: "opacity"
            to: 0
            duration: 210
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: dividerLayer
            property: "opacity"
            to: 0
            duration: 210
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: statsColumn
            property: "opacity"
            to: 0
            duration: 210
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: rewardAnnouncement
            property: "opacity"
            to: 0
            duration: 210
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: confetti
            property: "opacity"
            to: 0
            duration: 210
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            target: whiteFill
            property: "progress"
            from: 0
            to: 1
            duration: 400
            easing.type: Easing.InOutCubic
        }
        onFinished: {
            state = "idle"
            root.dismissed()
        }
    }

    MouseArea {
        anchors.fill: parent
        enabled: root.state !== "idle"
        acceptedButtons: Qt.AllButtons
        preventStealing: true
        propagateComposedEvents: false
        onPressed: function(mouse) {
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

    FrameAnimation {
        id: fpsProbe
        running: root.fpsProbeEnabled
                 && (root.state === "flash" || root.state === "star")
        onTriggered: {
            if (!running || frameTime <= 0)
                return
            const ms = frameTime * 1000.0
            root.fpsProbeFrames += 1
            root.fpsProbeTotalMs += ms
            root.fpsProbeMaxMs = Math.max(root.fpsProbeMaxMs, ms)
        }
    }

    onStateChanged: {
        if (state === "waiting" && fpsProbeEnabled && fpsProbeFrames > 0) {
            const avg = fpsProbeTotalMs / fpsProbeFrames
            console.log("AC_FPS frames=" + fpsProbeFrames
                        + " avg_ms=" + avg.toFixed(2)
                        + " max_ms=" + fpsProbeMaxMs.toFixed(2)
                        + " approx_fps=" + (1000.0 / avg).toFixed(1))
        }
        if (state === "idle") {
            resetSettlement()
            resetSubject()
            resetAnnouncementVisual()
            announcementKind = "none"
            awardTimeout.stop()
            skinReadyTimeout.stop()
            awaitingAwardSkin = false
            awaitingSkinImage = false
            flashFinished = false
            AcSettlement.clearReward()
            confetti.stop()
            confetti.opacity = 1
            glow.opacity = 0
            whiteBase.visible = false
            whiteBase.opacity = 0
            whiteFill.visible = false
            whiteFill.opacity = 1
            whiteFill.progress = 0
        }
    }
}
