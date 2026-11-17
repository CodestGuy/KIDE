import QtQuick
import QtQuick.Controls
import KIDE 1.0

// Uniform navigation / dialog button with hover, pressed and disabled states.
AbstractButton {
    id: root

    property bool compact: false
    property bool danger: false
    property bool emphasized: false
    // Deep-sea top-bar style: rounded capsule with a soft glow rim.  Dialogs
    // keep the default rectangular look.
    property bool pill: false
    // The main action in a pill row (Run).  Only meaningful with pill.
    property bool primary: false
    // Optional status colour used by the inline submission verdict.
    property color statusColor: "transparent"
    property color statusTextColor: "transparent"
    // Optional override for callers that need a larger primary action.
    property int textPixelSize: compact ? 11 : 13

    implicitWidth: pill ? Math.max(58, contentItem.implicitWidth + 32)
                        : (compact ? 62 : 88)
    implicitHeight: pill ? 30 : (compact ? 26 : 34)
    hoverEnabled: true
    opacity: enabled || statusColor.a > 0 ? 1.0 : (pill ? 0.55 : 0.42)
    scale: down ? 0.98 : 1.0

    Behavior on opacity {
        NumberAnimation { duration: Theme.durationFast }
    }
    Behavior on scale {
        NumberAnimation { duration: 80 }
    }

    readonly property color pillTint: root.danger ? Theme.error
                                     : (root.primary ? Theme.abyssGlow : Theme.abyssGlowCyan)

    background: Rectangle {
        radius: root.pill ? height / 2
                          : (root.compact ? Theme.radiusSmall : Theme.radiusMedium)
        color: {
            if (root.statusColor.a > 0)
                return root.statusColor
            if (root.pill) {
                const t = root.pillTint
                if (root.down)
                    return Qt.rgba(t.r, t.g, t.b, 0.18)
                if (root.hovered && root.enabled)
                    return Qt.rgba(t.r, t.g, t.b, 0.11)
                if (root.primary || root.danger)
                    return Qt.rgba(t.r, t.g, t.b, 0.07)
                return Qt.rgba(t.r, t.g, t.b, 0.025)
            }
            if (root.down)
                return Theme.buttonPressed
            if (root.hovered)
                return Theme.buttonHover
            if (root.emphasized)
                return Theme.accentSoft
            return "transparent"
        }
        border.width: root.pill
                      ? 1
                      : (root.emphasized ? 1 : 0)
        border.color: root.pill
                      ? Qt.rgba(root.pillTint.r, root.pillTint.g, root.pillTint.b,
                                root.primary || root.danger ? 0.30
                                                            : (root.hovered ? 0.22 : 0.12))
                      : Qt.rgba(0.31, 0.85, 1.0, 0.35)

        Behavior on color {
            ColorAnimation { duration: Theme.durationFast }
        }
    }

    contentItem: Text {
        text: root.text
        color: {
            if (root.statusTextColor.a > 0)
                return root.statusTextColor
            if (!root.enabled)
                return Theme.textMuted
            if (root.danger)
                return root.pill ? "#FFB3A8" : Theme.error
            if (root.pill && root.primary)
                return Theme.abyssPrimary
            if (root.pill)
                return root.hovered ? Theme.textPrimary : "#90A7BA"
            if (root.emphasized)
                return Theme.accent
            return Theme.textPrimary
        }
        font.pixelSize: root.textPixelSize
        font.weight: Font.Medium
        font.letterSpacing: root.pill ? 1.6 : 0
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight

        Behavior on color {
            ColorAnimation { duration: Theme.durationFast }
        }
    }

    HoverHandler {
        cursorShape: root.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    }
}
