import QtQuick

// Login-success watercolor composition.  It owns the random layout, the
// precomputed textures, the reveal timeline and the small airborne droplets.
// All heavy per-pixel work happens in WatercolorSplash's fragment shader.
Item {
    id: root

    signal finished()

    clip: true
    visible: false
    property bool running: false
    property real elapsed: 0
    // A quick impact + a short settle; the existing overlay fade follows.
    property int durationMs: 650
    property var dropletModel: []

    property real randState: 1
    property var palette: [
        "#FF3F78", "#FF6542", "#FFAC28", "#FFD940",
        "#72D950", "#20D5B5", "#3F9DFF", "#9368FF"
    ]
    property var assets: [
        "assets/watercolor/splash_01.png",
        "assets/watercolor/splash_02.png",
        "assets/watercolor/splash_03.png",
        "assets/watercolor/splash_04.png",
        "assets/watercolor/splash_05.png",
        "assets/watercolor/splash_06.png"
    ]
    property var zones: [
        { x: 0.78, y: 0.16, s: 0.58 },
        { x: 0.10, y: 0.35, s: 0.46 },
        { x: 0.36, y: 0.83, s: 0.56 },
        { x: 0.94, y: 0.61, s: 0.38 },
        { x: 0.20, y: 0.10, s: 0.34 }
    ]

    function rand() {
        randState = (Math.imul(randState, 1664525) + 1013904223) >>> 0
        return randState / 4294967296
    }

    function clamp(value, lo, hi) {
        return Math.max(lo, Math.min(hi, value))
    }

    function shuffled(list) {
        var out = list.slice(0)
        for (var i = out.length - 1; i > 0; --i) {
            var j = Math.floor(rand() * (i + 1))
            var tmp = out[i]
            out[i] = out[j]
            out[j] = tmp
        }
        return out
    }

    function configure(seed) {
        randState = (seed >>> 0) || 1
        var chosenAssets = shuffled(assets).slice(0, 5)
        var chosenColors = shuffled(palette).slice(0, 5)
        var chosenZones = shuffled(zones).slice(0, 5)
        // Each color gets its own impact, in random order and with random
        // short gaps.  The chosenColors list is already shuffled; the order
        // below maps the cumulative starts onto those random colors.
        var starts = []
        var cursor = 18 + rand() * 24
        for (var s = 0; s < 5; ++s) {
            starts.push(cursor)
            cursor += 42 + rand() * 34
        }
        var impactOrder = shuffled([0, 1, 2, 3, 4])
        var minDim = Math.min(width, height)
        var layout = []
        for (var i = 0; i < 5; ++i) {
            var zone = chosenZones[i]
            var size = minDim * zone.s * (0.88 + rand() * 0.24)
            var startMs = starts[impactOrder[i]]
            var revealMs = 100 + rand() * 40
            // The large connected mass lands first.  Disconnected splatter
            // islands start just after it, then pop across a very short
            // randomized follow-up window.
            var detailStartMs = startMs
                + revealMs * (0.72 + rand() * 0.20) + rand() * 12
            var detailRevealMs = 55 + rand() * 35
            layout.push({
                source: Qt.resolvedUrl(chosenAssets[i]),
                detailSource: Qt.resolvedUrl(chosenAssets[i].replace(".png", "_satellites.png")),
                color: chosenColors[i],
                x: zone.x * width - size * 0.5 + (rand() - 0.5) * width * 0.045,
                y: zone.y * height - size * 0.5 + (rand() - 0.5) * height * 0.035,
                size: size,
                rotation: (rand() - 0.5) * 56,
                startMs: startMs,
                revealMs: revealMs,
                detailStartMs: detailStartMs,
                detailRevealMs: detailRevealMs,
                opacity: 0.94 + rand() * 0.05
            })
        }
        applyLayout(s0, layout[0])
        applyLayout(s1, layout[1])
        applyLayout(s2, layout[2])
        applyLayout(s3, layout[3])
        applyLayout(s4, layout[4])
        buildDroplets(layout)
    }

    function applyLayout(splash, data) {
        splash.textureSource = data.source
        splash.detailSource = data.detailSource
        splash.pigmentColor = data.color
        splash.pigmentOpacity = data.opacity
        splash.x = data.x
        splash.y = data.y
        splash.width = data.size
        splash.height = data.size
        splash.rotation = data.rotation
        splash.startMs = data.startMs
        splash.revealMs = data.revealMs
        splash.detailStartMs = data.detailStartMs
        splash.detailRevealMs = data.detailRevealMs
    }

    function buildDroplets(layout) {
        var drops = []
        var margin = 14
        for (var i = 0; i < layout.length; ++i) {
            var item = layout[i]
            var cx = item.x + item.size * 0.5
            var cy = item.y + item.size * 0.5
            var sprayCount = 3 + Math.floor(rand() * 2)
            for (var j = 0; j < sprayCount; ++j) {
                var angle = rand() * Math.PI * 2
                var radius = 45 + rand() * 125
                var ex = clamp(cx + Math.cos(angle) * radius, margin, width - margin)
                var ey = clamp(cy + Math.sin(angle) * radius, margin, height - margin)
                var angleDeg = Math.atan2(ey - cy, ex - cx) * 180 / Math.PI
                drops.push({
                    startX: cx + (rand() - 0.5) * 10,
                    startY: cy + (rand() - 0.5) * 10,
                    endX: ex,
                    endY: ey,
                    size: 1.7 + rand() * 3.2,
                    opacity: 0.36 + rand() * 0.38,
                    color: item.color,
                    delay: item.detailStartMs + rand() * 35,
                    duration: 50 + rand() * 65,
                    persist: true,
                    angleDeg: angleDeg,
                    endRotation: angleDeg
                })
            }
            // One fast incoming droplet just before the large body lands.
            var edge = Math.floor(rand() * 4)
            var sx = edge === 0 ? margin : (edge === 1 ? width - margin : rand() * width)
            var sy = edge === 2 ? margin : (edge === 3 ? height - margin : rand() * height)
            drops.push({
                startX: sx,
                startY: sy,
                endX: cx,
                endY: cy,
                size: 1.8 + rand() * 2.4,
                opacity: 0.40 + rand() * 0.35,
                color: item.color,
                delay: rand() * 16,
                duration: 45 + rand() * 35,
                persist: false,
                angleDeg: Math.atan2(cy - sy, cx - sx) * 180 / Math.PI,
                endRotation: Math.atan2(cy - sy, cx - sx) * 180 / Math.PI
            })
        }
        dropletModel = drops.slice(0, 34)
    }

    function play(seed) {
        if (running)
            return
        visible = true
        running = true
        elapsed = 0
        configure(seed === undefined ? Date.now() : seed)
        timeline.restart()
    }

    function reset() {
        timeline.stop()
        running = false
        elapsed = 0
        dropletModel = []
        visible = false
    }

    WatercolorSplash {
        id: s0
        property real startMs: 0
        property real revealMs: 600
        property real detailStartMs: 0
        property real detailRevealMs: 60
        progress: root.clamp((root.elapsed - startMs) / Math.max(1, revealMs), 0, 1)
        detailProgress: root.clamp((root.elapsed - detailStartMs) / Math.max(1, detailRevealMs), 0, 1)
    }
    WatercolorSplash {
        id: s1
        property real startMs: 0
        property real revealMs: 600
        property real detailStartMs: 0
        property real detailRevealMs: 60
        progress: root.clamp((root.elapsed - startMs) / Math.max(1, revealMs), 0, 1)
        detailProgress: root.clamp((root.elapsed - detailStartMs) / Math.max(1, detailRevealMs), 0, 1)
    }
    WatercolorSplash {
        id: s2
        property real startMs: 0
        property real revealMs: 600
        property real detailStartMs: 0
        property real detailRevealMs: 60
        progress: root.clamp((root.elapsed - startMs) / Math.max(1, revealMs), 0, 1)
        detailProgress: root.clamp((root.elapsed - detailStartMs) / Math.max(1, detailRevealMs), 0, 1)
    }
    WatercolorSplash {
        id: s3
        property real startMs: 0
        property real revealMs: 600
        property real detailStartMs: 0
        property real detailRevealMs: 60
        progress: root.clamp((root.elapsed - startMs) / Math.max(1, revealMs), 0, 1)
        detailProgress: root.clamp((root.elapsed - detailStartMs) / Math.max(1, detailRevealMs), 0, 1)
    }
    WatercolorSplash {
        id: s4
        property real startMs: 0
        property real revealMs: 600
        property real detailStartMs: 0
        property real detailRevealMs: 60
        progress: root.clamp((root.elapsed - startMs) / Math.max(1, revealMs), 0, 1)
        detailProgress: root.clamp((root.elapsed - detailStartMs) / Math.max(1, detailRevealMs), 0, 1)
    }

    Repeater {
        model: root.dropletModel
        delegate: WatercolorDroplet {
            dropData: modelData
        }
    }

    NumberAnimation {
        id: timeline
        target: root
        property: "elapsed"
        from: 0
        to: root.durationMs
        duration: root.durationMs
        easing.type: Easing.Linear
        onFinished: {
            root.running = false
            root.finished()
        }
    }
}
