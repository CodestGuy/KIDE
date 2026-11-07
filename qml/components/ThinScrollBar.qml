import QtQuick
import QtQuick.Controls
import ContestIDE 1.0

// Thin, unobtrusive scroll bar shared by the editor and the console.
ScrollBar {
    id: root

    policy: ScrollBar.AsNeeded
    implicitWidth: 8
    implicitHeight: 8

    contentItem: Rectangle {
        implicitWidth: 5
        implicitHeight: 5
        radius: 2.5
        color: root.pressed ? Theme.textSecondary : Theme.borderStrong
        opacity: root.active ? 1.0 : 0.55

        Behavior on opacity {
            NumberAnimation { duration: Theme.durationFast }
        }
    }

    background: Item {}
}
