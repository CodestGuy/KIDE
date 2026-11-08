import QtQuick
import QtQuick.Window

// Small, self-contained ambient network for the left side of the login
// screen.  It deliberately sits underneath KideLightScan's K layers.  The
// component has no mouse areas and never takes keyboard focus, so it cannot
// steal clicks from the login form.
Item {
    id: root

    clip: true
    property bool active: false
    property bool hoverActive: false

    property color particleColor: "#FFFFFF"
    property color lineColor: "#FFFFFF"
    property real particleOpacityMin: 0.20
    property real particleOpacityMax: 0.48
    property real particleRadiusMin: 0.7
    property real particleRadiusMax: 1.4
    property real particleSpeedMin: 9
    property real particleSpeedMax: 24

    // A logical-resolution Canvas is intentional: this is a very subtle
    // background layer, and avoiding a second device-pixel-sized raster keeps
    // the Canvas texture upload lightweight at 150%/200% DPI.
    property real canvasScale: 1.0
    property int targetFps: 30
    property double lastTick: 0

    property real lineWidth: 0.65
    property real connectionDistance: 115
    property real mouseConnectionDistance: 140
    property real maxLineOpacity: 0.18
    property real maxMouseLineOpacity: 0.15

    property real attractionInnerRadius: 100
    property real attractionOuterRadius: 140
    property real attractionStrength: 0.03
    // Attraction is a smoothly accelerated velocity, never a positional
    // teleport.  The speed cap also protects against a large frame gap.
    property real attractionMaxSpeed: 65
    property real attractionRelease: 0.18

    property int minParticles: 50
    property int maxParticles: 105
    property real targetParticleArea: 9000
    // -1 selects a density based on the available left-side area.  A positive
    // value is honoured when the component is initialized.
    property int particleCount: -1
    readonly property int actualParticleCount: particles.length
    property var particles: []

    property bool initialized: false
    property real lastWidth: 0
    property real lastHeight: 0
    property real mouseX: -10000
    property real mouseY: -10000
    property bool mouseInside: false

    readonly property bool windowMinimized:
        Window.window ? Window.window.visibility === Window.Minimized : false

    function colorWithAlpha(col, alpha) {
        var a = Math.max(0, Math.min(1, alpha))
        return "rgba(" + Math.round(col.r * 255) + ","
                + Math.round(col.g * 255) + ","
                + Math.round(col.b * 255) + "," + a.toFixed(3) + ")"
    }

    function particleMargin(p) {
        return p.radius + 2
    }

    function clampParticle(p) {
        var m = particleMargin(p)
        if (p.x < m) { p.x = m; p.vx = Math.abs(p.vx) }
        else if (p.x > width - m) { p.x = width - m; p.vx = -Math.abs(p.vx) }
        if (p.y < m) { p.y = m; p.vy = Math.abs(p.vy) }
        else if (p.y > height - m) { p.y = height - m; p.vy = -Math.abs(p.vy) }
    }

    function desiredCount() {
        if (particleCount > 0)
            return particleCount
        var density = Math.round(width * height / targetParticleArea)
        return Math.max(minParticles, Math.min(maxParticles, density))
    }

    function initializeParticles() {
        if (initialized || width < 2 || height < 2)
            return
        var n = desiredCount()
        var list = []
        for (var i = 0; i < n; ++i) {
            var angle = Math.random() * Math.PI * 2
            var speed = particleSpeedMin
                    + Math.random() * (particleSpeedMax - particleSpeedMin)
            var radius = particleRadiusMin
                    + Math.random() * (particleRadiusMax - particleRadiusMin)
            var opacity = particleOpacityMin
                    + Math.random() * (particleOpacityMax - particleOpacityMin)
            var margin = radius + 2
            list.push({
                x: margin + Math.random() * Math.max(1, width - 2 * margin),
                y: margin + Math.random() * Math.max(1, height - 2 * margin),
                vx: Math.cos(angle) * speed,
                vy: Math.sin(angle) * speed,
                axv: 0,
                ayv: 0,
                radius: radius,
                opacity: opacity
            })
        }
        particles = list
        lastWidth = width
        lastHeight = height
        initialized = true
        canvas.requestPaint()
    }

    function remapParticles() {
        if (!initialized || lastWidth < 2 || lastHeight < 2)
            return
        var sx = width / lastWidth
        var sy = height / lastHeight
        if (Math.abs(sx - 1) < 0.0001 && Math.abs(sy - 1) < 0.0001)
            return
        for (var i = 0; i < particles.length; ++i) {
            var p = particles[i]
            p.x *= sx
            p.y *= sy
            clampParticle(p)
        }
        lastWidth = width
        lastHeight = height
    }

    function handleGeometryChange() {
        if (width < 2 || height < 2)
            return
        if (!initialized) {
            initializeParticles()
            return
        }
        remapParticles()
        canvas.requestPaint()
    }

    function updateParticles(dt) {
        if (!active || !initialized || width < 2 || height < 2)
            return
        if (!isFinite(dt) || dt <= 0)
            return
        dt = Math.min(dt, 0.05)

        var list = particles
        var count = list.length
        var mouse = mouseInside
        var mx = mouseX
        var my = mouseY
        var inner2 = attractionInnerRadius * attractionInnerRadius
        var outer2 = attractionOuterRadius * attractionOuterRadius
        // The old implementation moved particles directly toward the cursor,
        // which caused a visible jump whenever a particle entered the ring.
        // Attraction is now an independently accelerated velocity and is faded
        // in/out smoothly at both ring edges.
        var response = 1 - Math.pow(1 - attractionStrength, dt * 60)
        var release = Math.exp(-dt / Math.max(0.02, attractionRelease))
        var innerFade = 28
        var outerFade = 32

        for (var i = 0; i < count; ++i) {
            var p = list[i]
            p.x += p.vx * dt
            p.y += p.vy * dt
            clampParticle(p)

            var influence = 0
            var dx = 0
            var dy = 0
            var d2 = 0
            if (mouse) {
                dx = mx - p.x
                dy = my - p.y
                d2 = dx * dx + dy * dy
                if (d2 > 0.0001 && d2 >= inner2 && d2 < outer2) {
                    var d = Math.sqrt(d2)
                    var enterT = Math.min(1, Math.max(0, (attractionOuterRadius - d) / outerFade))
                    var leaveT = Math.min(1, Math.max(0, (d - attractionInnerRadius) / innerFade))
                    // Smoothstep both edges; no position discontinuity when a
                    // particle crosses either ring boundary.
                    enterT = enterT * enterT * (3 - 2 * enterT)
                    leaveT = leaveT * leaveT * (3 - 2 * leaveT)
                    influence = enterT * leaveT
                }
            }

            if (influence > 0) {
                var inv = 1 / Math.sqrt(d2)
                var desiredVx = dx * inv * attractionMaxSpeed * influence
                var desiredVy = dy * inv * attractionMaxSpeed * influence
                p.axv += (desiredVx - p.axv) * response
                p.ayv += (desiredVy - p.ayv) * response
            } else {
                p.axv *= release
                p.ayv *= release
            }

            p.x += p.axv * dt
            p.y += p.ayv * dt
            clampParticle(p)
        }
    }

    function setExternalHover(x, y) {
        mouseX = x
        mouseY = y
        mouseInside = true
        hoverActive = true
    }

    function clearMouse() {
        mouseInside = false
        hoverActive = false
        mouseX = -10000
        mouseY = -10000
        canvas.requestPaint()
    }

    Component.onCompleted: Qt.callLater(initializeParticles)
    onWidthChanged: handleGeometryChange()
    onHeightChanged: handleGeometryChange()
    onActiveChanged: {
        if (active) {
            initializeParticles()
            canvas.requestPaint()
        }
    }
    onVisibleChanged: {
        if (visible)
            canvas.requestPaint()
    }

    HoverHandler {
        id: hover
        acceptedDevices: PointerDevice.Mouse
        onHoveredChanged: {
            root.hoverActive = hovered
            root.mouseInside = hovered
            if (!hovered)
                root.clearMouse()
            else
                canvas.requestPaint()
        }
        onPointChanged: {
            if (hovered) {
                root.mouseX = point.position.x
                root.mouseY = point.position.y
                root.mouseInside = true
            }
        }
    }

    Canvas {
        id: canvas
        anchors.fill: parent
        renderTarget: Canvas.Image
        renderStrategy: Canvas.Cooperative
        antialiasing: true
        canvasSize: Qt.size(Math.max(1, Math.round(width * root.canvasScale)),
                            Math.max(1, Math.round(height * root.canvasScale)))

        onPaint: {
            var ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            if (!root.active || !root.initialized || root.particles.length === 0)
                return

            var list = root.particles
            var n = list.length
            var maxD = root.connectionDistance
            var maxD2 = maxD * maxD

            ctx.lineCap = "round"
            ctx.lineJoin = "round"
            ctx.lineWidth = root.lineWidth

            // Particle-to-particle lines.  Only i < j pairs are considered.
            for (var i = 0; i < n; ++i) {
                var a = list[i]
                for (var j = i + 1; j < n; ++j) {
                    var b = list[j]
                    var dx = a.x - b.x
                    var dy = a.y - b.y
                    var d2 = dx * dx + dy * dy
                    if (d2 >= maxD2)
                        continue
                    var alpha = root.maxLineOpacity * (1 - d2 / maxD2)
                    ctx.strokeStyle = root.colorWithAlpha(root.lineColor, alpha)
                    ctx.beginPath()
                    ctx.moveTo(a.x, a.y)
                    ctx.lineTo(b.x, b.y)
                    ctx.stroke()
                }
            }

            // The cursor is an invisible node; lines disappear as soon as the
            // pointer leaves the left background.
            if (root.hoverActive && root.mouseInside) {
                var mouseD = root.mouseConnectionDistance
                var mouseD2 = mouseD * mouseD
                for (var m = 0; m < n; ++m) {
                    var q = list[m]
                    var mdx = root.mouseX - q.x
                    var mdy = root.mouseY - q.y
                    var md2 = mdx * mdx + mdy * mdy
                    if (md2 >= mouseD2)
                        continue
                    var mouseAlpha = root.maxMouseLineOpacity * (1 - md2 / mouseD2)
                    ctx.strokeStyle = root.colorWithAlpha(root.lineColor, mouseAlpha)
                    ctx.beginPath()
                    ctx.moveTo(root.mouseX, root.mouseY)
                    ctx.lineTo(q.x, q.y)
                    ctx.stroke()
                }
            }

            // Nodes are drawn last so lines never cover them.
            for (var k = 0; k < n; ++k) {
                var p = list[k]
                ctx.fillStyle = root.colorWithAlpha(root.particleColor, p.opacity)
                ctx.beginPath()
                ctx.arc(p.x, p.y, p.radius, 0, Math.PI * 2)
                ctx.fill()
            }
        }
    }

    // Measuring showed that a continuously running FrameAnimation made Qt Quick
    // render the whole login window every display refresh even though the
    // Canvas only needed 30 updates/s.  A 30 Hz timer is deliberately chosen:
    // it is not the 16 ms polling timer the design rejects, and it eliminates
    // the unnecessary 60 Hz scene-graph render loop on the login screen.
    Timer {
        id: frameTimer
        interval: Math.max(16, Math.round(1000 / Math.max(1, root.targetFps)))
        repeat: true
        running: root.active && root.visible && !root.windowMinimized
        onRunningChanged: {
            if (running)
                root.lastTick = Date.now()
        }
        onTriggered: {
            var now = Date.now()
            var dt = (now - root.lastTick) / 1000
            root.lastTick = now
            if (!isFinite(dt) || dt <= 0)
                return
            root.updateParticles(dt)
            canvas.requestPaint()
        }
    }
}
