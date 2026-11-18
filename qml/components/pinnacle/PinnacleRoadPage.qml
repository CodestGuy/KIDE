import QtQuick
import QtQuick.Controls
import KIDE 1.0
import KIDE.Backend 1.0

// Pinnacle Road: a radial, explorable CSP-J knowledge map.  The C++ model owns
// the curriculum and progress; this file owns camera, hover choreography and
// presentation only.
Item {
    id: page

    property bool fixtureMode: false
    property bool draftMode: false
    property string previewNodeId: ""
    property string autoOpenProblem: ""
    property bool active: true

    property var nodeItems: []
    property string hoveredNodeId: ""
    property string pinnedNodeId: ""
    property string panelNodeId: ""
    property int panelNodeIndex: -1
    property string collapseCandidate: ""
    property bool panelHovered: false
    property real floatClock: 0

    property real zoom: 1.0
    property real panX: 0
    property real panY: 0
    property bool initialFitDone: false
    property bool viewUserAdjusted: false
    property string lastClickedNodeId: ""
    property real lastClickedAt: 0
    readonly property real minZoom: 0.55
    readonly property real maxZoom: 2.0

    readonly property var panelInfo: panelNodeId.length > 0
        ? TopicSheets.graph.nodeInfo(panelNodeId) : ({})
    readonly property color panelAccent: {
        if (!panelInfo.state)
            return "#3A5566"
        if (panelInfo.state === "completed")
            return "#3EF0C4"
        if (panelInfo.state === "in_progress")
            return "#E0A55A"
        return "#3A5566"
    }

    signal closed()
    signal problemActivated(string oj, string problemId)
    signal problemsImported(var problems, string name)

    function initialize() {
        if (fixtureMode) {
            TopicSheets.loadFixture()
            TopicSheets.setSolvedProblems([])
        } else {
            TopicSheets.ensureLoaded()
            TopicSheets.sync()
            if (draftMode)
                TopicSheets.setSolvedProblems([])
            else
                syncSolvedProblems()
        }
        Qt.callLater(function() {
            TopicSheets.graph.setViewport(width, height)
            page.fitInitialView()
            page.previewFixturePath()
        })
    }

    function syncSolvedProblems() {
        if (fixtureMode || draftMode)
            return
        TopicSheets.setSolvedProblems(KideAccount.solvedProblems.all())
    }

    function resetView() {
        zoom = 1.0
        panX = 0
        panY = 0
    }

    function fitInitialView() {
        if (initialFitDone || !TopicSheets.ready || width < 100 || height < 100)
            return
        initialFitDone = true
        fitView()
    }

    function clampZoom(value) {
        return Math.max(minZoom, Math.min(maxZoom, value))
    }

    function problemSummary(problems) {
        const list = problems || []
        const ids = []
        for (let i = 0; i < Math.min(list.length, 8); ++i)
            ids.push(list[i].problemId)
        let text = ids.join("  ")
        if (list.length > 8)
            text += "  +" + (list.length - 8)
        return text
    }

    function focusNodeId() {
        return pinnedNodeId.length > 0 ? pinnedNodeId
            : (hoveredNodeId.length > 0 ? hoveredNodeId : panelNodeId)
    }

    function isInFocus(nodeId) {
        const focus = focusNodeId()
        if (!focus)
            return true
        return TopicSheets.graph.isDescendant(focus, nodeId)
            || TopicSheets.graph.isDescendant(nodeId, focus)
    }

    function zoomBy(factor, anchorX, anchorY) {
        const next = clampZoom(zoom * factor)
        if (Math.abs(next - zoom) < 0.0001)
            return
        viewUserAdjusted = true
        const ratio = next / zoom
        panX = anchorX - (anchorX - panX) * ratio
        panY = anchorY - (anchorY - panY) * ratio
        zoom = next
    }

    function fitView() {
        const bounds = TopicSheets.graph.visibleBounds()
        if (!bounds || bounds.length < 4) {
            resetView()
            return
        }
        const graphWidth = Math.max(1, bounds[2] - bounds[0])
        const graphHeight = Math.max(1, bounds[3] - bounds[1])
        const fit = Math.min((width - 150) / graphWidth,
                             (height - 220) / graphHeight)
        const next = clampZoom(Math.min(fit, 1.28))
        const centerX = (bounds[0] + bounds[2]) / 2
        const centerY = (bounds[1] + bounds[3]) / 2
        zoom = next
        panX = width / 2 - centerX * next
        panY = height / 2 - centerY * next
    }

    function nodeScreenX(node) {
        return node ? panX + node.centerX * zoom : width / 2
    }

    function nodeScreenY(node) {
        return node ? panY + node.centerY * zoom : height / 2
    }

    function nodeEntered(nodeId) {
        collapseTimer.stop()
        const previous = hoveredNodeId
        // Moving from a node into one of its descendants preserves that
        // branch.  Any other node-to-node move first removes sibling/unrelated
        // branches that the previous hover had revealed.
        const keepPreviousBranch = previous.length > 0
            && (previous === nodeId
                || TopicSheets.graph.isDescendant(previous, nodeId))
        if (!keepPreviousBranch && pinnedNodeId.length === 0)
            TopicSheets.graph.collapseToPath(nodeId)
        hoveredNodeId = nodeId
        TopicSheets.graph.expandNode(nodeId)
        TopicSheets.graph.setFocusNode(nodeId)
        showPanel(nodeId)
    }

    function nodeExited(nodeId) {
        if (hoveredNodeId === nodeId)
            hoveredNodeId = ""
        collapseCandidate = nodeId
        collapseTimer.restart()
    }

    function selectNode(nodeId) {
        if (nodeId.length === 0)
            return
        pinnedNodeId = nodeId
        hoveredNodeId = nodeId
        collapseTimer.stop()
        TopicSheets.graph.collapseToPath(nodeId)
        TopicSheets.graph.expandNode(nodeId)
        TopicSheets.graph.setFocusNode(nodeId)
        showPanel(nodeId)
    }

    function clickedNode(nodeId) {
        const now = Date.now()
        // A double-click emits clicked twice.  Keep the normal single-click
        // selection immediate, but do not re-run it for the second click.
        if (lastClickedNodeId === nodeId && now - lastClickedAt < 450)
            return
        lastClickedNodeId = nodeId
        lastClickedAt = now
        selectNode(nodeId)
    }

    function tryImportNode(nodeId) {
        const info = TopicSheets.graph.nodeInfo(nodeId)
        if (!info.canImport)
            return
        problemsImported(info.importProblems, info.name)
    }

    function showPanel(nodeId) {
        if (nodeId.length === 0 || !TopicSheets.graph.isNodeVisible(nodeId))
            return
        panelNodeId = nodeId
        panelNodeIndex = TopicSheets.graph.indexForNode(nodeId)
    }

    function hidePanel() {
        panelNodeId = ""
        panelNodeIndex = -1
        panelHovered = false
    }

    function clearSelection() {
        pinnedNodeId = ""
        hoveredNodeId = ""
        panelHovered = false
        hidePanel()
        TopicSheets.graph.setFocusNode("")
        TopicSheets.graph.collapseExpandedExceptRoot()
    }

    function collapseIfIdle() {
        if (panelHovered)
            return
        if (pinnedNodeId.length > 0) {
            showPanel(pinnedNodeId)
            return
        }
        if (hoveredNodeId.length > 0
                && hoveredNodeId !== collapseCandidate
                && TopicSheets.graph.isDescendant(collapseCandidate, hoveredNodeId))
            return
        if (panelNodeId.length > 0
                && panelNodeId !== collapseCandidate
                && TopicSheets.graph.isDescendant(collapseCandidate, panelNodeId))
            return
        if (hoveredNodeId.length === 0) {
            TopicSheets.graph.setFocusNode("")
            TopicSheets.graph.collapseExpandedExceptRoot()
            hidePanel()
        }
    }

    function previewFixturePath() {
        if ((!fixtureMode && !draftMode) || previewNodeId.length === 0
                || !TopicSheets.ready)
            return
        const path = previewNodeId.split(",")
        for (let i = 0; i < path.length; ++i) {
            const id = path[i].trim()
            if (id.length > 0)
                nodeEntered(id)
        }
        if (autoOpenProblem.length > 0) {
            Qt.callLater(function() {
                page.problemActivated("luogu", page.autoOpenProblem)
            })
        }
    }

    function panelX() {
        const node = panelNodeIndex >= 0 ? nodeItems[panelNodeIndex] : null
        if (!node)
            return Math.max(16, width - panel.width - 18)
        // Put the card opposite the selected branch so it does not sit on top
        // of the children that were just revealed.
        return nodeScreenX(node) > width / 2
            ? 18 : Math.max(16, width - panel.width - 18)
    }

    onActiveChanged: {
        if (active && !fixtureMode && !draftMode) {
            TopicSheets.sync()
            syncSolvedProblems()
        }
    }

    onWidthChanged: Qt.callLater(function() {
        TopicSheets.graph.setViewport(width, height)
        if (!viewUserAdjusted)
            page.fitView()
    })
    onHeightChanged: Qt.callLater(function() {
        TopicSheets.graph.setViewport(width, height)
        if (!viewUserAdjusted)
            page.fitView()
    })
    Component.onCompleted: initialize()

    Connections {
        target: KideAccount.solvedProblems
        function onChanged() { page.syncSolvedProblems() }
    }

    Connections {
        target: TopicSheets
        function onGraphChanged() {
            Qt.callLater(function() {
                page.nodeItems = page.nodeItems
                if (edgeCanvas)
                    edgeCanvas.requestPaint()
            })
        }
        function onReadyChanged() {
            Qt.callLater(function() {
                TopicSheets.graph.setViewport(page.width, page.height)
                page.fitInitialView()
                page.previewFixturePath()
            })
        }
    }

    Connections {
        target: TopicSheets.graph
        function onModelReset() {
            page.nodeItems = []
            page.pinnedNodeId = ""
            page.hidePanel()
        }
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#05090F" }
            GradientStop { position: 0.55; color: "#04070C" }
            GradientStop { position: 1.0; color: "#03060A" }
        }
    }

    // Deep-water ambience: a faint seabed glow low on the right and thin
    // surface light leaking down from the top.  Purely decorative.
    Canvas {
        anchors.fill: parent
        opacity: 0.85
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const w = width, h = height
            if (w <= 0 || h <= 0)
                return

            let g = ctx.createRadialGradient(w * 0.20, h * 1.02, 0,
                                             w * 0.20, h * 1.02, Math.max(w, h) * 0.72)
            g.addColorStop(0.0, "rgba(10,54,72,0.26)")
            g.addColorStop(1.0, "rgba(10,54,72,0)")
            ctx.fillStyle = g
            ctx.fillRect(0, 0, w, h)

            g = ctx.createRadialGradient(w * 0.62, h * 0.42, 0,
                                         w * 0.62, h * 0.42, Math.max(w, h) * 0.46)
            g.addColorStop(0.0, "rgba(20,96,112,0.13)")
            g.addColorStop(1.0, "rgba(20,96,112,0)")
            ctx.fillStyle = g
            ctx.fillRect(0, 0, w, h)

            // Caustics: three narrow shafts of surface light, angled and soft.
            const shafts = [[0.22, 0.045], [0.56, 0.032], [0.84, 0.040]]
            for (let i = 0; i < shafts.length; ++i) {
                const cx = w * shafts[i][0]
                const cg = ctx.createRadialGradient(cx, 0, 0, cx, 0, 320)
                cg.addColorStop(0.0, "rgba(120,220,230," + shafts[i][1] + ")")
                cg.addColorStop(1.0, "rgba(120,220,230,0)")
                ctx.fillStyle = cg
                ctx.fillRect(cx - 320, 0, 640, 190)
            }
        }
    }

    // Marine snow: sparse, still specks suspended in the water.  Static so it
    // costs nothing per frame.
    Canvas {
        anchors.fill: parent
        opacity: 0.9
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const w = width, h = height
            if (w <= 0 || h <= 0)
                return
            let seed = 9173
            function rand() {
                seed = (seed * 16807) % 2147483647
                return seed / 2147483647
            }
            for (let i = 0; i < 110; ++i) {
                const x = rand() * w
                const y = rand() * h
                const r = 0.6 + rand() * 1.3
                const a = 0.05 + rand() * 0.20
                ctx.beginPath()
                ctx.arc(x, y, r, 0, Math.PI * 2)
                ctx.fillStyle = "rgba(207,239,234," + a.toFixed(3) + ")"
                ctx.fill()
            }
        }
    }

    // Blank canvas drag.  It sits behind the graph so node hit-testing still
    // works, while empty-space drag pans and empty-space click deselects.
    MouseArea {
        id: viewportMouse
        anchors.fill: parent
        z: 1
        acceptedButtons: Qt.LeftButton
        property real lastX: 0
        property real lastY: 0
        property bool moved: false
        onPressed: function(mouse) {
            lastX = mouse.x
            lastY = mouse.y
            moved = false
        }
        onPositionChanged: function(mouse) {
            if (!pressed)
                return
            const dx = mouse.x - lastX
            const dy = mouse.y - lastY
            if (Math.abs(dx) + Math.abs(dy) > 2)
                moved = true
            if (moved) {
                page.viewUserAdjusted = true
                page.panX += dx
                page.panY += dy
                lastX = mouse.x
                lastY = mouse.y
            }
        }
        onClicked: {
            if (!moved)
                page.clearSelection()
        }
    }

    Item {
        id: graphLayer
        x: page.panX
        y: page.panY
        width: page.width
        height: page.height
        scale: page.zoom
        transformOrigin: Item.TopLeft
        z: 2

        Behavior on scale { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        Behavior on x { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        Behavior on y { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }

        Canvas {
            id: edgeCanvas
            anchors.fill: parent
            property var edgeList: TopicSheets.graph.edges
            onEdgeListChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d")
                ctx.clearRect(0, 0, width, height)
                const edges = edgeList || []
                for (let i = 0; i < edges.length; ++i) {
                    const edge = edges[i]
                    const a = page.nodeItems[edge.fromIndex]
                    const b = page.nodeItems[edge.toIndex]
                    if (!a || !b || !a.visible || !b.visible)
                        continue
                    const active = a.hovered || b.hovered
                        || a.nodeId === page.pinnedNodeId
                        || b.nodeId === page.pinnedNodeId
                    const inFocus = a.inFocus && b.inFocus

                    // Filaments curve gently instead of running straight, so
                    // the map reads as a living organism in water.
                    const dx = b.centerX - a.centerX
                    const dy = b.centerY - a.centerY
                    const ctrlX = (a.centerX + b.centerX) / 2 + dy * 0.13
                    const ctrlY = (a.centerY + b.centerY) / 2 - dx * 0.13

                    // A branch that has been studied carries light.
                    const energized = b.nodeState === "completed"
                        || b.nodeState === "in_progress"
                    const tint = b.nodeState === "completed"
                        ? { r: 0.24, g: 0.94, b: 0.77 }
                        : (b.nodeState === "in_progress"
                           ? { r: 0.88, g: 0.65, b: 0.35 }
                           : { r: 0.23, g: 0.33, b: 0.40 })

                    ctx.beginPath()
                    ctx.moveTo(a.centerX, a.centerY)
                    ctx.quadraticCurveTo(ctrlX, ctrlY, b.centerX, b.centerY)
                    ctx.lineWidth = !inFocus ? 0.7
                        : (active ? 1.8 : (a.nodeDepth === 0 ? 1.3 : 0.9))
                    ctx.lineCap = "round"

                    if (!inFocus) {
                        ctx.strokeStyle = "rgba(58,85,102,0.16)"
                    } else if (active) {
                        ctx.strokeStyle = "rgba(224,165,90,0.80)"
                    } else if (energized) {
                        ctx.strokeStyle = Qt.rgba(tint.r, tint.g, tint.b,
                                                  a.nodeDepth === 0 ? 0.46 : 0.30)
                    } else {
                        ctx.strokeStyle = "rgba(58,85,102,0.34)"
                    }
                    ctx.stroke()

                    if (inFocus && energized) {
                        // Faint sheath of light around an energised filament.
                        ctx.beginPath()
                        ctx.moveTo(a.centerX, a.centerY)
                        ctx.quadraticCurveTo(ctrlX, ctrlY, b.centerX, b.centerY)
                        ctx.lineWidth = active ? 6.0 : 3.4
                        ctx.strokeStyle = Qt.rgba(tint.r, tint.g, tint.b,
                                                  active ? 0.10 : 0.055)
                        ctx.stroke()
                    }

                    if (inFocus) {
                        ctx.beginPath()
                        ctx.arc(b.centerX, b.centerY, active ? 2.2 : 1.2, 0, Math.PI * 2)
                        ctx.fillStyle = active
                            ? "#E8C08A"
                            : Qt.rgba(tint.r, tint.g, tint.b, 0.55)
                        ctx.fill()
                    }
                }
            }
        }

        WheelHandler {
            acceptedDevices: PointerDevice.Mouse
            onWheel: function(event) {
                if (event.angleDelta.y !== 0) {
                    page.zoomBy(event.angleDelta.y > 0 ? 1.12 : 0.89,
                                page.width / 2, page.height / 2)
                    event.accepted = true
                }
            }
        }

        FrameAnimation {
            running: page.active
            onTriggered: {
                page.floatClock += Math.min(frameTime, 0.05)
                edgeCanvas.requestPaint()
            }
        }

        Repeater {
            id: nodeRepeater
            model: TopicSheets.graph

            delegate: Item {
                id: nodeItem

                required property int nodeIndex
                required property string nodeId
                required property string name
                required property real nodeX
                required property real nodeY
                required property real nodeRadius
                required property string nodeState
                required property bool nodeVisible
                required property bool hasChildren
                required property int nodeDepth
                required property int aggregateDone
                required property int aggregateTotal
                required property int childCount
                required property int siblingIndex
                required property int siblingCount

                readonly property bool hovered: page.hoveredNodeId === nodeId
                readonly property bool pinned: page.pinnedNodeId === nodeId
                readonly property bool inFocus: page.isInFocus(nodeId)
                readonly property bool labelVisible: (nodeDepth <= 1 && inFocus)
                    || (nodeDepth === 2 && inFocus && siblingCount <= 4)
                    || hovered || pinned
                    || (nodeDepth >= 2 && page.zoom > 1.35)
                readonly property real shapeWidth: nodeRadius * 2 + (nodeDepth <= 1 ? 28 : 12)
                readonly property real shapeHeight: nodeRadius * 2 + (nodeDepth <= 1 ? 28 : 12)
                readonly property real centerX: x + width / 2 + floatX
                readonly property real centerY: y + shapeHeight / 2 + floatY
                // Deep-sea states: settled bioluminescent teal when done,
                // amber like a curious deep creature while learning, and a
                // cold dark shell that has not woken up yet.
                property color stateColor: nodeState === "completed"
                    ? "#3EF0C4" : (nodeState === "in_progress" ? "#E0A55A" : "#3A5566")
                property real floatPhase: (nodeIndex * 0.91) % (Math.PI * 2)
                property real floatAmplitude: nodeVisible
                    ? Math.min(6.5, 3.2 + (nodeIndex % 4) * 0.8) : 0
                property real floatX: floatAmplitude
                    * Math.sin(page.floatClock * 0.92 + floatPhase)
                property real floatY: floatAmplitude * 0.62
                    * Math.cos(page.floatClock * 0.71 + floatPhase * 1.7)

                width: nodeDepth <= 1 ? 176 : Math.max(52, nodeRadius * 2 + 16)
                height: shapeHeight + (labelVisible ? (nodeDepth <= 1 ? 42 : 18) : 8)
                x: nodeX - width / 2
                y: nodeY - shapeHeight / 2
                transform: Translate { x: nodeItem.floatX; y: nodeItem.floatY }
                opacity: nodeVisible ? (inFocus ? 1 : 0.22) : 0
                visible: opacity > 0.01
                scale: hovered ? 1.06 : 1.0
                transformOrigin: Item.Center
                z: hovered || pinned ? 20 : (nodeDepth === 0 ? 10 : 5)

                Behavior on opacity { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
                Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
                Behavior on x { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
                Behavior on y { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
                Behavior on stateColor {
                    ColorAnimation { duration: 380; easing.type: Easing.InOutCubic }
                }

                Canvas {
                    id: nodeShape
                    // The bloom reaches well past the shell; give the canvas
                    // room for it, otherwise the gradient is clipped into a
                    // hard square behind the node.
                    readonly property real bloomPad: nodeItem.nodeRadius * 2.4
                    width: nodeItem.shapeWidth + bloomPad
                    height: nodeItem.shapeHeight + bloomPad
                    x: (nodeItem.width - width) / 2
                    y: -bloomPad / 2
                    onPaint: {
                        const ctx = getContext("2d")
                        ctx.clearRect(0, 0, width, height)
                        const cx = width / 2
                        const cy = height / 2
                        const radius = nodeItem.nodeRadius
                        const color = nodeItem.stateColor
                        const active = nodeItem.hovered || nodeItem.pinned
                        const lit = nodeItem.nodeState !== "idle"

                        function polygon(r) {
                            ctx.beginPath()
                            if (nodeItem.nodeDepth <= 1) {
                                for (let i = 0; i < 6; ++i) {
                                    const angle = -Math.PI / 2 + i * Math.PI / 3
                                    const px = cx + Math.cos(angle) * r
                                    const py = cy + Math.sin(angle) * r
                                    if (i === 0) ctx.moveTo(px, py)
                                    else ctx.lineTo(px, py)
                                }
                            } else {
                                ctx.arc(cx, cy, r, 0, Math.PI * 2)
                            }
                            ctx.closePath()
                        }

                        // 1. Outer bioluminescent bloom, soft and layered.
                        const bloomRadius = radius * (active ? 2.5 : 1.9)
                        const bloom = ctx.createRadialGradient(cx, cy, radius * 0.45,
                                                               cx, cy, bloomRadius)
                        bloom.addColorStop(0.0, Qt.rgba(color.r, color.g, color.b,
                                                        active ? 0.34 : (lit ? 0.20 : 0.10)))
                        bloom.addColorStop(0.45, Qt.rgba(color.r, color.g, color.b,
                                                         active ? 0.12 : 0.06))
                        bloom.addColorStop(1.0, Qt.rgba(color.r, color.g, color.b, 0.0))
                        ctx.beginPath()
                        ctx.arc(cx, cy, bloomRadius, 0, Math.PI * 2)
                        ctx.fillStyle = bloom
                        ctx.fill()

                        // 2. Hollow shell: a deep, lightless interior so the
                        //    node reads as a shell in dark water, not a disc.
                        polygon(radius)
                        const shell = ctx.createRadialGradient(
                            cx - radius * 0.34, cy - radius * 0.38, radius * 0.06,
                            cx, cy, radius * 1.02)
                        shell.addColorStop(0.0, Qt.rgba(color.r * 0.5, color.g * 0.5,
                                                        color.b * 0.5, 0.34))
                        shell.addColorStop(0.46, Qt.rgba(0.031, 0.086, 0.118, 0.94))
                        shell.addColorStop(1.0, Qt.rgba(0.012, 0.031, 0.047, 0.98))
                        ctx.fillStyle = shell
                        ctx.fill()

                        // 3. Rim light: the crisp edge that makes it glow.
                        ctx.lineWidth = active ? 2.3 : 1.5
                        ctx.strokeStyle = Qt.rgba(color.r, color.g, color.b,
                                                  active ? 1.0 : (lit ? 0.82 : 0.52))
                        ctx.stroke()

                        // 4. Inner hairline shell.
                        polygon(radius - Math.max(4, radius * 0.12))
                        ctx.lineWidth = 0.7
                        ctx.strokeStyle = Qt.rgba(color.r, color.g, color.b,
                                                  active ? 0.30 : 0.16)
                        ctx.stroke()

                        // 5. Hovered/pinned: an extra faint ring outside.
                        if (active) {
                            polygon(radius + 12)
                            ctx.lineWidth = 0.8
                            ctx.strokeStyle = Qt.rgba(color.r, color.g, color.b, 0.22)
                            ctx.stroke()
                        }

                        // 6. Central nucleus.
                        const nucleus = nodeItem.nodeDepth === 0 ? 3.4 : 2.2
                        ctx.beginPath()
                        ctx.arc(cx, cy, nucleus, 0, Math.PI * 2)
                        ctx.fillStyle = Qt.rgba(color.r, color.g, color.b,
                                                active ? 0.98 : (lit ? 0.72 : 0.42))
                        ctx.fill()
                        if (active || nodeItem.nodeDepth === 0) {
                            ctx.beginPath()
                            ctx.arc(cx, cy, nucleus * 3.2, 0, Math.PI * 2)
                            ctx.fillStyle = Qt.rgba(color.r, color.g, color.b, 0.14)
                            ctx.fill()
                        }
                    }

                    Connections {
                        target: nodeItem
                        function onStateColorChanged() { nodeShape.requestPaint() }
                        function onHoveredChanged() { nodeShape.requestPaint() }
                        function onPinnedChanged() { nodeShape.requestPaint() }
                        function onNodeRadiusChanged() { nodeShape.requestPaint() }
                        function onNodeDepthChanged() { nodeShape.requestPaint() }
                    }
                }

                Text {
                    x: nodeItem.nodeDepth <= 1 ? 0 : (parent.width - 100) / 2
                    y: nodeItem.shapeHeight + 1
                    width: nodeItem.nodeDepth <= 1 ? parent.width : 100
                    horizontalAlignment: Text.AlignHCenter
                    text: nodeItem.name
                    color: nodeItem.hovered || nodeItem.pinned ? "#FFFFFF" : "#AFC2D8"
                    font.family: "Microsoft YaHei UI"
                    font.pixelSize: nodeItem.nodeDepth === 0 ? 16
                        : (nodeItem.nodeDepth === 1 ? 12 : 9)
                    font.weight: nodeItem.nodeDepth <= 1 ? Font.DemiBold : Font.Medium
                    elide: Text.ElideRight
                    maximumLineCount: 1
                    visible: nodeItem.labelVisible
                    opacity: nodeItem.nodeVisible ? 1 : 0
                }
                Rectangle {
                    visible: nodeItem.aggregateTotal > 0 && nodeItem.nodeVisible
                             && nodeItem.nodeDepth <= 1 && nodeItem.inFocus
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: nodeItem.shapeHeight + 20
                    width: progressText.implicitWidth + 13
                    height: 17
                    radius: 8
                    color: Qt.rgba(nodeItem.stateColor.r, nodeItem.stateColor.g,
                                   nodeItem.stateColor.b, 0.12)
                    border.width: 1
                    border.color: Qt.rgba(nodeItem.stateColor.r, nodeItem.stateColor.g,
                                          nodeItem.stateColor.b, 0.32)

                    Text {
                        id: progressText
                        anchors.centerIn: parent
                        text: nodeItem.aggregateDone + "/" + nodeItem.aggregateTotal
                        color: nodeItem.stateColor
                        font.pixelSize: 9
                        font.family: "Microsoft YaHei UI"
                    }
                }

                Text {
                    visible: nodeItem.nodeDepth >= 2 && nodeItem.nodeVisible
                             && nodeItem.inFocus
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: (nodeItem.shapeHeight - height) / 2
                    text: nodeItem.siblingIndex + 1
                    color: nodeItem.hovered || nodeItem.pinned ? "#FFFFFF" : "#A9BDD5"
                    font.pixelSize: 8
                    font.family: "Segoe UI"
                    font.weight: Font.DemiBold
                }

                MouseArea {
                    anchors.fill: parent
                    enabled: nodeItem.nodeVisible
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton
                    cursorShape: Qt.PointingHandCursor
                    onEntered: page.nodeEntered(nodeItem.nodeId)
                    onExited: page.nodeExited(nodeItem.nodeId)
                    onClicked: page.clickedNode(nodeItem.nodeId)
                    onDoubleClicked: page.tryImportNode(nodeItem.nodeId)
                }

                Component.onCompleted: page.nodeItems[nodeItem.nodeIndex] = nodeItem
                Component.onDestruction: {
                    if (page.nodeItems[nodeItem.nodeIndex] === nodeItem)
                        page.nodeItems[nodeItem.nodeIndex] = null
                }
            }
        }
    }

    // Fixed detail card.  It is outside the camera layer so text stays sharp
    // while the graph is zoomed.  Deep-sea glass: a translucent slab with a
    // hairline of bioluminescence along its top edge.
    Rectangle {
        id: panel
        visible: page.panelNodeId.length > 0
        width: Math.min(540, Math.max(440, page.width * 0.38))
        height: Math.min(620, page.height - 104, panelColumn.height + 32)
        radius: 14
        color: Qt.rgba(0.024, 0.055, 0.078, 0.90)
        border.width: 1
        border.color: Qt.rgba(0.24, 0.94, 0.77, 0.20)
        x: page.panelX()
        y: 76
        z: 100

        // Soft outer bloom so the card sits inside the water rather than on
        // top of it.
        Rectangle {
            anchors.fill: parent
            anchors.margins: -1
            radius: panel.radius
            color: "transparent"
            border.width: 6
            border.color: Qt.rgba(0.24, 0.94, 0.77, 0.035)
        }

        // Hairline of light across the top edge.
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 18
            anchors.rightMargin: 18
            height: 1
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "transparent" }
                GradientStop { position: 0.5; color: Qt.rgba(0.24, 0.94, 0.77, 0.55) }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }

        HoverHandler {
            onHoveredChanged: {
                page.panelHovered = hovered
                if (hovered)
                    collapseTimer.stop()
                else if (page.hoveredNodeId.length === 0 && page.pinnedNodeId.length === 0)
                    collapseTimer.restart()
            }
        }

        Flickable {
            id: panelFlick
            anchors.fill: parent
            anchors.margins: 20
            contentWidth: width
            contentHeight: panelColumn.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
                width: 4
                contentItem: Rectangle {
                    implicitWidth: 3
                    radius: 1.5
                    color: Qt.rgba(0.24, 0.94, 0.77, 0.16)
                }
            }

            Column {
                id: panelColumn
                width: parent.width
                spacing: 12

                Row {
                    width: parent.width
                    spacing: 10
                    Text {
                        width: parent.width - panelStatus.width - 24
                        text: page.panelInfo.name || ""
                        color: "#EAFBF7"
                        font.family: "Microsoft YaHei UI"
                        font.pixelSize: 30
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    Rectangle {
                        id: panelStatus
                        height: 32
                        width: panelStatusText.implicitWidth + 20
                        radius: 16
                        color: Qt.rgba(page.panelAccent.r, page.panelAccent.g,
                                       page.panelAccent.b, 0.12)
                        border.width: 1
                        border.color: Qt.rgba(page.panelAccent.r, page.panelAccent.g,
                                              page.panelAccent.b, 0.36)
                        Text {
                            id: panelStatusText
                            anchors.centerIn: parent
                            text: page.panelInfo.statusLabel || ""
                            color: page.panelAccent
                            font.pixelSize: 15
                            font.family: "Microsoft YaHei UI"
                        }
                    }
                    AbstractButton {
                        width: 28
                        height: 30
                        hoverEnabled: true
                        background: null
                        contentItem: Text {
                            text: "×"
                            color: hovered ? "#E8F3FF" : "#768BA5"
                            font.pixelSize: 27
                            horizontalAlignment: Text.AlignHCenter
                        }
                        onClicked: page.clearSelection()
                    }
                }

                Text {
                    width: parent.width
                    text: page.panelInfo.pathText || ""
                    color: "#5C7186"
                    font.pixelSize: 17
                    font.family: "Microsoft YaHei UI"
                    wrapMode: Text.WordWrap
                    lineHeight: 1.1
                }

                Rectangle {
                    width: parent.width
                    height: 1
                    color: Qt.rgba(0.24, 0.94, 0.77, 0.10)
                }

                Row {
                    width: parent.width
                    spacing: 14
                    Column {
                        spacing: 2
                        Text {
                            text: "本知识点"
                            color: "#6E8497"
                            font.pixelSize: 15
                            font.family: "Microsoft YaHei UI"
                        }
                        Text {
                            text: (page.panelInfo.ownDone || 0) + " / "
                                  + (page.panelInfo.ownTotal || 0)
                            color: page.panelAccent
                            font.pixelSize: 23
                            font.family: "Segoe UI"
                            font.weight: Font.DemiBold
                        }
                    }
                    Column {
                        spacing: 2
                        Text {
                            text: "全部关联"
                            color: "#6E8497"
                            font.pixelSize: 15
                            font.family: "Microsoft YaHei UI"
                        }
                        Text {
                            text: (page.panelInfo.aggregateDone || 0) + " / "
                                  + (page.panelInfo.aggregateTotal || 0)
                            color: "#C4D3E6"
                            font.pixelSize: 23
                            font.family: "Segoe UI"
                        }
                    }
                    Column {
                        spacing: 2
                        Text {
                            text: "下级知识点"
                            color: "#6E8497"
                            font.pixelSize: 15
                            font.family: "Microsoft YaHei UI"
                        }
                        Text {
                            text: page.panelInfo.childCount || 0
                            color: "#C4D3E6"
                            font.pixelSize: 23
                            font.family: "Segoe UI"
                        }
                    }
                }

                Rectangle {
                    width: parent.width
                    height: 1
                    color: Qt.rgba(0.24, 0.94, 0.77, 0.10)
                }

                Text {
                    text: "本知识点题目"
                    color: "#B8C9DE"
                    font.pixelSize: 18
                    font.family: "Microsoft YaHei UI"
                    font.weight: Font.Medium
                }

                Repeater {
                    model: page.panelInfo.problems || []
                    delegate: Rectangle {
                        required property var modelData
                        width: panelColumn.width
                        height: 56
                        radius: 9
                        color: problemMouse.containsMouse
                               ? Qt.rgba(104 / 255, 168 / 255, 235 / 255, 0.11)
                               : "transparent"

                        MouseArea {
                            id: problemMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.problemActivated(modelData.oj,
                                                             modelData.problemId)
                        }

                        Rectangle {
                            width: 9
                            height: 9
                            radius: 4.5
                            anchors.left: parent.left
                            anchors.leftMargin: 10
                            anchors.verticalCenter: parent.verticalCenter
                            color: modelData.completed ? "#3EF0C4" : "#4E6478"
                        }
                        Text {
                            x: 28
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData.problemId
                            color: modelData.completed ? "#3EF0C4" : "#C7D3DE"
                            font.pixelSize: 18
                            font.family: "Segoe UI"
                            font.weight: Font.Medium
                        }
                        Text {
                            x: 105
                            width: parent.width - 114
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData.title || ""
                            color: modelData.completed ? "#9ECDB4" : "#9FB2C8"
                            font.pixelSize: 17
                            font.family: "Microsoft YaHei UI"
                            elide: Text.ElideRight
                        }
                    }
                }

                Text {
                    visible: (page.panelInfo.problems || []).length === 0
                    text: "暂无直属题目"
                    color: "#6F849D"
                    font.pixelSize: 17
                    font.family: "Microsoft YaHei UI"
                }

                Rectangle {
                    visible: (page.panelInfo.children || []).length > 0
                    width: parent.width
                    height: 1
                    color: Qt.rgba(0.24, 0.94, 0.77, 0.10)
                }

                Text {
                    visible: (page.panelInfo.children || []).length > 0
                    text: "下级知识点"
                    color: "#B8C9DE"
                    font.pixelSize: 18
                    font.family: "Microsoft YaHei UI"
                    font.weight: Font.Medium
                }

                Repeater {
                    model: page.panelInfo.children || []
                    delegate: Column {
                        required property var modelData
                        width: panelColumn.width
                        spacing: 1

                        Rectangle {
                            width: parent.width
                            height: 48
                            radius: 8
                            color: childMouse.containsMouse
                                   ? Qt.rgba(104 / 255, 168 / 255, 235 / 255, 0.10)
                                   : "transparent"

                            MouseArea {
                                id: childMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.selectNode(modelData.id)
                            }

                            Rectangle {
                                width: 9
                                height: 9
                                radius: 4.5
                                anchors.left: parent.left
                                anchors.leftMargin: 10
                                anchors.verticalCenter: parent.verticalCenter
                                color: modelData.state === "completed" ? "#3EF0C4"
                                     : (modelData.state === "in_progress" ? "#E0A55A" : "#4E6478")
                            }
                            Text {
                                x: 28
                                width: parent.width - 130
                                anchors.verticalCenter: parent.verticalCenter
                                text: (modelData.siblingIndex + 1) + "  " + modelData.name
                                color: "#C9D8EA"
                                font.pixelSize: 18
                                font.family: "Microsoft YaHei UI"
                                elide: Text.ElideRight
                            }
                            Text {
                                anchors.right: parent.right
                                anchors.rightMargin: 10
                                anchors.verticalCenter: parent.verticalCenter
                                text: (modelData.ownTotal || 0) + " 题"
                                color: "#7188A1"
                                font.pixelSize: 15
                                font.family: "Microsoft YaHei UI"
                            }
                        }

                        Text {
                            x: 28
                            width: parent.width - 34
                            text: page.problemSummary(modelData.problems)
                            visible: text.length > 0
                            color: "#7188A1"
                            font.pixelSize: 15
                            font.family: "Segoe UI"
                            elide: Text.ElideRight
                        }
                    }
                }

                Item { width: 1; height: 2 }
            }
        }
    }

    // Header and camera controls are outside the graph layer.
    AbstractButton {
        id: closeButton
        z: 300
        x: 20
        y: 16
        width: 78
        height: 30
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.role: Accessible.Button
        Accessible.name: "返回"
        background: Rectangle {
            radius: 7
            color: closeButton.hovered
                   ? Qt.rgba(55 / 255, 87 / 255, 124 / 255, 0.38) : "transparent"
        }
        contentItem: Text {
            text: "‹  返回"
            color: closeButton.hovered ? "#D6E8FA" : "#94AAC4"
            font.pixelSize: 11
            font.family: "Microsoft YaHei UI"
            verticalAlignment: Text.AlignVCenter
        }
        onClicked: page.closed()
    }

    Column {
        anchors.top: parent.top
        anchors.topMargin: 14
        anchors.horizontalCenter: parent.horizontalCenter
        z: 300
        spacing: 2
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "巅峰之路"
            color: "#EDF5FF"
            font.family: "Microsoft YaHei UI"
            font.pixelSize: 18
            font.weight: Font.DemiBold
            font.letterSpacing: 1.4
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "CSP-J  ·  知识图谱"
            color: "#647D99"
            font.family: "Microsoft YaHei UI"
            font.pixelSize: 9
            font.letterSpacing: 0.7
        }
    }

    Row {
        z: 300
        anchors.top: parent.top
        anchors.topMargin: 18
        anchors.right: parent.right
        anchors.rightMargin: 20
        spacing: 4

        Repeater {
            model: [
                { label: "−", action: "out" },
                { label: "+", action: "in" },
                { label: "适应", action: "fit" },
                { label: "复位", action: "reset" }
            ]
            delegate: AbstractButton {
                required property var modelData
                width: modelData.action === "fit" || modelData.action === "reset"
                    ? 36 : 28
                height: 28
                hoverEnabled: true
                background: Rectangle {
                    radius: 6
                    color: hovered ? Qt.rgba(55 / 255, 87 / 255, 124 / 255, 0.40)
                                   : Qt.rgba(12 / 255, 25 / 255, 43 / 255, 0.52)
                    border.width: 1
                    border.color: Qt.rgba(120 / 255, 160 / 255, 210 / 255, 0.15)
                }
                contentItem: Text {
                    text: modelData.label
                    color: hovered ? "#E4F1FF" : "#8FA6C1"
                    font.pixelSize: modelData.action === "fit"
                        || modelData.action === "reset" ? 9 : 15
                    font.family: "Microsoft YaHei UI"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: {
                    if (modelData.action === "out")
                        page.zoomBy(0.86, page.width / 2, page.height / 2)
                    else if (modelData.action === "in")
                        page.zoomBy(1.16, page.width / 2, page.height / 2)
                    else if (modelData.action === "fit")
                        page.fitView()
                    else
                        page.resetView()
                }
            }
        }
    }

    Row {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: 22
        anchors.bottomMargin: 16
        z: 300
        spacing: 14
        Repeater {
            model: [
                { color: "#3A5566", label: "未开始" },
                { color: "#E0A55A", label: "学习中" },
                { color: "#3EF0C4", label: "已完成" }
            ]
            delegate: Row {
                required property var modelData
                spacing: 5
                Rectangle {
                    width: 6
                    height: 6
                    radius: 3
                    anchors.verticalCenter: parent.verticalCenter
                    color: modelData.color
                }
                Text {
                    text: modelData.label
                    color: "#6D829B"
                    font.pixelSize: 9
                    font.family: "Microsoft YaHei UI"
                }
            }
        }
    }

    Text {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: 22
        anchors.bottomMargin: 38
        z: 300
        text: "滚轮缩放  ·  拖动平移  ·  点击固定"
        color: "#536A84"
        font.pixelSize: 9
        font.family: "Microsoft YaHei UI"
    }

    Text {
        visible: !TopicSheets.ready
        anchors.centerIn: parent
        z: 400
        text: TopicSheets.error.length > 0 ? TopicSheets.error
                                           : "正在整理知识图谱…"
        color: "#A9BDD5"
        font.pixelSize: 13
        font.family: "Microsoft YaHei UI"
    }

    Text {
        visible: TopicSheets.ready && TopicSheets.warning.length > 0 && !fixtureMode
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 18
        anchors.bottomMargin: 14
        z: 300
        text: TopicSheets.warning
        color: "#7F93AC"
        font.pixelSize: 9
        font.family: "Microsoft YaHei UI"
    }

    Timer {
        id: collapseTimer
        interval: 500
        repeat: false
        onTriggered: page.collapseIfIdle()
    }
}
