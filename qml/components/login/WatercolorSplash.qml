import QtQuick

// One locally clipped pigment card.  The texture is static opaque data; the
// shader only advances a uniform each frame.  The short scale spring and the
// impact flash are QML-side accents that make the reveal read as a burst
// rather than a slow bloom.
Item {
    id: root

    property string textureSource: ""
    property string detailSource: ""
    property real progress: 0
    property real detailProgress: 0
    property color pigmentColor: "#FF3F78"
    property real pigmentOpacity: 0.92
    property real softness: 0.032
    property real impactScale: 0.76
    property bool burstStarted: false

    transformOrigin: Item.Center
    scale: impactScale

    Image {
        id: dataImage
        source: root.textureSource
        width: 768
        height: 768
        // Render both data images offscreen at startup so the GPU uploads are
        // already warm before the first login-success frame.
        x: -10000
        y: 0
        visible: true
        asynchronous: false
        cache: true
        smooth: true
        mipmap: true
    }

    Image {
        id: detailImage
        source: root.detailSource
        width: 768
        height: 768
        x: -10000
        y: 768
        visible: true
        asynchronous: false
        cache: true
        smooth: true
        mipmap: true
    }

    ShaderEffect {
        anchors.fill: parent
        property real uProgress: Math.max(0, Math.min(1, root.progress))
        property real uDetailProgress: Math.max(0, Math.min(1, root.detailProgress))
        property color uColor: root.pigmentColor
        property real uOpacity: root.pigmentOpacity
        property var uData: dataImage
        property var uDetail: detailImage
        fragmentShader: "shaders/watercolor.frag.qsb"
    }

    // A soft hot core at the impact point, generated offline so there is no
    // hard-edged white disk over the pigment.
    Image {
        id: impactFlash
        anchors.centerIn: parent
        width: Math.max(8, root.width * 0.45)
        height: width
        source: "assets/watercolor/impact_glow.png"
        opacity: 0
        smooth: true
        mipmap: true
    }

    SequentialAnimation {
        id: impactScaleAnimation
        NumberAnimation {
            target: root
            property: "impactScale"
            to: 1.055
            duration: 55
            easing.type: Easing.OutQuad
        }
        NumberAnimation {
            target: root
            property: "impactScale"
            to: 1.0
            duration: 140
            easing.type: Easing.OutCubic
        }
    }

    ParallelAnimation {
        id: impactFlashAnimation
        NumberAnimation {
            target: impactFlash
            property: "opacity"
            from: 0.70
            to: 0
            duration: 160
            easing.type: Easing.OutQuad
        }
        NumberAnimation {
            target: impactFlash
            property: "scale"
            from: 0.65
            to: 1.55
            duration: 180
            easing.type: Easing.OutCubic
        }
    }

    onProgressChanged: {
        if (progress > 0.001 && !burstStarted) {
            burstStarted = true
            impactScaleAnimation.restart()
            impactFlashAnimation.restart()
        } else if (progress <= 0.0001) {
            burstStarted = false
        }
    }
}
