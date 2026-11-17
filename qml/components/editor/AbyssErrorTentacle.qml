import QtQuick
import KIDE 1.0

// Bioluminescent error tentacle.  When a compile error is present it reaches in
// horizontally from the right edge of the editor and points its tip at the
// offending source line; it retracts on click, on a successful compile, or
// whenever the host resets it.  Pure Canvas drawing — no image assets — so it
// scales with the window and DPI.
//
// The host sets `targetY` (the vertical centre of the error line, in this
// item's coordinates) and toggles `shown`.  Clicking the tentacle emits
// dismissRequested().
Item {
    id: root

    // Vertical point the tip should indicate, in root coordinates.
    property real targetY: height / 2
    // Driven by the host: true extends the tentacle, false retracts it.
    property bool shown: false

    signal dismissRequested()

    // 0 = fully retracted (offscreen right), 1 = fully extended.
    property real reveal: 0
    // Smoothed tip target so moving to a new error line glides instead of jumping.
    property real tipY: targetY
    // Gentle idle sway, in radians, advanced by a timer.
    property real sway: 0

    // Keep the item alive during the retract, not just the expand.
    visible: shown || reveal > 0.001
    opacity: Math.min(1, reveal * 1.15)

    Behavior on tipY {
        id: tipYBehavior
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

    // Repaint whenever anything that affects the shape changes.
    onRevealChanged: canvas.requestPaint()
    onTipYChanged: canvas.requestPaint()
    onSwayChanged: if (root.reveal > 0.001) canvas.requestPaint()
    onWidthChanged: canvas.requestPaint()
    onHeightChanged: canvas.requestPaint()

    Canvas {
        id: canvas
        width: Math.max(1, root.width * 0.5)
        height: Math.max(1, root.height * 0.5)
        scale: 2
        transformOrigin: Item.TopLeft
        renderStrategy: Canvas.Immediate
        // The Canvas keeps the complete dynamic path, gradient, shadow and
        // suckers effect, but rasterises into a half-size buffer.  The scene
        // graph scales the result; this cuts the software fill cost by ~4x.

        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            ctx.clearRect(0, 0, width, height)

            const W = width
            const tip = root.tipY * (height / Math.max(1, root.height))

            // The spine runs from the right edge (base) to the tip.  `reveal`
            // slides the whole curve in from the right and extends its length.
            const baseX = W + 20
            // Horizontal distance the tip has travelled in from the right edge.
            const extend = root.reveal
            const tipX = W - (W * 0.56) * extend + (1 - extend) * (W * 0.5)

            // Control points for a smooth, slightly undulating approach.
            const midX1 = baseX - (baseX - tipX) * 0.34
            const midX2 = baseX - (baseX - tipX) * 0.68
            const swayAmp = 5 * root.reveal
            const midY1 = tip + (height * 0.14) + Math.sin(root.sway) * swayAmp
            const midY2 = tip + (height * 0.05) + Math.sin(root.sway + 1.1) * swayAmp * 0.7
            const baseY = tip + height * 0.22

            // Sample the cubic spine into points, then offset by a tapering
            // half-width to build the filled body.
            const N = 40
            const pts = []
            for (let i = 0; i <= N; ++i) {
                const t = i / N
                const mt = 1 - t
                const x = mt*mt*mt*baseX + 3*mt*mt*t*midX1 + 3*mt*t*t*midX2 + t*t*t*tipX
                const y = mt*mt*mt*baseY + 3*mt*mt*t*midY1 + 3*mt*t*t*midY2 + t*t*t*tip
                pts.push({ x: x, y: y })
            }

            function halfWidth(t) {
                // Scale the tentacle body with the window so it always reads as a
                // substantial creature rather than a thin beam.
                const baseW = Math.min(height * 0.135, W * 0.11)
                const base = baseW * Math.pow(1 - t, 1.55) + 1.2
                const swell = baseW * 0.10 * Math.sin(t * 8.6) * Math.pow(1 - t, 0.8)
                return (base + swell) * (0.55 + 0.45 * root.reveal)
            }

            const left = [], right = []
            for (let i = 0; i <= N; ++i) {
                const t = i / N
                let dx, dy
                if (i === 0) { dx = pts[1].x - pts[0].x; dy = pts[1].y - pts[0].y }
                else if (i === N) { dx = pts[N].x - pts[N-1].x; dy = pts[N].y - pts[N-1].y }
                else { dx = pts[i+1].x - pts[i-1].x; dy = pts[i+1].y - pts[i-1].y }
                const L = Math.hypot(dx, dy) || 1
                let nx = -dy / L, ny = dx / L
                if (ny > 0) { nx = -nx; ny = -ny }
                const w = halfWidth(t)
                left.push({ x: pts[i].x + nx*w, y: pts[i].y + ny*w })
                right.push({ x: pts[i].x - nx*w, y: pts[i].y - ny*w })
            }

            function tracePath() {
                ctx.beginPath()
                ctx.moveTo(left[0].x, left[0].y)
                for (let i = 1; i <= N; ++i) ctx.lineTo(left[i].x, left[i].y)
                for (let i = N; i >= 0; --i) ctx.lineTo(right[i].x, right[i].y)
                ctx.closePath()
            }

            // Ambient cast light near the tip.
            const halo = ctx.createRadialGradient(pts[N].x, pts[N].y, 0,
                                                  pts[N].x, pts[N].y, 115)
            halo.addColorStop(0, "rgba(94,224,216," + (0.22 * root.reveal) + ")")
            halo.addColorStop(0.4, "rgba(34,168,168," + (0.07 * root.reveal) + ")")
            halo.addColorStop(1, "rgba(34,168,168,0)")
            ctx.fillStyle = halo
            ctx.beginPath()
            ctx.arc(pts[N].x, pts[N].y, 115, 0, Math.PI * 2)
            ctx.fill()

            // Outer bloom.
            ctx.save()
            ctx.shadowColor = "rgba(62,240,196," + (0.55 * root.reveal) + ")"
            ctx.shadowBlur = 13
            tracePath()
            const grad = ctx.createLinearGradient(baseX, baseY, tipX, tip)
            grad.addColorStop(0.00, "#03181F")
            grad.addColorStop(0.26, "#073D4A")
            grad.addColorStop(0.54, "#0E6B7C")
            grad.addColorStop(0.78, "#1F9FAC")
            grad.addColorStop(1.00, "#48CFC9")
            ctx.fillStyle = grad
            ctx.fill()
            ctx.restore()

            // Wet rim light along the upper edge.
            ctx.beginPath()
            ctx.moveTo(left[0].x, left[0].y)
            for (let i = 1; i <= N; ++i) ctx.lineTo(left[i].x, left[i].y)
            ctx.strokeStyle = "rgba(185,255,246," + (0.8 * root.reveal) + ")"
            ctx.lineWidth = 1
            ctx.lineCap = "round"
            ctx.stroke()

            // Suckers along the underside.
            ctx.save()
            tracePath()
            ctx.clip()
            for (let t = 0.12; t < 0.9; t += 0.075) {
                const i = Math.round(t * N)
                const p = pts[i]
                let dx, dy
                if (i === 0) { dx = pts[1].x - pts[0].x; dy = pts[1].y - pts[0].y }
                else if (i >= N) { dx = pts[N].x - pts[N-1].x; dy = pts[N].y - pts[N-1].y }
                else { dx = pts[i+1].x - pts[i-1].x; dy = pts[i+1].y - pts[i-1].y }
                const L = Math.hypot(dx, dy) || 1
                let nx = -dy / L, ny = dx / L
                if (ny < 0) { nx = -nx; ny = -ny }  // underside
                const w = halfWidth(t)
                const r = w * 0.20
                if (r < 1.4) continue
                const cx = p.x + nx*w*0.46, cy = p.y + ny*w*0.46
                // Recessed sucker: dark interior, very faint lit rim.
                ctx.beginPath()
                ctx.ellipse(cx - r, cy - r*0.85, r*2, r*1.7)
                ctx.fillStyle = "rgba(1,12,16," + (0.72 * root.reveal) + ")"
                ctx.fill()
                ctx.beginPath()
                ctx.ellipse(cx - r, cy - r*0.85, r*2, r*1.7)
                ctx.strokeStyle = "rgba(120,232,226," + (0.14 * root.reveal) + ")"
                ctx.lineWidth = Math.max(0.7, r*0.10)
                ctx.stroke()
            }
            ctx.restore()

            // Glowing tip.
            ctx.save()
            ctx.shadowColor = "rgba(185,255,246," + (0.7 * root.reveal) + ")"
            ctx.shadowBlur = 8
            ctx.beginPath()
            ctx.arc(pts[N].x, pts[N].y, 1.5, 0, Math.PI * 2)
            ctx.fillStyle = "rgba(234,255,252," + root.reveal + ")"
            ctx.fill()
            ctx.restore()
        }
    }

    // Click the tentacle to dismiss.  Hit-testing is done in the handler against
    // the actual tentacle band so the rest of the editor stays fully clickable
    // and selectable while an error is shown.
    MouseArea {
        anchors.fill: parent
        enabled: root.reveal > 0.6
        acceptedButtons: Qt.LeftButton
        hoverEnabled: false
        // Only claim the press when it lands on the tentacle band; everything
        // else is passed through to the editor underneath.
        propagateComposedEvents: false
        onPressed: function (mouse) {
            const bandHalf = root.height * 0.16
            const onRightSide = mouse.x > root.width * 0.42
            const nearBand = Math.abs(mouse.y - root.tipY) < bandHalf
            if (onRightSide && nearBand) {
                root.dismissRequested()
                mouse.accepted = true
            } else {
                // Do not consume the event; the TextArea below keeps focus and
                // receives the click normally.
                mouse.accepted = false
            }
        }
    }
}
