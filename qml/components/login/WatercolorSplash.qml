import QtQuick

// One locally clipped pigment card.  The texture is static opaque data; the
// shader only advances a uniform each frame, so no image is regenerated at
// runtime.
Item {
    id: root

    property string textureSource: ""
    property real progress: 0
    property color pigmentColor: "#FF3F78"
    property real pigmentOpacity: 0.92
    property real softness: 0.045

    Image {
        id: dataImage
        source: root.textureSource
        width: 768
        height: 768
        // Render the data image offscreen at startup so the GPU upload is
        // already warm before the first login-success frame.
        x: -10000
        y: 0
        visible: true
        asynchronous: false
        cache: true
        smooth: true
        mipmap: true
    }

    ShaderEffect {
        anchors.fill: parent
        property real uProgress: Math.max(0, Math.min(1, root.progress))
        property color uColor: root.pigmentColor
        property real uOpacity: root.pigmentOpacity
        property var uData: dataImage
        fragmentShader: "shaders/watercolor.frag.qsb"
    }
}
