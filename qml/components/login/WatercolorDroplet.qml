import QtQuick

// A single small airborne pigment droplet.  Only a few dozen of these are
// instantiated; the main splash bodies are shader effects.
Item {
    id: root

    property var dropData: ({})
    width: Math.max(2, Number(dropData.size || 4))
    height: width
    x: Number(dropData.startX || 0) - width / 2
    y: Number(dropData.startY || 0) - height / 2
    opacity: 0
    rotation: Number(dropData.rotation || 0)

    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: root.dropData.color || "#FF3F78"
        scale: Number(root.dropData.stretch || 1.0)
    }

    SequentialAnimation {
        id: dropletAnimation
        PauseAnimation { duration: Number(root.dropData.delay || 0) }
        ParallelAnimation {
            NumberAnimation {
                target: root
                property: "x"
                to: Number(root.dropData.endX || 0) - root.width / 2
                duration: Number(root.dropData.duration || 320)
                easing.type: Easing.OutCubic
            }
            NumberAnimation {
                target: root
                property: "y"
                to: Number(root.dropData.endY || 0) - root.height / 2
                duration: Number(root.dropData.duration || 320)
                easing.type: Easing.OutCubic
            }
            NumberAnimation {
                target: root
                property: "opacity"
                from: 0
                to: Number(root.dropData.opacity || 0.7)
                duration: Math.max(60, Number(root.dropData.duration || 320) * 0.28)
                easing.type: Easing.OutCubic
            }
            NumberAnimation {
                target: root
                property: "rotation"
                to: Number(root.dropData.endRotation || root.rotation)
                duration: Number(root.dropData.duration || 320)
                easing.type: Easing.OutCubic
            }
        }
        NumberAnimation {
            target: root
            property: "opacity"
            to: root.dropData.persist ? Number(root.dropData.opacity || 0.7) * 0.72 : 0
            duration: root.dropData.persist ? 150 : 220
            easing.type: Easing.OutCubic
        }
    }

    Component.onCompleted: dropletAnimation.start()
}
