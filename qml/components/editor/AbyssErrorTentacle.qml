import QtQuick
import QtQuick.Shapes
import KIDE 1.0

// Bioluminescent error tentacle.  The body is a GPU scene-graph Shape: the
// path, gradient, rim, suckers and halo are rebuilt as geometry when the error
// or sway changes, instead of rasterising a window-sized Canvas every frame.
Item {
    id: root

    property real targetY: height / 2
    property bool shown: false

    signal dismissRequested()

    property real reveal: 0
    property real tipY: targetY
    property real sway: 0

    visible: shown || reveal > 0.001
    opacity: Math.min(1, reveal * 1.15)

    Behavior on tipY {
        NumberAnimation { duration: 420; easing.type: Easing.InOutCubic }
    }

    onShownChanged: {
        if (shown) {
            revealAnim.to = 1
            revealAnim.restart()
            swayTimer.start()
        } else {
            revealAnim.to = 0
            revealAnim.restart()
        }
    }

    NumberAnimation {
        id: revealAnim
        target: root
        property: "reveal"
        to: 1
        duration: 540
        easing.type: Easing.OutCubic
        onStopped: if (root.reveal < 0.002) swayTimer.stop()
    }

    Timer {
        id: swayTimer
        interval: 33
        repeat: true
        running: false
        onTriggered: root.sway += 0.05
    }

    // All dynamic geometry is derived from reveal, tipY and sway.  The result
    // is consumed by ShapePath without any Qt Canvas rasterisation.
    readonly property var geometry: {
        const W = width
        const H = height
        const ext = reveal
        const tip = tipY
        const baseX = W + 40
        const tipX = W - (W * 0.56) * ext + (1 - ext) * (W * 0.5)

        const midX1 = baseX - (baseX - tipX) * 0.34
        const midX2 = baseX - (baseX - tipX) * 0.68
        const swayAmp = 10 * ext
        const midY1 = tip + H * 0.14 + Math.sin(sway) * swayAmp
        const midY2 = tip + H * 0.05 + Math.sin(sway + 1.1) * swayAmp * 0.7
        const baseY = tip + H * 0.22

        const N = 40
        const pts = []
        for (let i = 0; i <= N; ++i) {
            const t = i / N
            const mt = 1 - t
            pts.push({
                x: mt*mt*mt*baseX + 3*mt*mt*t*midX1 + 3*mt*t*t*midX2 + t*t*t*tipX,
                y: mt*mt*mt*baseY + 3*mt*mt*t*midY1 + 3*mt*t*t*midY2 + t*t*t*tip
            })
        }

        function halfWidth(t) {
            const baseW = Math.min(H * 0.135, W * 0.11)
            const base = baseW * Math.pow(1 - t, 1.55) + 1.2
            const swell = baseW * 0.10 * Math.sin(t * 8.6) * Math.pow(1 - t, 0.8)
            return (base + swell) * (0.55 + 0.45 * ext)
        }

        const left = []
        const right = []
        for (let i = 0; i <= N; ++i) {
            const t = i / N
            let dx, dy
            if (i === 0) {
                dx = pts[1].x - pts[0].x
                dy = pts[1].y - pts[0].y
            } else if (i === N) {
                dx = pts[N].x - pts[N-1].x
                dy = pts[N].y - pts[N-1].y
            } else {
                dx = pts[i+1].x - pts[i-1].x
                dy = pts[i+1].y - pts[i-1].y
            }
            const L = Math.hypot(dx, dy) || 1
            let nx = -dy / L
            let ny = dx / L
            if (ny > 0) {
                nx = -nx
                ny = -ny
            }
            const w = halfWidth(t)
            left.push(Qt.point(pts[i].x + nx*w, pts[i].y + ny*w))
            right.push(Qt.point(pts[i].x - nx*w, pts[i].y - ny*w))
        }

        const body = []
        for (let i = 0; i <= N; ++i)
            body.push(left[i])
        for (let i = N; i >= 0; --i)
            body.push(right[i])
        body.push(left[0])

        const top = []
        for (let i = 0; i <= N; ++i)
            top.push(left[i])

        const suckers = []
        for (let t = 0.12; t < 0.9; t += 0.075) {
            const i = Math.round(t * N)
            const p = pts[i]
            let dx, dy
            if (i === 0) {
                dx = pts[1].x - pts[0].x
                dy = pts[1].y - pts[0].y
            } else if (i >= N) {
                dx = pts[N].x - pts[N-1].x
                dy = pts[N].y - pts[N-1].y
            } else {
                dx = pts[i+1].x - pts[i-1].x
                dy = pts[i+1].y - pts[i-1].y
            }
            const L = Math.hypot(dx, dy) || 1
            let nx = -dy / L
            let ny = dx / L
            if (ny < 0) {
                nx = -nx
                ny = -ny
            }
            const w = halfWidth(t)
            const r = w * 0.20
            if (r < 1.4)
                continue
            suckers.push({
                cx: p.x + nx*w*0.46,
                cy: p.y + ny*w*0.46,
                r: r
            })
        }

        return {
            body: body,
            top: top,
            suckers: suckers,
            baseX: baseX,
            baseY: baseY,
            tipX: tipX,
            tipY: tip
        }
    }

    // Ambient halo near the tip, drawn by the GPU as a soft radial shader.
    ShaderEffect {
        x: root.geometry.tipX - 230
        y: root.geometry.tipY - 230
        width: 460
        height: 460
        z: 0
        blending: true
        property color glowColor: Qt.rgba(0.37, 0.88, 0.85, 0.22 * root.reveal)
        fragmentShader: "
            varying highp vec2 qt_TexCoord0;
            uniform lowp vec4 glowColor;
            void main() {
                float d = distance(qt_TexCoord0, vec2(0.5, 0.5));
                float a = smoothstep(0.5, 0.0, d);
                gl_FragColor = vec4(glowColor.rgb, glowColor.a * a);
            }"
    }

    // Layered translucent strokes replace the Canvas shadow blur.  They are
    // still GPU geometry and give the body a soft, wide bloom.
    Shape {
        anchors.fill: parent
        antialiasing: true
        z: 1
        ShapePath {
            fillColor: "transparent"
            strokeColor: Qt.rgba(0.24, 0.94, 0.77, 0.035 * root.reveal)
            strokeWidth: 64
            capStyle: ShapePath.RoundCap
            PathPolyline { path: root.geometry.body }
        }
        ShapePath {
            fillColor: "transparent"
            strokeColor: Qt.rgba(0.24, 0.94, 0.77, 0.055 * root.reveal)
            strokeWidth: 40
            capStyle: ShapePath.RoundCap
            PathPolyline { path: root.geometry.body }
        }
        ShapePath {
            fillColor: "transparent"
            strokeColor: Qt.rgba(0.24, 0.94, 0.77, 0.085 * root.reveal)
            strokeWidth: 24
            capStyle: ShapePath.RoundCap
            PathPolyline { path: root.geometry.body }
        }
        ShapePath {
            fillColor: "transparent"
            strokeColor: Qt.rgba(0.24, 0.94, 0.77, 0.14 * root.reveal)
            strokeWidth: 14
            capStyle: ShapePath.RoundCap
            PathPolyline { path: root.geometry.body }
        }
    }

    // Body fill, with the original linear gradient.
    Shape {
        anchors.fill: parent
        antialiasing: true
        z: 2
        ShapePath {
            strokeColor: "transparent"
            strokeWidth: 0
            fillGradient: LinearGradient {
                x1: root.geometry.baseX
                y1: root.geometry.baseY
                x2: root.geometry.tipX
                y2: root.geometry.tipY
                GradientStop { position: 0.00; color: "#03181F" }
                GradientStop { position: 0.26; color: "#073D4A" }
                GradientStop { position: 0.54; color: "#0E6B7C" }
                GradientStop { position: 0.78; color: "#1F9FAC" }
                GradientStop { position: 1.00; color: "#48CFC9" }
            }
            PathPolyline { path: root.geometry.body }
        }
    }

    // Recessed suckers.
    Repeater {
        model: root.geometry.suckers
        Rectangle {
            x: modelData.cx - modelData.r
            y: modelData.cy - modelData.r * 0.85
            width: modelData.r * 2
            height: modelData.r * 1.7
            radius: height / 2
            color: Qt.rgba(0.004, 0.047, 0.063, 0.72 * root.reveal)
            border.width: Math.max(0.7, modelData.r * 0.10)
            border.color: Qt.rgba(0.47, 0.91, 0.89, 0.14 * root.reveal)
            antialiasing: true
            z: 3
        }
    }

    // Wet rim light along the upper edge.
    Shape {
        anchors.fill: parent
        antialiasing: true
        z: 4
        ShapePath {
            fillColor: "transparent"
            strokeColor: Qt.rgba(0.73, 1.0, 0.96, 0.8 * root.reveal)
            strokeWidth: 2
            capStyle: ShapePath.RoundCap
            PathPolyline { path: root.geometry.top }
        }
    }

    // Glowing tip.
    Shape {
        anchors.fill: parent
        antialiasing: true
        z: 5
        ShapePath {
            fillColor: Qt.rgba(0.92, 1.0, 0.99, root.reveal)
            strokeColor: Qt.rgba(0.73, 1.0, 0.96, 0.7 * root.reveal)
            strokeWidth: 2
            PathAngleArc {
                centerX: root.geometry.tipX
                centerY: root.geometry.tipY
                radiusX: 3
                radiusY: 3
                startAngle: 0
                sweepAngle: 360
            }
        }
    }

    // Click the tentacle to dismiss.  Only the actual tentacle band claims the
    // press; the rest of the editor remains clickable.
    MouseArea {
        anchors.fill: parent
        enabled: root.reveal > 0.6
        acceptedButtons: Qt.LeftButton
        hoverEnabled: false
        propagateComposedEvents: false
        onPressed: function (mouse) {
            const bandHalf = root.height * 0.16
            const onRightSide = mouse.x > root.width * 0.42
            const nearBand = Math.abs(mouse.y - root.tipY) < bandHalf
            if (onRightSide && nearBand) {
                root.dismissRequested()
                mouse.accepted = true
            } else {
                mouse.accepted = false
            }
        }
    }
}
