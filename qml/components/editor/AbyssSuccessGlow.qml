import QtQuick
import KIDE 1.0

// One-shot bioluminescent edge glow for a successful compile.  The host calls
// pulse(); four soft inner borders bloom in the abyss cyan-teal and fade,
// like a deep-sea creature flashing.  Non-interactive, purely decorative.
Item {
    id: root
    anchors.fill: parent
    z: 60

    function pulse() {
        glowAnim.restart()
    }

    property real intensity: 0
    visible: intensity > 0.001

    // Inner glow drawn as four gradient edges so the centre (the code) stays
    // readable.
    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.width: 0

        // top
        Rectangle {
            width: parent.width; height: 90
            anchors.top: parent.top
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.rgba(0.24, 0.94, 0.77, 0.42 * root.intensity) }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }
        // bottom
        Rectangle {
            width: parent.width; height: 90
            anchors.bottom: parent.bottom
            gradient: Gradient {
                GradientStop { position: 0.0; color: "transparent" }
                GradientStop { position: 1.0; color: Qt.rgba(0.24, 0.94, 0.77, 0.42 * root.intensity) }
            }
        }
        // left
        Rectangle {
            height: parent.height; width: 120
            anchors.left: parent.left
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: Qt.rgba(0.31, 0.85, 1.0, 0.40 * root.intensity) }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }
        // right
        Rectangle {
            height: parent.height; width: 120
            anchors.right: parent.right
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "transparent" }
                GradientStop { position: 1.0; color: Qt.rgba(0.31, 0.85, 1.0, 0.40 * root.intensity) }
            }
        }
    }

    // Hairline bioluminescent frame that flashes with the glow.
    Rectangle {
        anchors.fill: parent
        color: "transparent"
        radius: 2
        border.width: 1.5
        border.color: Qt.rgba(0.42, 0.98, 0.86, 0.55 * root.intensity)
    }

    SequentialAnimation {
        id: glowAnim
        NumberAnimation {
            target: root; property: "intensity"
            from: 0; to: 1; duration: 220; easing.type: Easing.OutCubic
        }
        PauseAnimation { duration: 140 }
        NumberAnimation {
            target: root; property: "intensity"
            to: 0; duration: 620; easing.type: Easing.InOutQuad
        }
    }
}
