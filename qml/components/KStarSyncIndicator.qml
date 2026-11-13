import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import KIDE 1.0
import KIDE.Backend 1.0

// Low-distraction status pill shown in the top bar while historical
// solved-problem data is syncing.  It never contains a browser surface.
Rectangle {
    id: root

    readonly property bool active: KStarSync.busy
    implicitWidth: 286
    implicitHeight: 30
    visible: active
    radius: Theme.radiusSmall
    color: Theme.surface
    border.width: 1
    border.color: Theme.borderStrong
    z: 4

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 5
        spacing: 6

        Item {
            id: spinner
            Layout.preferredWidth: 14
            Layout.preferredHeight: 14
            visible: root.active

            Repeater {
                model: 8
                Rectangle {
                    width: 2
                    height: 4
                    radius: 1
                    color: Theme.accent
                    opacity: 0.24 + 0.76 * (index / 7)
                    x: 7 + 5 * Math.sin(index * Math.PI / 4) - width / 2
                    y: 7 - 5 * Math.cos(index * Math.PI / 4) - height / 2
                    transform: Rotation {
                        origin.x: 1
                        origin.y: 2
                        angle: index * 45
                    }
                }
            }

            RotationAnimation on rotation {
                from: 0
                to: 360
                duration: 900
                loops: Animation.Infinite
                running: root.active
            }
        }

        Text {
            Layout.fillWidth: true
            text: KStarSync.statusText
            color: Theme.textPrimary
            font.pixelSize: 10
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
        }

        ActionButton {
            text: "取消"
            compact: true
            Layout.preferredHeight: 24
            onClicked: KStarSync.cancel()
        }
    }
}
