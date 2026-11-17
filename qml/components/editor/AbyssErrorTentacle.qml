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

    // The artwork is pre-rasterised once and then moved as a textured item.
    // Rebuilding the Canvas on every reveal frame was the source of the visible
    // stutter on lower-end machines.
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

    // The pre-rasterised body only needs a repaint on a real geometry change.
    onWidthChanged: canvas.requestPaint()
    onHeightChanged: canvas.requestPaint()

    Item {
        id: artwork
        width: root.width
        height: root.height
        // At reveal 0 the tip is just outside the right edge.  Moving the
        // finished texture avoids any per-frame Canvas rasterisation.
        x: (1 - root.reveal) * root.width * 0.56
        y: root.tipY - root.height / 2

        Item {
            anchors.fill: parent
            y: Math.sin(root.sway) * 5

            Canvas {
                id: canvas
                x: Math.max(0, root.width * 0.25)
                width: Math.max(1, root.width - x)
                height: root.height
                renderStrategy: Canvas.Immediate
                Component.onCompleted: requestPaint()

                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    ctx.clearRect(0, 0, width, height)
                    ctx.save()
                    ctx.translate(-canvas.x, 0)

                    const W = root.width
                    // Canonical tip: the artwork item supplies the error-line
                    // Y translation, so this texture does not depend on tipY.
                    const tip = height / 2

                    // The spine runs from the right edge (base) to the tip.
                    const baseX = W + 40
                    const tipX = W - (W * 0.56)

                    // Control points for a smooth approach.
                    const midX1 = baseX - (baseX - tipX) * 0.34
                    const midX2 = baseX - (baseX - tipX) * 0.68
                    const midY1 = tip + (height * 0.14)
                    const midY2 = tip + (height * 0.05)
                    const baseY = tip + height * 0.22

            // Sample the cubic spine into points, then offset by a tapering
            // half-width to build the filled body.
            const N = 32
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
                return base + swell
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
                                                  pts[N].x, pts[N].y, 230)
            halo.addColorStop(0, "rgba(94,224,216,0.22)")
            halo.addColorStop(0.4, "rgba(34,168,168,0.07)")
            halo.addColorStop(1, "rgba(34,168,168,0)")
            ctx.fillStyle = halo
            ctx.beginPath()
            ctx.arc(pts[N].x, pts[N].y, 230, 0, Math.PI * 2)
            ctx.fill()

            // Outer bloom.
            ctx.save()
            ctx.shadowColor = "rgba(62,240,196,0.55)"
            ctx.shadowBlur = 14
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
            ctx.strokeStyle = "rgba(185,255,246,0.8)"
            ctx.lineWidth = 2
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
                ctx.fillStyle = "rgba(1,12,16,0.72)"
                ctx.fill()
                ctx.beginPath()
                ctx.ellipse(cx - r, cy - r*0.85, r*2, r*1.7)
                ctx.strokeStyle = "rgba(120,232,226,0.14)"
                ctx.lineWidth = Math.max(0.7, r*0.10)
                ctx.stroke()
            }
            ctx.restore()

            // Glowing tip.
            ctx.save()
            ctx.shadowColor = "rgba(185,255,246,0.7)"
            ctx.shadowBlur = 10
            ctx.beginPath()
            ctx.arc(pts[N].x, pts[N].y, 3.0, 0, Math.PI * 2)
            ctx.fillStyle = "rgba(234,255,252,1)"
            ctx.fill()
            ctx.restore()
            ctx.restore()
        }
    }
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
