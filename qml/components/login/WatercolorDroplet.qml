import QtQuick

// A single fast airborne pigment droplet.  The short streak behind it makes
// the burst direction legible even at 60 fps.
Item {
    id: root

    property var dropData: ({})
    width: Math.max(2, Number(dropData.size || 4))
    height: width
    x: Number(dropData.startX || 0) - width / 2
    y: Number(dropData.startY || 0) - height / 2
    opacity: 0
    rotation: Number(dropData.angleDeg || 0)

    Rectangle {
        width: Math.max(5, root.width * 3.2)
        height: Math.max(1, root.height * 0.42)
        radius: height / 2
        x: -width * 0.82
        anchors.verticalCenter: parent.verticalCenter
        color: root.dropData.color || "#FF3F78"
        opacity: 0.30
    }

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
                duration: Number(root.dropData.duration || 120)
                easing.type: Easing.OutQuart
            }
            NumberAnimation {
                target: root
                property: "y"
                to: Number(root.dropData.endY || 0) - root.height / 2
                duration: Number(root.dropData.duration || 120)
                easing.type: Easing.OutQuart
            }
            NumberAnimation {
                target: root
                property: "opacity"
                from: 0
                to: Number(root.dropData.opacity || 0.7)
                duration: Math.max(35, Number(root.dropData.duration || 120) * 0.26)
                easing.type: Easing.OutQuad
            }
            NumberAnimation {
                target: root
                property: "rotation"
                to: Number(root.dropData.angleDeg || 0)
                duration: Number(root.dropData.duration || 120)
                easing.type: Easing.OutQuart
            }
        }
        NumberAnimation {
            target: root
            property: "opacity"
            to: root.dropData.persist ? Number(root.dropData.opacity || 0.7) * 0.72 : 0
            duration: root.dropData.persist ? 90 : 130
            easing.type: Easing.OutCubic
        }
    }

    Component.onCompleted: dropletAnimation.start()
}
