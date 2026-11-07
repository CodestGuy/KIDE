import QtQuick
import QtQuick.Controls
import ContestIDE 1.0

// Uniform navigation / dialog button with hover, pressed and disabled states.
AbstractButton {
    id: root

    property bool compact: false
    property bool danger: false
    property bool emphasized: false

    implicitWidth: compact ? 62 : 88
    implicitHeight: compact ? 26 : 34
    hoverEnabled: true
    opacity: enabled ? 1.0 : 0.42
    scale: down ? 0.98 : 1.0

    Behavior on opacity {
        NumberAnimation { duration: Theme.durationFast }
    }
    Behavior on scale {
        NumberAnimation { duration: 80 }
    }

    background: Rectangle {
        radius: root.compact ? Theme.radiusSmall : Theme.radiusMedium
        color: {
            if (root.down)
                return Theme.buttonPressed
            if (root.hovered)
                return Theme.buttonHover
            if (root.emphasized)
                return Theme.accentSoft
            return "transparent"
        }
        border.width: root.emphasized ? 1 : 0
        border.color: Qt.rgba(0.43, 0.66, 0.99, 0.35)

        Behavior on color {
            ColorAnimation { duration: Theme.durationFast }
        }
    }

    contentItem: Text {
        text: root.text
        color: {
            if (!root.enabled)
                return Theme.textMuted
            if (root.danger)
                return Theme.error
            if (root.emphasized)
                return Theme.accent
            return Theme.textPrimary
        }
        font.pixelSize: root.compact ? 11 : 13
        font.weight: Font.Medium
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    HoverHandler {
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }
}
