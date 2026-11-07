import QtQuick
import ContestIDE 1.0

// Transient notification used for actionable errors (save failures, missing
// compiler, ...).  It never blocks input and disappears on its own.
Rectangle {
    id: root

    property bool isError: true
    property string message: ""

    width: Math.min(560, 46 + Math.min(500, Math.max(180, message.length * 7)))
    height: messageText.implicitHeight + 24
    radius: Theme.radiusMedium
    color: isError ? "#2A1B1E" : Theme.surface
    border.width: 1
    border.color: isError ? Qt.rgba(0.91, 0.47, 0.47, 0.45) : Theme.borderStrong
    opacity: 0
    visible: opacity > 0.01
    z: 1000

    function show(text, error) {
        if (!text || text.length === 0)
            return
        root.message = text
        root.isError = error
        root.opacity = 1
        hideTimer.restart()
    }

    Behavior on opacity {
        NumberAnimation { duration: Theme.durationNormal }
    }

    Timer {
        id: hideTimer
        interval: 4200
        onTriggered: root.opacity = 0
    }

    Row {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 16
        spacing: 10

        Rectangle {
            width: 6
            height: 6
            radius: 3
            color: root.isError ? Theme.error : Theme.accent
            anchors.verticalCenter: parent.verticalCenter
        }

        Text {
            id: messageText
            width: root.width - 46
            text: root.message
            color: root.isError ? "#F2C7C7" : Theme.textPrimary
            font.pixelSize: 12
            wrapMode: Text.Wrap
            lineHeight: 1.25
            anchors.verticalCenter: parent.verticalCenter
        }
    }
}
