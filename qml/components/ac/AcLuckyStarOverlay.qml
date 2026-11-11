import QtQuick
import QtQuick.Controls
import KIDE 1.0

// Temporary AC celebration layer.  It never touches editor/document state.
Item {
    id: root

    property int difficulty: -1
    property string state: "idle" // idle | flash | star | waiting | closing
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

    function start(value) {
        if (state !== "idle")
            return
        difficulty = value
        star.source = spriteFor(value)
        star.opacity = 0
        star.scale = 0.10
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
        state = "idle"
        dismissed()
    }

    Rectangle {
        id: whiteFill
        anchors.fill: parent
        color: "#FFFFFF"
        opacity: 0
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
        opacity: 0
        scale: 0.10
        source: "assets/star_gray.png"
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

    SequentialAnimation {
        id: starAnim
        ParallelAnimation {
            NumberAnimation {
                target: star
                property: "opacity"
                from: 0; to: 1
                duration: 260
                easing.type: Easing.OutCubic
            }
            NumberAnimation {
                target: star
                property: "scale"
                from: 0.10; to: 1.045
                duration: 620
                easing.type: Easing.OutCubic
            }
        }
        NumberAnimation {
            target: star
            property: "scale"
            from: 1.045; to: 1.0
            duration: 190
            easing.type: Easing.InOutQuad
        }
        onFinished: state = "waiting"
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
            glow.opacity = 0
            whiteFill.opacity = 0
            star.opacity = 0
        }
    }
}
